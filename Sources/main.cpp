// main.cpp — Auto Shiny Hunter: soft-reset hunts for gift Pokémon and static encounters in
// Pokémon X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun and Ultra Moon,
// plus egg mode (ESVs) and chain mode (chain fishing / DexNav / SOS odds overlay).
// 3GX plugin for Luma3DS, built with CTRPluginFramework. Settings come from autoshinyhunter.ini on the
// SD card, so nothing has to be recompiled. See README.md for setup.
//
// Controls (gift / battle mode; egg and chain mode reuse some, see README.md)
//   L + D-Pad Down  : start / stop the hunt (starts stopped). Egg: list eggs. Chain: show / hide overlay
//   L + D-Pad Up    : clear the "shiny found" lock
//   L + D-Pad Right : hide / show the "SHINY!" badge (shiny_badge = no starts it hidden)
//   L + D-Pad Left  : scan memory for the target species (hunt must be stopped). Chain: number search
//   L + Select      : status (resets, time, odds). Chain: chain status

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <cmath>
#include <cstring>
#include <string>
#include "pk7crypt.hpp"
#include "hunt_config.hpp"
#include "species_names.hpp"

namespace CTRPluginFramework
{

static const char *kVersion = "3.0.0";

// On-screen message. Anything longer than kLineMax is split at the space nearest its middle
// and sent as two notifications ("... -" / "- ..."), so it stacks as two lines on the 3DS screen.
static const size_t kLineMax = 50;
// A "-" standing alone between spaces (a separator): never split right next to one.
static bool LoneDash(const std::string &m, size_t i)
{
    return i < m.size() && m[i] == '-' && (i == 0 || m[i - 1] == ' ') && (i + 1 == m.size() || m[i + 1] == ' ');
}
static void Say(const std::string &msg)
{
    size_t best = std::string::npos, mid = msg.size() / 2;
    if (msg.size() > kLineMax)
        for (size_t i = 1; i + 1 < msg.size(); i++)
            if (msg[i] == ' ' && !LoneDash(msg, i - 1) && !LoneDash(msg, i + 1) && (best == std::string::npos || (i > mid ? i - mid : mid - i) < (best > mid ? best - mid : mid - best)))
                best = i;
    if (best == std::string::npos) { OSD::Notify(msg); return; }
    OSD::Notify(msg.substr(0, best) + " -");
    OSD::Notify("- " + msg.substr(best + 1));
}

// ---------------------------------------------------------------- fixed settings
static const u32 kToggleCombo = Key::L | Key::DPadDown;
static const u32 kUnlockCombo = Key::L | Key::DPadUp;
static const u32 kAlertCombo  = Key::L | Key::DPadRight;
static const u32 kScanCombo   = Key::L | Key::DPadLeft;
static const u32 kStatusCombo = Key::L | Key::Select;
static const u32 kResetCombo  = Key::L | Key::R | Key::Start;

static const u32 kMinRunTimeout      = 900;    // 15 s floor for the adaptive timeout
static const u32 kTimeoutMargin      = 240;
static const u32 kMinSamples         = 5;
static const u32 kPreResetDelay      = 30;
static const u32 kResetHoldFrames    = 20;
static const u32 kResetReleaseFrames = 20;
static const u32 kResetGiveUpFrames  = 1800;
static const u32 kDefaultStride      = 0x1E4;
static const u32 kNagFrames          = 1800;   // repeat the "save your game" reminder every 30 s
static const u32 kBattleSlot         = 7;      // watchSlot value meaning "battle mode"

// ---------------------------------------------------------------- config and game
static hunt::Config      g_cfg;
static bool              g_cfgOk = false;
static std::string       g_cfgError;           // first problem, shown on start attempts
static std::string       g_cfgPath;
static const hunt::Game *g_game = nullptr;
static u64               g_titleId = 0;
static u32               g_party = 0, g_stride = 0;
static u32               g_battle[hunt::kMaxBattleCopies], g_nBattle = 0;   // battle copies to watch
static std::string       g_dir, g_statePath, g_timingPath, g_scanPath;

static std::string Hex64(u64 v) { return Utils::Format("%08X%08X", (unsigned)(v >> 32), (unsigned)(v & 0xFFFFFFFF)); }

static bool ReadText(const std::string &path, std::string &out)
{
    File f;
    if (File::Open(f, path, File::READ) != 0) return false;
    u64 size = f.GetSize();
    if (size > 8192) size = 8192;
    out.assign((size_t)size, '\0');
    bool ok = size == 0 || f.Read(&out[0], (u32)size) == 0;
    f.Close();
    return ok;
}

static void LoadConfig(std::vector<std::string> &warnings)
{
    std::string text;
    std::string local = g_dir + "/autoshinyhunter.ini", global = "/luma/plugins/autoshinyhunter.ini";
    if (ReadText(local, text)) g_cfgPath = local;
    else if (ReadText(global, text)) g_cfgPath = global;
    else
    {
        g_cfgOk = false;
        g_cfgError = "No autoshinyhunter.ini found in /luma/plugins/ or the game's plugin folder.";
        return;
    }
    hunt::ParseResult r = hunt::ParseConfig(text, g_cfg);
    g_cfgOk = r.Ok();
    if (!g_cfgOk) g_cfgError = "autoshinyhunter.ini: " + r.errors[0];
    for (const std::string &w : r.warnings) warnings.push_back("autoshinyhunter.ini: " + w);

    // Party location: the config overrides the built-in table.
    if (g_cfg.partyAddress) { g_party = g_cfg.partyAddress; g_stride = g_cfg.partyStride; }
    else if (g_game)        { g_party = g_game->party;      g_stride = g_game->stride; }
    if (!g_stride && g_cfg.partyStride) g_stride = g_cfg.partyStride;
    if (!g_stride) g_stride = kDefaultStride;

    // Battle copies: the config's single address overrides the built-in list.
    g_nBattle = 0;
    if (g_cfg.battleAddress) g_battle[g_nBattle++] = g_cfg.battleAddress;
    else if (g_game && g_game->battle)
        for (u32 i = 0; i < g_game->nBattle && i < hunt::kMaxBattleCopies; i++) g_battle[g_nBattle++] = g_game->battle[i];
}

static u32 SlotAddr(u32 slot) { return (g_party && slot >= 1 && slot <= 6) ? g_party + (slot - 1) * g_stride : 0; }

// ---------------------------------------------------------------- persistent state
struct HuntState
{
    u32 magic, species, active, found, resets, lastEc, foundPid, timeoutStreak;
    u32 watchSlot;      // 1-6, chosen when the hunt starts; 7 = battle mode
    u32 viaPreview;
    u32 startEc[6];     // ECs in the watched memory when the hunt started; those are never "new"
    u32 sessionStart;   // reset count when the hunt was last started with L+Down (for stop_after)
    // Hunt time, from the 3DS clock (2.0.0). Older files load with these at 0.
    u32 huntSecs, timedResets;       // whole hunt: seconds, and resets those seconds cover
    u32 sessionSecs, sessionTimed;   // since the last L+Down
    u32 lastTickLo, lastTickHi;      // osGetTime() at the last reset or start; 0 = not timing
};
static const u32 kMagic = 0x53484E31;   // "SHN1"
static HuntState g_state;

static void SaveState(void)
{
    File f;
    if (File::Open(f, g_statePath, File::RWC | File::TRUNCATE) == 0) { f.Write(&g_state, sizeof(g_state)); f.Close(); }
}
static void LoadState(void)
{
    std::memset(&g_state, 0, sizeof(g_state));
    g_state.magic = kMagic;
    HuntState s;
    std::memset(&s, 0, sizeof(s));
    File f;
    if (File::Open(f, g_statePath, File::READ) == 0)
    {
        // Files from older versions are shorter: read what's there, newer fields stay 0.
        u64 size = f.GetSize();
        u32 n = size < sizeof(s) ? (u32)size : (u32)sizeof(s);
        if (n >= 8 && f.Read(&s, n) == 0 && s.magic == kMagic) g_state = s;
        f.Close();
    }
}

// ---------------------------------------------------------------- hunt time
// Every soft reset restarts the plugin, so time is kept in the state file. A gap of more than
// 10 minutes between resets is a pause (console off, hunt stopped) and isn't counted.
static const u64 kMaxGapMs = 10 * 60 * 1000;
static u64 LastTick(void) { return ((u64)g_state.lastTickHi << 32) | g_state.lastTickLo; }
static void SetLastTick(u64 ms) { g_state.lastTickLo = (u32)ms; g_state.lastTickHi = (u32)(ms >> 32); }
static void AccrueTime(bool countReset)
{
    u64 now = osGetTime(), last = LastTick();
    if (last && now > last && now - last <= kMaxGapMs)
    {
        u32 secs = (u32)((now - last + 500) / 1000);
        g_state.huntSecs += secs; g_state.sessionSecs += secs;
        if (countReset) { g_state.timedResets++; g_state.sessionTimed++; }
    }
    SetLastTick(now);
}
static std::string Thousands(u32 v)
{
    std::string t = std::to_string(v);
    for (int i = (int)t.size() - 3; i > 0; i -= 3) t.insert((size_t)i, ",");
    return t;
}
static std::string DurText(u32 secs) { return Utils::Format("%uh %02um", (unsigned)(secs / 3600), (unsigned)(secs / 60 % 60)); }
// Seconds per reset with one decimal, e.g. "28.4"; "-" until a reset has been timed.
static std::string RateText(u32 secs, u32 n)
{
    if (!n) return "-";
    u32 tenths = (u32)(((u64)secs * 10 + n / 2) / n);
    return Utils::Format("%u.%u", (unsigned)(tenths / 10), (unsigned)(tenths % 10));
}
static std::string SessionSummary(void)
{
    return Utils::Format("Session: %s resets, %s, %s s/reset", Thousands(g_state.resets - g_state.sessionStart).c_str(),
                         DurText(g_state.sessionSecs).c_str(), RateText(g_state.sessionSecs, g_state.sessionTimed).c_str());
}

// ---------------------------------------------------------------- adaptive timeout
struct Timing { u32 magic, species, avgFrames, samples; };
static const u32 kTimingMagic = 0x54494D32;   // "TIM2"
static Timing g_timing = { kTimingMagic, 0, 0, 0 };

static void SaveTiming(void)
{
    File f;
    if (File::Open(f, g_timingPath, File::RWC | File::TRUNCATE) == 0) { f.Write(&g_timing, sizeof(g_timing)); f.Close(); }
}
static void LoadTiming(void)
{
    Timing t;
    File f;
    if (File::Open(f, g_timingPath, File::READ) == 0)
    {
        if (f.Read(&t, sizeof(t)) == 0 && t.magic == kTimingMagic) g_timing = t;
        f.Close();
    }
    if (g_timing.species != g_cfg.species) g_timing = { kTimingMagic, g_cfg.species, 0, 0 };
}
static void RecordArrival(u32 frames)
{
    if (g_timing.samples == 0) g_timing.avgFrames = frames;
    else g_timing.avgFrames = (u32)((int)g_timing.avgFrames + ((int)frames - (int)g_timing.avgFrames) / 8);
    if (g_timing.samples < 1000) g_timing.samples++;
    SaveTiming();
}
static u32 RunTimeout(void)
{
    u32 ceiling = g_cfg.timeoutSeconds * 60;
    u32 floor = kMinRunTimeout < ceiling ? kMinRunTimeout : ceiling;
    if (g_timing.samples < kMinSamples) return ceiling;
    u32 avg = g_timing.avgFrames;
    u32 t = avg + (avg / 4 > kTimeoutMargin ? avg / 4 : kTimeoutMargin);
    return t < floor ? floor : (t > ceiling ? ceiling : t);
}

// ---------------------------------------------------------------- reading Pokémon
enum class Raw { ReadFail, Invalid, Valid };

static Raw ReadRaw(u32 addr, pk7::BlockA &out, u32 &ec)
{
    if (addr == 0) return Raw::ReadFail;
    u8 raw[pk7::kStoredSize];
    for (u32 i = 0; i < pk7::kStoredSize; i += 4)
    {
        u32 w;
        if (!Process::Read32(addr + i, w)) return Raw::ReadFail;
        std::memcpy(raw + i, &w, 4);
    }
    ec = pk7::rd32(raw);
    return pk7::ReadBlockA(raw, out) ? Raw::Valid : Raw::Invalid;
}

enum class Mon { Empty, Other, New, ReadFail, WrongOt };

// Cheap first look: two 32-bit reads give the EC and the target-or-not species word.
// Only a new EC with the target species gets the full 0xE8-byte read and checksum.
static bool PeekAt(u32 addr, u32 &ec, u16 &species)
{
    u32 w;
    if (!addr || !Process::Read32(addr, ec) || !Process::Read32(addr + pk7::SpeciesOffset(ec), w)) return false;
    species = pk7::PeekSpeciesWord(ec, (u16)w);
    return true;
}

// startEc: the EC that was at this address when the hunt started (0 = none). Data that was
// already there (leftover party data, an old battle) is never the target.
static Mon ClassifyAt(u32 addr, u32 startEc, pk7::BlockA &out, u32 &ec, bool ignoreLastEc)
{
    u16 species = 0;
    if (!PeekAt(addr, ec, species)) return Mon::ReadFail;
    if (startEc && ec == startEc) return Mon::Empty;
    if (!ignoreLastEc && ec == g_state.lastEc) return Mon::Empty;
    if (species != g_cfg.species && ec == 0) return Mon::Empty;

    Raw r = ReadRaw(addr, out, ec);
    if (r == Raw::ReadFail) return Mon::ReadFail;
    if (r == Raw::Invalid) return Mon::Empty;                  // empty, or still being written
    if (startEc && ec == startEc) return Mon::Empty;           // re-checked: the EC may have just changed
    if (!ignoreLastEc && ec == g_state.lastEc) return Mon::Empty;
    if (out.species != g_cfg.species) return Mon::Other;
    if (g_cfg.hasTsv && pk7::Tsv(out.tid, out.sid) != g_cfg.tsv) return Mon::WrongOt;
    return Mon::New;
}

static Mon Classify(u32 addr, pk7::BlockA &out, u32 &ec, bool ignoreLastEc)
{
    u32 w = g_state.watchSlot, start = 0;
    if (w >= 1 && w <= 6 && addr == SlotAddr(w)) start = g_state.startEc[w - 1];
    return ClassifyAt(addr, start, out, ec, ignoreLastEc);
}

// Battle mode: every battle copy of the opponent, first new target wins. The stored TID/SID
// are the player's, so the shiny check never depends on the tsv setting.
static Mon ReadBattle(pk7::BlockA &out, u32 &ec, bool ignoreLastEc = false)
{
    Mon seen = Mon::Empty;
    for (u32 i = 0; i < g_nBattle; i++)
    {
        Mon r = ClassifyAt(g_battle[i], g_state.startEc[i], out, ec, ignoreLastEc);
        if (r == Mon::New || r == Mon::WrongOt) return r;
        if (r == Mon::Other || (r == Mon::ReadFail && seen != Mon::Other)) seen = r;
    }
    return seen;
}

// Preview copy first (earlier), then the watched party slot.
static Mon ReadTarget(pk7::BlockA &out, u32 &ec, bool &viaPreview, bool ignoreLastEc = false)
{
    Mon worst = Mon::Empty;
    if (g_cfg.previewAddress)
    {
        Mon r = Classify(g_cfg.previewAddress, out, ec, ignoreLastEc);
        if (r == Mon::New || r == Mon::WrongOt) { viaPreview = true; return r; }
        worst = r;
    }
    Mon r = Classify(SlotAddr(g_state.watchSlot), out, ec, ignoreLastEc);
    viaPreview = false;
    if (r == Mon::New || r == Mon::WrongOt) return r;
    return (r == Mon::ReadFail || worst == Mon::ReadFail) ? Mon::ReadFail : r;
}

// Safety net before a timeout reset: look in every party slot, in case the gift landed
// somewhere other than the watched slot. Pokémon that were there at the start are skipped.
static bool FindTargetAnywhere(pk7::BlockA &out, u32 &ec, u32 &slot)
{
    for (u32 s = 1; s <= 6; s++)
    {
        u32 e = 0;
        pk7::BlockA a;
        if (ReadRaw(SlotAddr(s), a, e) != Raw::Valid) continue;
        if (a.species != g_cfg.species || e == g_state.startEc[s - 1]) continue;
        if (g_cfg.hasTsv && pk7::Tsv(a.tid, a.sid) != g_cfg.tsv) continue;
        out = a; ec = e; slot = s;
        return true;
    }
    return false;
}

static bool IsShiny(const pk7::BlockA &a) { return pk7::Psv(a.pid) == pk7::Tsv(a.tid, a.sid); }

// ---------------------------------------------------------------- input hook (Gen 6)
// X, Y, Omega Ruby and Alpha Sapphire ignore CTRPF's injected presses. Their button routine reads
// the held buttons from a record at r4, then works out "pressed" and "released" itself from
// last frame's held buttons. A hook on that first load adds the plugin's buttons to the record,
// so the game sees them as real presses. Found with Luma's debugger on Alpha Sapphire.
// The hook is only placed if the code there matches these bytes exactly; any other version
// of the game is left alone.
static const u32 kButtonBits = 0x0FFF;
struct InputHookSite { u64 titleId; u32 addr; u32 code[10]; };
static const InputHookSite kInputHooks[] = {
    { 0x000400000011C500ull, 0x00202BEC,   // Alpha Sapphire v1.4: ldr r0, [r4] ... str r0, [r4, #8]
      { 0xE5940000, 0xE3C00A02, 0xE5840000, 0xE5951008, 0xE0202001,
        0xE1C21001, 0xE5841004, 0xE5951008, 0xE1C10000, 0xE5840008 } },
    { 0x000400000011C400ull, 0x00202BEC,   // Omega Ruby v1.4: same code at the same address
      { 0xE5940000, 0xE3C00A02, 0xE5840000, 0xE5951008, 0xE0202001,
        0xE1C21001, 0xE5841004, 0xE5951008, 0xE1C10000, 0xE5840008 } },
    { 0x0004000000055D00ull, 0x001EF54C,   // X v1.5: the same routine, found by searching for these bytes
      { 0xE5940000, 0xE3C00A02, 0xE5840000, 0xE5951008, 0xE0202001,
        0xE1C21001, 0xE5841004, 0xE5951008, 0xE1C10000, 0xE5840008 } },
    { 0x0004000000055E00ull, 0x001EF54C,   // Y v1.5: assumed to match X; the byte check decides
      { 0xE5940000, 0xE3C00A02, 0xE5840000, 0xE5951008, 0xE0202001,
        0xE1C21001, 0xE5841004, 0xE5951008, 0xE1C10000, 0xE5840008 } },
};
enum class InputHook { NotNeeded, Unknown, Mismatch, Failed, On };
static InputHook    g_inputHook = InputHook::NotNeeded;
static Hook         g_hook;
static volatile u32 g_padInject = 0;   // buttons the plugin holds this frame

extern "C" void ash_OrPad(u32 *held) { *held |= g_padInject; }
extern "C" void ash_InputHookCb(void);
#if defined(__arm__)
// Called by the hook with the game's registers intact; r4 points at the button record.
// The original "ldr r0, [r4]" runs after this returns (EXECUTE_OI_AFTER_CB).
asm(R"(
    .pushsection .text.ash_InputHookCb, "ax", %progbits
    .global ash_InputHookCb
    .type   ash_InputHookCb, %function
    .arm
    .align 2
ash_InputHookCb:
    push    {r0-r3, r12, lr}
    mov     r0, r4
    ldr     r12, =ash_OrPad
    blx     r12
    pop     {r0-r3, r12, lr}
    bx      lr
    .ltorg
    .popsection
)");
#endif

static void InstallInputHook(void)
{
    if (!g_game || g_game->gen != 6) { g_inputHook = InputHook::NotNeeded; return; }
    const InputHookSite *site = nullptr;
    for (const InputHookSite &h : kInputHooks) if (h.titleId == g_titleId) site = &h;
    if (!site) { g_inputHook = InputHook::Unknown; return; }
    for (u32 i = 0; i < 10; i++)
    {
        u32 w = 0;
        if (!Process::Read32(site->addr + i * 4, w) || w != site->code[i]) { g_inputHook = InputHook::Mismatch; return; }
    }
    g_hook.Initialize(site->addr, (u32)(uintptr_t)ash_InputHookCb).SetFlags(USE_LR_TO_RETURN | EXECUTE_OI_AFTER_CB);
    g_inputHook = g_hook.Enable() == HookResult::Success ? InputHook::On : InputHook::Failed;
}
static std::string InputHookProblem(void)
{
    const char *name = g_game ? g_game->name : "this game";
    switch (g_inputHook)
    {
    case InputHook::Unknown:  return Utils::Format("The plugin can't press buttons in %s yet. Hunting is off.", name);
    case InputHook::Mismatch: return Utils::Format("Input hook doesn't match this version of %s (needs the latest update). Hunting is off.", name);
    case InputHook::Failed:   return Utils::Format("Input hook failed to start in %s. Hunting is off.", name);
    default:                  return "";
    }
}

// Checks run when the hunt is switched on. Returns an error, or "" with watchSlot chosen.
// Empty party slots can still hold the old data of a Pokemon that left the party, so a
// slot set in the ini is trusted even if it reads as occupied (with a note).
static std::string BattleStartChecks(void)
{
    if (g_game && g_game->ubLocked && hunt::IsSunMoonUltraBeast(g_cfg.species) && !g_cfg.ignoreShinyLock)
        return Utils::Format("Ultra Beasts (#%u) can't be shiny as static encounters in %s. Hunt refused.",
                             (unsigned)g_cfg.species, g_game->name);
    if (!g_nBattle)
        return Utils::Format("Battle mode doesn't know %s's battle memory yet. Set battle_address (see README).",
                             g_game ? g_game->name : "this game");
    if (g_party)
    {
        pk7::BlockA a;
        u32 ec = 0;
        if (ReadRaw(SlotAddr(1), a, ec) != Raw::Valid)
            return "Load your save first, then start the hunt in front of the encounter.";
    }
    std::memset(g_state.startEc, 0, sizeof(g_state.startEc));
    for (u32 i = 0; i < g_nBattle; i++)
    {
        u32 ec = 0;
        if (Process::Read32(g_battle[i], ec)) g_state.startEc[i] = ec;   // an old battle's leftovers
    }
    g_state.watchSlot = kBattleSlot;
    return "";
}

static std::string StartChecks(std::string &note)
{
    if (!g_cfgOk) return g_cfgError;
    // Unknown titles keep the Gen 7 list, as before.
    const char *locked = hunt::ShinyLockedName(g_cfg.species, g_game ? g_game->locks : 0);
    if (locked && !g_cfg.ignoreShinyLock)
        return Utils::Format("%s (#%u) is shiny-locked in %s. Hunt refused.", locked, (unsigned)g_cfg.species,
                             g_game ? g_game->name : "Gen 7");
    std::string noInput = InputHookProblem();
    if (!noInput.empty()) return noInput;
    if (g_cfg.battle) return BattleStartChecks();
    if (!g_party)
        return Utils::Format("No party address known for %s. Set party_address (see README).",
                             g_game ? g_game->name : "this game");

    pk7::BlockA a;
    u32 ec = 0;
    Raw lead = ReadRaw(SlotAddr(1), a, ec);
    if (lead == Raw::ReadFail) return Utils::Format("Can't read memory at %08X.", (unsigned)SlotAddr(1));
    if (lead != Raw::Valid)
        return Utils::Format("No Pokemon in party slot 1 at %08X. Load your save first; if you did, "
                             "this version needs party_address.", (unsigned)SlotAddr(1));

    u32 occupied[6] = {}, slotEc[6] = {};
    for (u32 s = 1; s <= 6; s++)
    {
        Raw r = ReadRaw(SlotAddr(s), a, ec);
        if (r == Raw::ReadFail) return Utils::Format("Can't read party slot %u.", (unsigned)s);
        occupied[s - 1] = r == Raw::Valid;
        slotEc[s - 1] = ec;   // even invalid leftovers: lets the per-frame check skip them cheaply
    }

    u32 slot = g_cfg.slot;
    if (slot)
    {
        if (occupied[slot - 1])
            note = Utils::Format("Slot %u holds data (likely leftover from a Pokemon that left the party). Watching it anyway.", (unsigned)slot);
    }
    else
    {
        for (u32 s = 2; s <= 6 && !slot; s++) if (!occupied[s - 1]) slot = s;
        if (!slot && g_cfg.previewAddress)
        {
            // Empty slots can hold leftover data, so a party can read as full when it isn't.
            // The preview copy is checked first; slot 6 and, before any timeout reset, every
            // slot are the backup (data that was there at the start is ignored).
            slot = 6;
            note = "Party reads as full; relying on preview_address, party slots checked as a backup.";
        }
        if (!slot) return "Party reads as full. If a slot is empty in-game, set slot = that number in autoshinyhunter.ini.";
    }
    g_state.watchSlot = slot;
    std::memcpy(g_state.startEc, slotEc, sizeof(slotEc));
    return "";
}

// ---------------------------------------------------------------- scanner
// Two memory ranges: the game's main heap, and the range where Gen 7 keeps its party.
// Memory is checked with svcQueryMemory right before it is read, because the game maps and
// frees heap blocks while it runs: a block that existed earlier can be gone now, and reading
// it would crash the game (data abort). Unmapped stretches are skipped in one step.
// Each frame reads at most 64 KB, so the game keeps running smoothly.
struct ScanRange { u32 start, end; };
static const ScanRange kScanRanges[] = { { 0x08000000, 0x10000000 }, { 0x30000000, 0x40000000 } };
static const u32 kScanRangeCount = sizeof(kScanRanges) / sizeof(kScanRanges[0]);
static const u32 kScanBytesPerFrame = 0x10000, kScanQueriesPerFrame = 64, kMaxHits = 32;
static bool g_scanning = false;
static u32  g_scanRange = 0, g_scanAt = 0, g_scanDone = 0, g_nHits = 0, g_lastPct = 0;
static u32  g_hit[kMaxHits], g_hitPid[kMaxHits], g_hitTsv[kMaxHits];   // TSV from the stored TID/SID

static u32 ScanTotal(void)
{
    u32 t = 0;
    for (const ScanRange &r : kScanRanges) t += r.end - r.start;
    return t;
}
static void BeginScan(void)
{
    g_scanning = true; g_scanRange = 0; g_scanAt = kScanRanges[0].start;
    g_scanDone = 0; g_nHits = 0; g_lastPct = 0;
}

// Readable, ordinary memory only: never free, reserved, I/O or locked blocks.
static bool Readable(const MemInfo &mi)
{
    if (!(mi.perm & MEMPERM_READ)) return false;
    return mi.state != MEMSTATE_FREE && mi.state != MEMSTATE_RESERVED &&
           mi.state != MEMSTATE_IO && mi.state != MEMSTATE_LOCKED;
}

static std::string HitLabel(u32 addr)
{
    if (g_cfg.previewAddress && addr == g_cfg.previewAddress) return "  (preview_address)";
    for (u32 s = 1; s <= 6; s++) if (g_party && addr == SlotAddr(s)) return Utils::Format("  (party slot %u)", (unsigned)s);
    return "";
}

static void FinishScan(void)
{
    g_scanning = false;
    std::string text = Utils::Format("Auto Shiny Hunter %s scan for species #%u: %u hit(s)%s.\n",
                                     kVersion, (unsigned)g_cfg.species, (unsigned)g_nHits,
                                     g_nHits >= kMaxHits ? " (list full, more not shown)" : "");
    for (u32 i = 0; i < g_nHits; i++)
        text += Utils::Format("%08X  PID %08X  TSV %u%s\n", (unsigned)g_hit[i], (unsigned)g_hitPid[i],
                              (unsigned)g_hitTsv[i], HitLabel(g_hit[i]).c_str());
    File f;
    if (File::Open(f, g_scanPath, File::RWC | File::TRUNCATE) == 0) { f.Write(text.c_str(), text.size()); f.Close(); }
    if (!g_nHits) { Say("Scan done: species not found. Scan while it's on screen or in the party."); return; }
    Say(Utils::Format("Scan done: %u hit(s), saved to autoshinyhunter_scan.txt", (unsigned)g_nHits));
    for (u32 i = 0; i < g_nHits && i < 6; i++)
        Say(Utils::Format("%08X  PID %08X  TSV %u%s", (unsigned)g_hit[i], (unsigned)g_hitPid[i],
                                  (unsigned)g_hitTsv[i], HitLabel(g_hit[i]).c_str()));
}

// Checks every start address in [from, to) whose whole Pokemon fits before blockEnd.
static void ScanSpan(u32 from, u32 to, u32 blockEnd)
{
    if (blockEnd <= from || blockEnd - from < pk7::kStoredSize) return;
    u32 lastStart = blockEnd - pk7::kStoredSize;
    if (to > lastStart + 4) to = lastStart + 4;
    for (u32 a = from; a < to; a += 4)
    {
        const u8 *p = reinterpret_cast<const u8 *>(a);
        if (pk7::PeekSpecies(p) != g_cfg.species) continue;
        u8 raw[pk7::kStoredSize];
        std::memcpy(raw, p, pk7::kStoredSize);
        pk7::BlockA b;
        if (!pk7::ReadBlockA(raw, b) || b.species != g_cfg.species) continue;
        if (g_nHits < kMaxHits)
        {
            g_hit[g_nHits] = a; g_hitPid[g_nHits] = b.pid; g_hitTsv[g_nHits] = pk7::Tsv(b.tid, b.sid);
            g_nHits++;
        }
    }
}

static void ScanStep(void)
{
    u32 bytes = 0, queries = 0;
    while (g_scanRange < kScanRangeCount && bytes < kScanBytesPerFrame && queries < kScanQueriesPerFrame)
    {
        u32 rangeEnd = kScanRanges[g_scanRange].end;
        u32 next;
        MemInfo mi;
        PageInfo pi;
        queries++;
        if (R_FAILED(svcQueryMemory(&mi, &pi, g_scanAt)))
            next = g_scanAt + 0x1000;
        else
        {
            u64 blockEnd64 = (u64)mi.base_addr + mi.size;
            u32 blockEnd = blockEnd64 > rangeEnd ? rangeEnd : (u32)blockEnd64;
            if (blockEnd <= g_scanAt) blockEnd = g_scanAt + 0x1000;   // never stall
            if (!Readable(mi)) next = blockEnd;
            else
            {
                u32 room = kScanBytesPerFrame - bytes;
                next = (blockEnd - g_scanAt > room) ? g_scanAt + room : blockEnd;
                u32 trueEnd = blockEnd64 > 0xFFFFFFFFull ? 0xFFFFF000u : (u32)blockEnd64;
                ScanSpan(g_scanAt, next, trueEnd);
                bytes += next - g_scanAt;
            }
        }
        if (next > rangeEnd) next = rangeEnd;
        g_scanDone += next - g_scanAt;
        g_scanAt = next;
        if (g_scanAt >= rangeEnd && ++g_scanRange < kScanRangeCount)
            g_scanAt = kScanRanges[g_scanRange].start;
    }
    u32 pct = (u32)((u64)g_scanDone * 100 / ScanTotal());
    if (pct / 25 != g_lastPct / 25 && pct < 100) Say(Utils::Format("Scanning... %u%%", (unsigned)pct));
    g_lastPct = pct;
    if (g_scanRange >= kScanRangeCount) FinishScan();
}

// Every press the plugin makes: CTRPF's injection (works in Sun/Moon and USUM), plus the
// game's own button record through the input hook where the game needs it (Gen 6).
static void PressKeys(u32 keys)
{
    Controller::InjectKey(keys);
    g_padInject = keys & kButtonBits;
}

// ---------------------------------------------------------------- number search (chain mode)
// Finds a game counter (the chain) by its value. L+Left asks for the current value on CTRPF's
// keyboard. The first search keeps every address holding it (1 byte for values up to 255,
// else 2 bytes); each later search keeps only the addresses that now hold the new value.
// Cancelling the keyboard clears the matches. Results go to autoshinyhunter_numbers.txt.
// The plugin's own memory (0x06000000-0x08000000) is skipped.
static const ScanRange kNumRanges[] = { { 0x00100000, 0x06000000 }, { 0x08000000, 0x10000000 }, { 0x30000000, 0x40000000 } };
static const u32 kNumRangeCount = sizeof(kNumRanges) / sizeof(kNumRanges[0]);
static const u32 kNumBytesPerFrame = 0x40000, kMaxNumHits = 32768, kNumListOnScreen = 6;
static bool g_numScanning = false, g_numFull = false;
static u32  g_numRange = 0, g_numAt = 0, g_nNum = 0, g_numValue = 0, g_numRounds = 0;
static u8   g_numWidth = 1;
static u32  g_numHit[kMaxNumHits];

static bool NumAt(u32 a, u32 &v)
{
    if (g_numWidth == 1) { u8 b = 0; if (!Process::Read8(a, b)) return false; v = b; return true; }
    u16 h = 0; if (!Process::Read16(a, h)) return false; v = h; return true;
}

static void NumReport(void)
{
    std::string text = Utils::Format("Auto Shiny Hunter %s number search, round %u: %u address(es) hold %u (%u-byte)%s\n",
                                     kVersion, (unsigned)g_numRounds, (unsigned)g_nNum, (unsigned)g_numValue,
                                     (unsigned)g_numWidth, g_numFull ? ", list full" : "");
    for (u32 i = 0; i < g_nNum && i < 500; i++) text += Utils::Format("%08X\n", (unsigned)g_numHit[i]);
    File f;
    if (File::Open(f, g_dir + "/autoshinyhunter_numbers.txt", File::RWC | File::TRUNCATE) == 0) { f.Write(text.c_str(), text.size()); f.Close(); }
    if (!g_nNum) { Say("Number search: no matches left. L+Left starts again."); g_numRounds = 0; return; }
    Say(Utils::Format("Number search: %u match(es) for %u%s", (unsigned)g_nNum, (unsigned)g_numValue,
                      g_numFull ? " (list full: search a bigger value first)" : ""));
    if (g_nNum <= kNumListOnScreen)
        for (u32 i = 0; i < g_nNum; i++) Say(Utils::Format("number %08X", (unsigned)g_numHit[i]));
}

static void NumSpan(u32 from, u32 to)
{
    if (g_numWidth == 1)
    {
        const u8 *p = reinterpret_cast<const u8 *>(from), *e = reinterpret_cast<const u8 *>(to);
        for (; p < e; p++)
            if (*p == g_numValue) { if (g_nNum < kMaxNumHits) g_numHit[g_nNum++] = (u32)(uintptr_t)p; else g_numFull = true; }
        return;
    }
    for (u32 a = (from + 1) & ~1u; a + 2 <= to; a += 2)
        if (*reinterpret_cast<const u16 *>(a) == g_numValue) { if (g_nNum < kMaxNumHits) g_numHit[g_nNum++] = a; else g_numFull = true; }
}

static void NumScanStep(void)
{
    u32 bytes = 0, queries = 0;
    while (g_numRange < kNumRangeCount && bytes < kNumBytesPerFrame && queries < kScanQueriesPerFrame)
    {
        u32 rangeEnd = kNumRanges[g_numRange].end, next;
        MemInfo mi;
        PageInfo pi;
        queries++;
        if (R_FAILED(svcQueryMemory(&mi, &pi, g_numAt))) next = g_numAt + 0x1000;
        else
        {
            u64 blockEnd64 = (u64)mi.base_addr + mi.size;
            u32 blockEnd = blockEnd64 > rangeEnd ? rangeEnd : (u32)blockEnd64;
            if (blockEnd <= g_numAt) blockEnd = g_numAt + 0x1000;
            if (!Readable(mi)) next = blockEnd;
            else
            {
                u32 room = kNumBytesPerFrame - bytes;
                next = (blockEnd - g_numAt > room) ? g_numAt + room : blockEnd;
                NumSpan(g_numAt, next);
                bytes += next - g_numAt;
            }
        }
        if (next > rangeEnd) next = rangeEnd;
        g_numAt = next;
        if (g_numAt >= rangeEnd && ++g_numRange < kNumRangeCount) g_numAt = kNumRanges[g_numRange].start;
    }
    if (g_numRange < kNumRangeCount) return;
    g_numScanning = false;
    NumReport();
}

// L+Left in chain mode.
static void NumberSearch(void)
{
    if (g_numScanning) { g_numScanning = false; g_nNum = 0; g_numRounds = 0; Say("Number search cancelled."); return; }
    Keyboard kb(g_nNum ? "Chain value now (narrows the matches):" : "Chain value now (first search):");
    kb.IsHexadecimal(false);
    u32 v = 0;
    if (kb.Open(v) < 0)
    {
        bool had = g_nNum != 0;
        g_nNum = 0; g_numRounds = 0; g_numFull = false;
        Say(had ? "Number search reset." : "Number search cancelled.");
        return;
    }
    if (v > 0xFFFF) { Say("Number search: values up to 65535 only."); return; }
    g_numValue = v;
    g_numRounds++;
    if (!g_nNum)
    {
        g_numWidth = v <= 0xFF ? 1 : 2;
        g_numFull = false; g_numScanning = true; g_numRange = 0; g_numAt = kNumRanges[0].start;
        Say(Utils::Format("Number search: looking for %u... (L+Left cancels)", (unsigned)v));
        return;
    }
    u32 kept = 0;
    for (u32 i = 0; i < g_nNum; i++)
    {
        u32 now = 0;
        if (NumAt(g_numHit[i], now) && now == v) g_numHit[kept++] = g_numHit[i];
    }
    g_nNum = kept;
    NumReport();
}

// ---------------------------------------------------------------- shiny badge
// One small dark box, a gold outline and one word, top screen only, only while the shiny
// lock is on. Nothing is drawn during the hunt. L + D-Pad Right hides or shows it;
// shiny_badge = no in the ini makes it start hidden.
static bool g_badgeHidden = false;
static const Color kGold = Color(255, 210, 0), kInk = Color(18, 18, 38), kWhite = Color(255, 255, 255);

static bool ShinyBadge(const Screen &scr)
{
    if (!g_state.found || g_badgeHidden || g_cfg.chain || !scr.IsTop) return false;   // chain mode: no badge
    scr.DrawRect(322, 6, 72, 20, kInk, true);
    scr.DrawRect(321, 5, 74, 22, kGold, false);
    scr.DrawSysfont("SHINY!", 334, 8, kGold);
    return true;
}

// ---------------------------------------------------------------- chain overlay (chain mode)
// Chain fishing (Gen 6): each consecutive hook adds two shiny attempts, up to a chain of 20
// (41 attempts); the Shiny Charm adds two more (Bulbapedia, "Fishing").
// DexNav (ORAS): the odds come from the species' search level, not the chain. Each encounter
// gets 1 forced-shiny check (+4 on a random 4% boost, +2 with the Shiny Charm, +5 on the 50th
// and +10 on the 100th encounter of a chain), each passing with target/10000, where the target
// grows 6 per level to 100, 2 per level to 200, then 1 per level, divided by 100 and rounded up.
// On top of that is the normal 1/4096 (three rolls with the Charm). This reproduces Serebii's
// DexNav table. The species shown is the last one whose search level went up (an encounter),
// or species from the .ini until then.
// Counters are one byte; search levels are u16 per species. L+Down shows or hides the overlay.
static const u32 kChainPollFrames = 15;   // 4 times a second
enum class ChainKind : u8 { None, Fishing, DexNav, Sos };
static ChainKind     g_chainKind = ChainKind::None;
static volatile u32  g_chainAddr = 0;      // fishing or SOS counter (or chain_address)
static u32           g_dexAddr = 0, g_levelsAddr = 0;
static volatile u32  g_chainNow = 0, g_dexNow = 0, g_dexSpecies = 0, g_dexLevel = 0;
static volatile bool g_overlayOn = false;
static u32 g_chainBest = 0, g_dexBest = 0, g_chainTick = 0;
static u16 g_levelsSeen[722];
static bool g_levelsOk = false;

static u32 FishingOdds(u32 chain)   // 1 in N for the next hook
{
    u32 rolls = 1 + 2 * (chain > 20 ? 20 : chain) + (g_cfg.shinyCharm ? 2 : 0);
    double p = 1.0 - std::pow(4095.0 / 4096.0, (double)rolls);
    return (u32)(1.0 / p + 0.5);
}

static u32 DexNavTarget(u32 level)
{
    u32 base = level <= 100 ? 6 * level : level <= 200 ? 600 + 2 * (level - 100) : 800 + (level - 200);
    return (base + 99) / 100;
}
// 1 in N for an encounter that is number `encounter` of the chain.
static u32 DexNavOdds(u32 level, u32 encounter, bool boost)
{
    u32 checks = 1 + (g_cfg.shinyCharm ? 2 : 0) + (boost ? 4 : 0) + (encounter == 50 ? 5 : encounter == 100 ? 10 : 0);
    double miss = std::pow(4095.0 / 4096.0, g_cfg.shinyCharm ? 3.0 : 1.0)
                * std::pow(1.0 - DexNavTarget(level) / 10000.0, (double)checks);
    return (u32)(1.0 / (1.0 - miss) + 0.5);
}

// SOS (Gen 7): 1 attempt up to a chain of 10, 5 from 11, 9 from 21, 13 from 31; the Charm adds 2.
static u32 SosOdds(u32 chain)
{
    u32 bonus = chain > 30 ? 12 : chain > 20 ? 8 : chain > 10 ? 4 : 0;
    double p = 1.0 - std::pow(4095.0 / 4096.0, 1.0 + bonus + (g_cfg.shinyCharm ? 2 : 0));
    return (u32)(1.0 / p + 0.5);
}

static bool RangeReadable(u32 addr, u32 size)
{
    MemInfo mi; PageInfo pi;
    return R_SUCCEEDED(svcQueryMemory(&mi, &pi, addr)) && Readable(mi) && (u64)mi.base_addr + mi.size >= (u64)addr + size;
}

static void ResolveChain(std::vector<std::string> &warnings)
{
    g_chainKind = ChainKind::None; g_chainAddr = g_dexAddr = g_levelsAddr = 0; g_levelsOk = false;
    g_dexSpecies = g_cfg.hasSpecies ? g_cfg.species : 0;
    if (!g_cfg.chain) return;
    bool gen6 = g_game && g_game->gen == 6;
    u8 type = g_cfg.chainType;
    const char *name = g_game ? g_game->name : "this game";
    if (type == 3 && gen6) { warnings.push_back(Utils::Format("%s has no SOS battles. Use chain = auto.", name)); return; }
    if (type == 1 && g_game && !gen6) { warnings.push_back(Utils::Format("%s has no chain fishing. Use chain = auto.", name)); return; }
    if (type == 2 && g_game && !g_game->dexnavChain) { warnings.push_back(Utils::Format("%s has no DexNav. Use chain = auto.", name)); return; }
    if (type == 3 || (type == 0 && !gen6))
    {
        g_chainAddr = g_cfg.chainAddress ? g_cfg.chainAddress : (g_game ? g_game->sosChain : 0);
        if (g_chainAddr) g_chainKind = ChainKind::Sos;
        else warnings.push_back(Utils::Format("No SOS counter known for %s yet. Find it with L+Left, then set chain_address.", name));
        return;
    }
    if (type == 2 || (type == 0 && g_game && g_game->dexnavChain))   // auto in ORAS: DexNav while one runs, else fishing
    {
        g_dexAddr = type == 2 && g_cfg.chainAddress ? g_cfg.chainAddress : (g_game ? g_game->dexnavChain : 0);
        g_levelsAddr = g_game ? g_game->searchLevels : 0;
        if (g_levelsAddr && RangeReadable(g_levelsAddr, sizeof g_levelsSeen))
        {
            std::memcpy(g_levelsSeen, reinterpret_cast<const void *>(g_levelsAddr), sizeof g_levelsSeen);
            g_levelsOk = true;
        }
        if (!g_dexAddr) { if (type == 2) warnings.push_back(Utils::Format("No DexNav counter known for %s.", name)); }
        else g_chainKind = ChainKind::DexNav;
        if (type == 2) return;
    }
    g_chainAddr = g_cfg.chainAddress ? g_cfg.chainAddress : (g_game ? g_game->fishChain : 0);   // type is fishing or auto here
    if (!g_chainAddr && !g_dexAddr)
        warnings.push_back(Utils::Format("No chain fishing counter known for %s yet. Find it with L+Left, then set chain_address.", name));
    if (g_chainAddr && g_chainKind == ChainKind::None) g_chainKind = ChainKind::Fishing;
}

static u32 Read1(u32 addr) { u8 v = 0; return addr && Process::Read8(addr, v) ? v : 0; }
static u32 LevelOf(u32 dex) { return g_levelsOk && dex >= 1 && dex <= 721 ? g_levelsSeen[dex] : 0; }

// Which display: DexNav while a DexNav chain runs (or chain = dexnav), else fishing.
static bool ShowingDexNav(void)
{
    if (!g_dexAddr) return false;
    if (!g_chainAddr || g_cfg.chainType == 2) return true;
    return g_dexNow > 0;
}

static void ChainTick(void)
{
    if (g_chainKind == ChainKind::None || ++g_chainTick % kChainPollFrames != 1) return;
    if (g_chainAddr)
    {
        u32 now = Read1(g_chainAddr), was = g_chainNow;
        if (now > g_chainBest) g_chainBest = now;
        if (was > 0 && now == 0)
        {
            if (g_chainKind != ChainKind::Sos) Say(Utils::Format("Chain broken (was %u)", (unsigned)was));
            else if (was == 255 && g_game && g_game->sosWraps) Say("SOS chain passed 255: back to 0, odds reset.");
            else Say(Utils::Format("SOS chain ended (was %u)", (unsigned)was));
        }
        g_chainNow = now;
    }
    if (g_dexAddr)
    {
        u32 now = Read1(g_dexAddr), was = g_dexNow;
        if (now > g_dexBest) g_dexBest = now;
        if (was > 0 && now == 0) Say(Utils::Format("DexNav chain broken (was %u)", (unsigned)was));
        g_dexNow = now;
    }
    if (g_levelsOk)
    {
        // The species just encountered is the one whose search level went up. More than a few
        // changes at once (a save loaded, say) just resyncs.
        const u16 *live = reinterpret_cast<const u16 *>(g_levelsAddr);
        u32 changed = 0, up = 0;
        for (u32 dex = 1; dex <= 721; dex++)
            if (live[dex] != g_levelsSeen[dex]) { if (live[dex] > g_levelsSeen[dex] && !up) up = dex; changed++; }
        if (changed) std::memcpy(g_levelsSeen, live, sizeof g_levelsSeen);
        if (up && changed <= 3) g_dexSpecies = up;
        g_dexLevel = LevelOf(g_dexSpecies);
    }
}

static std::string DexNavLine(void)
{
    if (!g_dexSpecies) return Utils::Format("DexNav chain %u - no species yet", (unsigned)g_dexNow);
    u32 next = g_dexNow + 1;
    std::string line = Utils::Format("DexNav chain %u - #%u Lv %u - 1/%u", (unsigned)g_dexNow, (unsigned)g_dexSpecies,
                                     (unsigned)g_dexLevel, (unsigned)DexNavOdds(g_dexLevel, next, false));
    if (next == 50 || next == 100) line += Utils::Format(" (%uth next)", (unsigned)next);
    return line;
}

static void ShowChainStatus(void)
{
    if (g_chainKind == ChainKind::None) { Say("No chain counter for this game yet (see the launch message)."); return; }
    if (ShowingDexNav())
    {
        const char *name = hunt::SpeciesName(g_dexSpecies);
        u32 lv = g_dexLevel;
        Say(Utils::Format("%s: DexNav chain %u (best %u), search level %u", name ? name : "No species yet",
                          (unsigned)g_dexNow, (unsigned)(g_dexNow > g_dexBest ? g_dexNow : g_dexBest), (unsigned)lv));
        Say(Utils::Format("Next: 1/%u - 4%% boost: 1/%u", (unsigned)DexNavOdds(lv, g_dexNow + 1, false), (unsigned)DexNavOdds(lv, g_dexNow + 1, true)));
        Say(Utils::Format("50th: 1/%u - 100th: 1/%u", (unsigned)DexNavOdds(lv, 50, false), (unsigned)DexNavOdds(lv, 100, false)));
        return;
    }
    u32 c = Read1(g_chainAddr);
    if (g_chainKind == ChainKind::Sos)
    {
        Say(Utils::Format("SOS chain %u (best this session %u)", (unsigned)c, (unsigned)(c > g_chainBest ? c : g_chainBest)));
        Say(Utils::Format("Now: 1/%u - 31+: 1/%u%s", (unsigned)SosOdds(c), (unsigned)SosOdds(31),
                          g_cfg.shinyCharm ? " (Shiny Charm)" : ""));
        return;
    }
    Say(Utils::Format("Fishing chain %u (best this session %u)", (unsigned)c, (unsigned)(c > g_chainBest ? c : g_chainBest)));
    Say(Utils::Format("Next hook: 1/%u - 20+: 1/%u%s", (unsigned)FishingOdds(c), (unsigned)FishingOdds(20),
                      g_cfg.shinyCharm ? " (Shiny Charm)" : ""));
}

// CTRPF's small built-in font: much cheaper per frame than the system font, which lagged X/Y.
static bool ChainOverlay(const Screen &scr)
{
    if (!g_cfg.chain || !g_overlayOn || g_chainKind == ChainKind::None || !scr.IsTop) return false;
    if (ShowingDexNav())
    {
        const char *name = hunt::SpeciesName(g_dexSpecies);
        scr.Draw(name ? std::string(name) + "'s Odds" : std::string("DexNav"), 6, 6, kWhite, kInk);
        scr.Draw(DexNavLine(), 6, 17, kWhite, kInk);
        return true;
    }
    u32 c = g_chainNow;
    bool sos = g_chainKind == ChainKind::Sos;
    scr.Draw(Utils::Format("%s chain %u - 1/%u", sos ? "SOS" : "Fishing", (unsigned)c, (unsigned)(sos ? SosOdds(c) : FishingOdds(c))),
             6, 6, kWhite, kInk);
    return true;
}

// ---------------------------------------------------------------- hunt
enum class Stage { Run, Reset };
static Stage g_stage = Stage::Run;
static u32 g_frames = 0, g_nag = 0;
static bool g_comboHeld = false;
// A combo acts once it's been held this many frames, so a wider chord has time to finish.
// Rosalina's menu combo (L + D-Pad Down + Select) contains L+Down and L+Select: while Down
// and Select are both held, nothing fires until every combo key is released.
static const u32 kComboDelayFrames = 5;
static u32  g_comboFrames = 0;
static bool g_comboBlocked = false;
static Mon g_lastSeen = Mon::Empty;

static void Stop(const std::string &why)
{
    AccrueTime(false);
    SetLastTick(0);
    g_state.active = 0;
    SaveState();
    g_stage = Stage::Run;
    g_frames = 0;
    Say(why);
    Say(SessionSummary());
}
// ---------------------------------------------------------------- completed hunts log
// One line per shiny found, appended to a single file shared by all games. Written once,
// when the shiny is found; nothing is written during the hunt.
static const char *kHuntLogPath = "/luma/plugins/completed_hunts_log.txt";

// The 3DS clock as "YYYY-MM-DD HH:MM". osGetTime() counts milliseconds since 1900-01-01.
static std::string NowText(void)
{
    uint64_t secs = osGetTime() / 1000;
    int64_t days = (int64_t)(secs / 86400) - 25567 + 719468;   // shift to 0000-03-01 for the date math
    uint32_t sod = (uint32_t)(secs % 86400);
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    uint32_t doe = (uint32_t)(days - era * 146097);
    uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint32_t mp = (5 * doy + 2) / 153;
    uint32_t d = doy - (153 * mp + 2) / 5 + 1;
    uint32_t m = mp < 10 ? mp + 3 : mp - 9;
    int64_t y = (int64_t)yoe + era * 400 + (m <= 2 ? 1 : 0);
    return Utils::Format("%04d-%02u-%02u %02u:%02u", (int)y, (unsigned)m, (unsigned)d,
                         (unsigned)(sod / 3600), (unsigned)(sod / 60 % 60));
}

static void LogCompletedHunt(const pk7::BlockA &a, u32 ec)
{
    File f;
    bool isNew = File::Open(f, kHuntLogPath, File::READ) != 0;
    if (!isNew) f.Close();
    if (File::Open(f, kHuntLogPath, File::WRITE | File::CREATE | File::APPEND) != 0) return;
    std::string text;
    if (isNew)
        text = "Auto Shiny Hunter - completed hunts (date and time from the 3DS clock)\n"
               "Date              Game         Species  Resets  PID       EC        Hours  s/reset\n";
    std::string game = g_game ? g_game->name : Hex64(g_titleId);
    u32 tenthHours = (u32)(((u64)g_state.huntSecs + 180) / 360);
    text += Utils::Format("%s  %-11s  #%-6u  %-6u  %08X  %08X  %5s  %s\n", NowText().c_str(), game.c_str(),
                          (unsigned)a.species, (unsigned)g_state.resets, (unsigned)a.pid, (unsigned)ec,
                          g_state.timedResets ? Utils::Format("%u.%u", (unsigned)(tenthHours / 10), (unsigned)(tenthHours % 10)).c_str() : "-",
                          RateText(g_state.huntSecs, g_state.timedResets).c_str());
    f.Write(text.c_str(), text.size());
    f.Close();
}

static void LockShiny(const pk7::BlockA &a, u32 ec)
{
    AccrueTime(true);   // the run that found it counts toward seconds per reset
    SetLastTick(0);
    g_state.found = 1;
    g_state.active = 0;
    g_state.foundPid = a.pid;
    SaveState();
    LogCompletedHunt(a, ec);
    g_badgeHidden = !g_cfg.shinyBadge; g_nag = 0;
    Say(Utils::Format("SHINY after %u resets! Save your game.", (unsigned)g_state.resets));
    Say(SessionSummary());
}
static void BeginReset(void) { g_stage = Stage::Reset; g_frames = 0; }

// L+Select: where the hunt stands. Odds from the mode and shiny_charm: 1/4096 per reset, three
// rolls (about 1/1366) for battle mode with the Charm; gifts don't get the Charm.
static void ShowStatus(void)
{
    if (!g_state.resets && !g_state.active)
    {
        Say(g_cfg.hasSpecies ? Utils::Format("No resets yet for #%u. L+Down starts the hunt.", (unsigned)g_cfg.species)
                             : std::string("No hunt yet."));
        return;
    }
    bool battle = g_cfg.egg ? g_state.watchSlot == kBattleSlot : g_cfg.battle;   // egg mode: the paused hunt's mode
    u32 rolls = hunt::HuntRolls(battle, g_cfg.shinyCharm);
    double missOne = rolls * std::log1p(-1.0 / 4096.0);   // log of one reset's chance to miss
    u32 n = (u32)(1.0 / (1.0 - std::exp(missOne)) + 0.5);
    const char *src = battle ? (g_cfg.shinyCharm ? "battle, Charm" : "battle") : "gift";
    u32 r = g_state.resets;
    double miss = missOne;
    u32 pct = (u32)((1.0 - std::exp(miss * r)) * 100.0);
    if (pct > 99 && n > 1) pct = 99;
    u32 half = n > 1 ? (u32)std::ceil(std::log(0.5) / miss) : 1;
    Say(Utils::Format("Resets %s (this session %s)", Thousands(r).c_str(), Thousands(r - g_state.sessionStart).c_str()));
    Say(Utils::Format("%s s/reset, %s hunting", RateText(g_state.huntSecs, g_state.timedResets).c_str(),
                      DurText(g_state.huntSecs).c_str()));
    Say(Utils::Format("%u%% by now, 50%% by %s (1/%u, %s)", (unsigned)pct, Thousands(r + half).c_str(), (unsigned)n, src));
}

// Egg and chain modes never run the hunt.
static bool NoHuntMode(void) { return g_cfg.egg || g_cfg.chain; }

// ---------------------------------------------------------------- egg mode
// mode = egg: no hunting. L+Down lists the eggs in the party with their ESV (the egg's PSV);
// an egg hatches shiny for the trainer whose TSV equals its ESV. Your TSV is taken from the
// eggs themselves (their trainer data is yours), or from tsv in the .ini if set.
// With egg_auto, a new egg is listed as soon as it joins the party (checked once a second).
static const u32 kEggPollFrames = 60;
static u32  g_eggEc[6];          // EC of each party slot at the last check (0 = no egg there)
static bool g_eggSeeded = false; // first check only records what's there
static u32  g_eggTick = 0;

static std::string EggLine(u32 slot, const pk7::BlockA &a, u16 tsv)
{
    u16 esv = pk7::Psv(a.pid);
    std::string line = Utils::Format("Slot %u: #%u egg, ESV %04u", (unsigned)slot, (unsigned)a.species, (unsigned)esv);
    if (esv == tsv) line += " - SHINY for you";
    for (u32 i = 0; i < g_cfg.nEsvWatch; i++)
        if (g_cfg.esvWatch[i] == esv && esv != tsv) { line += Utils::Format(" - matches %04u", (unsigned)esv); break; }
    return line;
}
static u16 EggTsv(const pk7::BlockA &a) { return g_cfg.hasTsv ? g_cfg.tsv : pk7::Tsv(a.tid, a.sid); }

static void ShowEggs(void)
{
    if (!g_party) { Say("Egg mode needs this game's party address (see README)."); return; }
    std::string file = Utils::Format("Auto Shiny Hunter %s - party eggs, %s\n", kVersion, NowText().c_str());
    u32 n = 0;
    for (u32 slot = 1; slot <= 6; slot++)
    {
        pk7::BlockA a; u32 ec = 0;
        if (ReadRaw(g_party + (slot - 1) * g_stride, a, ec) != Raw::Valid || !a.isEgg) continue;
        u16 tsv = EggTsv(a);
        if (!n++) Say(Utils::Format("Eggs (your TSV %04u):", (unsigned)tsv));
        std::string line = EggLine(slot, a, tsv);
        Say(line);
        file += line + "\n";
    }
    if (!n) { Say("No eggs in the party."); file += "No eggs in the party.\n"; }
    File f;
    if (File::Open(f, g_dir + "/autoshinyhunter_eggs.txt", File::RWC | File::TRUNCATE) == 0) { f.Write(file.c_str(), file.size()); f.Close(); }
}

// Once a second: list any egg that wasn't in the party at the last check.
static void EggTick(void)
{
    if (!g_cfg.eggAuto || !g_party || ++g_eggTick % kEggPollFrames != 1) return;
    for (u32 slot = 1; slot <= 6; slot++)
    {
        u32 addr = g_party + (slot - 1) * g_stride, ec = 0;
        if (!Process::Read32(addr, ec)) continue;
        if (ec == g_eggEc[slot - 1]) continue;
        pk7::BlockA a; u32 e = 0;
        bool egg = ReadRaw(addr, a, e) == Raw::Valid && a.isEgg;
        bool seenElsewhere = false;
        for (u32 k = 0; k < 6; k++) seenElsewhere |= egg && g_eggEc[k] == e;   // moved, not new
        g_eggEc[slot - 1] = egg ? e : 0;
        if (egg && g_eggSeeded && !seenElsewhere) Say("New egg - " + EggLine(slot, a, EggTsv(a)));
    }
    g_eggSeeded = true;
}

static void OnCombo(bool toggle, bool unlock, bool alert, bool scan, bool status)
{
    if (toggle && g_cfg.egg && !unlock && !alert && !scan) { ShowEggs(); return; }
    if (g_cfg.chain && scan && !unlock && !alert) { NumberSearch(); return; }
    if (g_cfg.chain && toggle && !unlock && !alert)
    {
        if (g_chainKind == ChainKind::None) { Say("No chain counter for this game yet (see the launch message)."); return; }
        g_overlayOn = !g_overlayOn;
        Say(g_overlayOn ? "Chain overlay on." : "Chain overlay off.");
        return;
    }
    if (status && !toggle) { if (g_cfg.chain) ShowChainStatus(); else ShowStatus(); return; }
    if (alert && g_state.found && !g_cfg.chain) { g_badgeHidden = !g_badgeHidden; return; }
    if (unlock && g_state.found) { g_state.found = 0; SaveState(); Say("Shiny lock cleared."); return; }
    if (scan)
    {
        if (g_state.active) { Say("Stop the hunt (L+Down) before scanning."); return; }
        if (g_scanning) { g_scanning = false; Say("Scan cancelled."); return; }
        if (g_cfg.egg) { Say("The scanner isn't used in egg mode."); return; }
        if (!g_cfg.hasSpecies) { Say(g_cfgError); return; }
        BeginScan();
        Say(Utils::Format("Scanning for species #%u... (L+Left cancels)", (unsigned)g_cfg.species));
        return;
    }
    if (!toggle) return;
    if (g_state.found) { Say("Shiny lock is on. L+Up clears it."); return; }
    if (g_scanning) { Say("Finish or cancel the scan first."); return; }
    if (g_state.active) { Stop("Hunt stopped."); return; }

    std::string note;
    std::string err = StartChecks(note);
    if (!err.empty()) { Say(err); return; }
    if (!note.empty()) Say(note);
    g_state.active = 1;
    g_state.timeoutStreak = 0;
    g_state.sessionStart = g_state.resets;
    g_state.sessionSecs = g_state.sessionTimed = 0;
    SetLastTick(osGetTime());
    SaveState();
    g_stage = Stage::Run; g_frames = 0;
    if (g_cfg.battle)
        Say(Utils::Format("Hunt started: battle mode, %u copies watched (resets: %u)",
                                  (unsigned)g_nBattle, (unsigned)g_state.resets));
    else
        Say(Utils::Format("Hunt started: watching party slot %u (resets: %u)",
                                  (unsigned)g_state.watchSlot, (unsigned)g_state.resets));
}

// Timeout: look everywhere once more before resetting. Returns true if it handled the frame.
// Battle mode never resets blindly: if no encounter was seen, something is wrong (wrong
// spot, wrong address), and a reset could throw away a shiny the plugin can't see.
static bool HandleBattleTimeout(void)
{
    pk7::BlockA a;
    u32 ec = 0;
    Mon r = ReadBattle(a, ec, true);
    if (r == Mon::WrongOt) { Stop("Stopped: the encounter's TSV doesn't match tsv in autoshinyhunter.ini."); return true; }
    if (r == Mon::New)
    {
        bool isNew = ec != g_state.lastEc;
        g_state.lastEc = ec;
        if (IsShiny(a)) { LockShiny(a, ec); return true; }
        if (isNew) g_state.resets++;
        SaveState();
        Say(Utils::Format("Re-check (%s): not shiny (PSV %u). Resetting.", isNew ? "new" : "same", (unsigned)pk7::Psv(a.pid)));
        BeginReset();
        return true;
    }
    std::string why = g_lastSeen == Mon::Other    ? std::string("a different Pokemon is in battle; check species")
                    : g_lastSeen == Mon::ReadFail ? std::string("couldn't read battle memory")
                                                  : std::string("no battle started; face the encounter and save there");
    g_lastSeen = Mon::Empty;
    Stop(Utils::Format("Stopped, no reset: %s.", why.c_str()));
    return true;
}

static bool HandleTimeout(void)
{
    if (g_cfg.battle) return HandleBattleTimeout();
    pk7::BlockA a;
    u32 ec = 0, slot = 0;
    bool prev = false, found = false;
    Mon r = ReadTarget(a, ec, prev, true);
    if (r == Mon::WrongOt) { Stop("Stopped: the gift's TSV doesn't match tsv in autoshinyhunter.ini."); return true; }
    if (r == Mon::New) found = true;
    else if (FindTargetAnywhere(a, ec, slot))
    {
        found = true;
        g_state.watchSlot = slot;   // it landed elsewhere: watch that slot from now on
        Say(Utils::Format("Gift found in party slot %u; watching that slot now.", (unsigned)slot));
    }
    if (found)
    {
        bool isNew = ec != g_state.lastEc;
        g_state.lastEc = ec;
        if (IsShiny(a)) { LockShiny(a, ec); return true; }
        if (isNew) g_state.resets++;
        g_state.timeoutStreak = 0;
        SaveState();
        Say(Utils::Format("Re-check (%s): not shiny (PSV %u). Resetting.", isNew ? "new" : "same", (unsigned)pk7::Psv(a.pid)));
        BeginReset();
        return true;
    }

    std::string why = g_lastSeen == Mon::ReadFail ? std::string("couldn't read the watched slot")
                    : g_lastSeen == Mon::Other    ? Utils::Format("a different Pokemon is in slot %u", (unsigned)g_state.watchSlot)
                                                  : std::string("the gift never appeared");
    g_lastSeen = Mon::Empty;
    if (g_state.timeoutStreak < g_cfg.maxTimeoutRetries)
    {
        g_state.timeoutStreak++;
        SaveState();
        Say(Utils::Format("Timed out (%u/%u): %s. Resetting.", (unsigned)g_state.timeoutStreak,
                                  (unsigned)g_cfg.maxTimeoutRetries, why.c_str()));
        BeginReset();
        return true;
    }
    g_state.timeoutStreak = 0;
    Stop(Utils::Format("Stopped after repeated timeouts: %s.", why.c_str()));
    return true;
}

// ---------------------------------------------------------------- battery guard
// Checked once a minute (and once per boot, so about once per reset) while a hunt runs or a
// shiny waits to be saved. Low = level 1 or 0 of 5 and not charging. If the power service
// can't be opened, the guard stays off.
static const u64 kBatteryCheckMs = 60 * 1000;
static bool g_ptmTried = false, g_ptmOk = false, g_batteryLow = false;
static u64  g_lastBatteryMs = 0;

static void BatteryCheck(void)
{
    if (!g_cfg.batteryGuard) { g_batteryLow = false; return; }
    if ((!g_state.active || NoHuntMode()) && !g_state.found) return;
    u64 now = osGetTime();
    if (g_lastBatteryMs && now - g_lastBatteryMs < kBatteryCheckMs) return;
    g_lastBatteryMs = now;
    if (!g_ptmTried) { g_ptmTried = true; g_ptmOk = R_SUCCEEDED(ptmuInit()); }
    if (!g_ptmOk) return;
    u8 level = 5, charging = 0;
    if (R_FAILED(PTMU_GetBatteryLevel(&level)) || R_FAILED(PTMU_GetBatteryChargeState(&charging))) return;
    g_batteryLow = level <= 1 && !charging;
    if (g_batteryLow && g_state.active) Stop("Battery low - hunt stopped. Plug in, then L+Down.");
}

// CTRPF opens its menu on Select, which L+Select (status) also contains: refuse while both are held.
static bool AllowMenu(void) { return !Controller::IsKeysDown(kStatusCombo); }

static void HuntCallback(void)
{
    g_padInject = 0;   // the input hook only adds buttons pressed this frame
    bool toggle = Controller::IsKeysDown(kToggleCombo), unlock = Controller::IsKeysDown(kUnlockCombo);
    bool alert = Controller::IsKeysDown(kAlertCombo), scan = Controller::IsKeysDown(kScanCombo);
    bool status = Controller::IsKeysDown(kStatusCombo);
    if (toggle || unlock || alert || scan || status)
    {
        if (Controller::IsKeysDown(Key::DPadDown | Key::Select)) g_comboBlocked = true;
        if (!g_comboHeld && !g_comboBlocked && ++g_comboFrames >= kComboDelayFrames)
        {
            g_comboHeld = true;
            OnCombo(toggle, unlock, alert, scan, status);
            return;
        }
    }
    else { g_comboHeld = false; g_comboBlocked = false; g_comboFrames = 0; }

    if (g_scanning) { ScanStep(); return; }
    BatteryCheck();

    // Egg and chain modes keep working while a shiny lock from a hunt is on. Chain mode skips the reminder.
    if (g_cfg.egg) EggTick();
    else if (g_cfg.chain) { if (g_numScanning) NumScanStep(); ChainTick(); }
    if (g_cfg.chain || (NoHuntMode() && !g_state.found)) return;
    if (g_state.found)
    {
        if (g_cfg.shinyReminder && ++g_nag % kNagFrames == 1)
            Say(Utils::Format(g_batteryLow ? "SHINY FOUND after %u resets - battery low, save NOW!"
                                           : "SHINY FOUND after %u resets - save your game!",
                              (unsigned)g_state.resets));
        return;
    }
    if (!g_state.active) return;
    g_frames++;

    if (g_stage == Stage::Run)
    {
        // Check BEFORE pressing anything this frame.
        pk7::BlockA a;
        u32 ec = 0;
        bool viaPreview = false;
        Mon r = g_cfg.battle ? ReadBattle(a, ec) : ReadTarget(a, ec, viaPreview);
        if (r == Mon::WrongOt)
        {
            Stop(Utils::Format("Stopped: the %s's TSV is %u, autoshinyhunter.ini says %u.", g_cfg.battle ? "encounter" : "gift",
                               (unsigned)pk7::Tsv(a.tid, a.sid), (unsigned)g_cfg.tsv));
            return;
        }
        if (r == Mon::ReadFail || r == Mon::Other) g_lastSeen = r;
        if (r == Mon::New)
        {
            g_state.lastEc = ec;
            g_state.viaPreview = viaPreview;
            if (IsShiny(a)) { LockShiny(a, ec); return; }
            RecordArrival(g_frames);
            AccrueTime(true);
            g_state.resets++;
            g_state.timeoutStreak = 0;
            SaveState();
            Say(Utils::Format("Reset %u - not shiny (PSV %u, %s)", (unsigned)g_state.resets,
                                      (unsigned)pk7::Psv(a.pid), g_cfg.battle ? "battle" : viaPreview ? "preview" : "party"));
            BeginReset();
            return;
        }
        if (g_frames >= RunTimeout()) { HandleTimeout(); return; }
        if (g_frames % g_cfg.mashInterval < g_cfg.pressFrames) PressKeys(Key::A);
        return;
    }

    // Stage::Reset — keep trying until the game resets (the plugin reloads) or give up.
    if (g_frames <= kPreResetDelay) return;
    u32 t = g_frames - kPreResetDelay - 1;
    if (t >= kResetGiveUpFrames) { Say("Reset didn't take after 30 s - re-checking."); g_stage = Stage::Run; g_frames = 0; return; }
    if (t % (kResetHoldFrames + kResetReleaseFrames) < kResetHoldFrames) PressKeys(kResetCombo);
}

// ---------------------------------------------------------------- framework entry points
void PatchProcess(FwkSettings &settings) { settings.AllowSearchEngine = true; }
void OnProcessExit(void) { SaveState(); }

int main(void)
{
    g_titleId = Process::GetTitleID();
    g_game = hunt::FindGame(g_titleId);
    g_dir = "/luma/plugins/" + Hex64(g_titleId);
    g_statePath  = g_dir + "/autoshinyhunter_state.bin";
    g_timingPath = g_dir + "/autoshinyhunter_timing.bin";
    g_scanPath   = g_dir + "/autoshinyhunter_scan.txt";

    std::vector<std::string> warnings;
    LoadConfig(warnings);
    g_badgeHidden = !g_cfg.shinyBadge;
    LoadState();
    LoadTiming();
    InstallInputHook();
    ResolveChain(warnings);

    // A new target species starts a fresh count, but never silently drops a shiny lock.
    if (g_cfg.hasSpecies && !NoHuntMode() && g_state.species != g_cfg.species)
    {
        u32 found = g_state.found, pid = g_state.foundPid;
        std::memset(&g_state, 0, sizeof(g_state));
        g_state.magic = kMagic;
        g_state.found = found; g_state.foundPid = pid;
        g_state.species = g_cfg.species;
        SaveState();
    }
    if (g_state.found || !g_cfgOk) g_state.active = 0;
    if (g_state.active && NoHuntMode())
    {
        g_state.active = 0;   // egg and chain modes never hunt; the count, time and lock stay as they are
        SaveState();
        warnings.insert(warnings.begin(), Utils::Format("%s mode: the hunt is paused. Switch mode back and press L+Down to resume.",
                                                        g_cfg.egg ? "Egg" : "Chain"));
    }
    if (g_state.active && g_cfgOk && (g_cfg.battle != (g_state.watchSlot == kBattleSlot)))
    {
        g_state.active = 0;   // mode changed in the ini mid-hunt: start again with L+Down
        SaveState();
        warnings.insert(warnings.begin(), "mode changed in autoshinyhunter.ini, so the hunt was stopped.");
    }
    // stop_after: checked on the fresh boot after the last reset, so the game is left at the
    // title screen, never sitting on a received gift or in a battle.
    bool stoppedAfter = false;
    if (g_state.active && g_cfgOk && g_cfg.stopAfter && g_state.resets - g_state.sessionStart >= g_cfg.stopAfter)
    {
        g_state.active = 0;
        SetLastTick(0);
        SaveState();
        stoppedAfter = true;
    }

    PluginMenu *menu = new PluginMenu("Auto Shiny Hunter", 1, 0, 0,
        "Soft-reset hunts for gifts and static encounters, plus egg and chain modes. Settings: autoshinyhunter.ini.\n"
        "L+Down: start/stop (egg: list eggs, chain: overlay). L+Select: status. L+Left: scan (chain: number search).\n"
        "L+Up: clear lock. L+Right: hide badge.");
    menu->SynchronizeWithFrame(true);
    menu->Callback(HuntCallback);
    menu->OnOpening = AllowMenu;   // must be set before Run
    OSD::Run(ShinyBadge);
    OSD::Run(ChainOverlay);

    std::string game = g_game ? g_game->name : ("unknown title " + Hex64(g_titleId));
    Say(Utils::Format("Auto Shiny Hunter %s - %s", kVersion, game.c_str()));
    if (!g_cfgOk) Say(g_cfgError);
    for (size_t i = 0; i < warnings.size() && i < 2; i++) Say(warnings[i]);
    if (!NoHuntMode() && !InputHookProblem().empty()) Say(InputHookProblem());   // egg/chain modes press nothing
    if (g_game && !g_game->verified && !g_cfg.partyAddress && g_party)
        Say(Utils::Format("%s party address is unconfirmed; starting the hunt checks it.", g_game->name));
    if (g_cfgOk && g_cfg.battle && g_game && g_game->battle && !g_game->battleVerified && !g_cfg.battleAddress)
        Say(Utils::Format("%s battle addresses are unconfirmed. Watch the first run.", g_game->name));

    if (stoppedAfter)
    {
        Say(Utils::Format("Stopped after %u resets (stop_after). Total: %u. L+Down starts another session.",
                                  (unsigned)(g_state.resets - g_state.sessionStart), (unsigned)g_state.resets));
        Say(SessionSummary());
    }
    else if (g_state.found && !g_cfg.chain) Say("SHINY LOCK ON - L+Up clears it");
    else if (g_state.active) Say(Utils::Format("Resuming hunt (resets: %u)", (unsigned)g_state.resets));
    else if (g_cfgOk && g_cfg.egg) Say("Egg mode. L+Down lists the eggs in your party.");
    else if (g_cfgOk && g_cfg.chain) Say("Chain mode. L+Down: overlay. L+Select: chain status. L+Left: number search.");
    else if (g_cfgOk)        Say(Utils::Format("Target #%u (%s). Ready: L+Down to start", (unsigned)g_cfg.species,
                                                       g_cfg.battle ? "battle" : "gift"));
    else                     Say("Fix autoshinyhunter.ini, then restart the game.");
    menu->Run();
    delete menu;
    return 0;
}

} // namespace CTRPluginFramework
