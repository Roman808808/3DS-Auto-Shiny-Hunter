// main.cpp — Auto Shiny Hunter v1.2: soft-reset hunts for gift Pokémon and static encounters
// in Pokémon Sun, Moon, Ultra Sun and Ultra Moon.
// 3GX plugin for Luma3DS, built with CTRPluginFramework. Settings come from autoshinyhunter.ini on the
// SD card, so nothing has to be recompiled. See README.md for setup.
//
// Controls
//   L + D-Pad Down  : start / stop the hunt (starts stopped)
//   L + D-Pad Up    : clear the "shiny found" lock
//   L + D-Pad Right : hide / show the "SHINY!" badge (shiny_badge = no starts it hidden)
//   L + D-Pad Left  : scan memory for the target species (hunt must be stopped)

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <cstring>
#include <string>
#include "pk7crypt.hpp"
#include "hunt_config.hpp"

namespace CTRPluginFramework
{

static const char *kVersion = "2.0.0-dev";

// ---------------------------------------------------------------- fixed settings
static const u32 kToggleCombo = Key::L | Key::DPadDown;
static const u32 kUnlockCombo = Key::L | Key::DPadUp;
static const u32 kAlertCombo  = Key::L | Key::DPadRight;
static const u32 kScanCombo   = Key::L | Key::DPadLeft;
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
    const char *locked = hunt::ShinyLockedName(g_cfg.species);
    if (locked && !g_cfg.ignoreShinyLock)
        return Utils::Format("%s (#%u) is shiny-locked in Gen 7. Hunt refused.", locked, (unsigned)g_cfg.species);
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
    if (!g_nHits) { OSD::Notify("Scan done: species not found. Scan while it's on screen or in the party."); return; }
    OSD::Notify(Utils::Format("Scan done: %u hit(s), saved to autoshinyhunter_scan.txt", (unsigned)g_nHits));
    for (u32 i = 0; i < g_nHits && i < 6; i++)
        OSD::Notify(Utils::Format("%08X  PID %08X  TSV %u%s", (unsigned)g_hit[i], (unsigned)g_hitPid[i],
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
    if (pct / 25 != g_lastPct / 25 && pct < 100) OSD::Notify(Utils::Format("Scanning... %u%%", (unsigned)pct));
    g_lastPct = pct;
    if (g_scanRange >= kScanRangeCount) FinishScan();
}

// ---------------------------------------------------------------- shiny badge
// One small dark box, a gold outline and one word, top screen only, only while the shiny
// lock is on. Nothing is drawn during the hunt. L + D-Pad Right hides or shows it;
// shiny_badge = no in the ini makes it start hidden.
static bool g_badgeHidden = false;
static const Color kGold = Color(255, 210, 0), kInk = Color(18, 18, 38);

static bool ShinyBadge(const Screen &scr)
{
    if (!g_state.found || g_badgeHidden || !scr.IsTop) return false;
    scr.DrawRect(322, 6, 72, 20, kInk, true);
    scr.DrawRect(321, 5, 74, 22, kGold, false);
    scr.DrawSysfont("SHINY!", 334, 8, kGold);
    return true;
}

// ---------------------------------------------------------------- hunt
enum class Stage { Run, Reset };
static Stage g_stage = Stage::Run;
static u32 g_frames = 0, g_nag = 0;
static bool g_comboHeld = false;
static Mon g_lastSeen = Mon::Empty;

static void Stop(const std::string &why)
{
    g_state.active = 0;
    SaveState();
    g_stage = Stage::Run;
    g_frames = 0;
    OSD::Notify(why);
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
               "Date              Game         Species  Resets  PID       EC\n";
    std::string game = g_game ? g_game->name : Hex64(g_titleId);
    text += Utils::Format("%s  %-11s  #%-6u  %-6u  %08X  %08X\n", NowText().c_str(), game.c_str(),
                          (unsigned)a.species, (unsigned)g_state.resets, (unsigned)a.pid, (unsigned)ec);
    f.Write(text.c_str(), text.size());
    f.Close();
}

static void LockShiny(const pk7::BlockA &a, u32 ec)
{
    g_state.found = 1;
    g_state.active = 0;
    g_state.foundPid = a.pid;
    SaveState();
    LogCompletedHunt(a, ec);
    g_badgeHidden = !g_cfg.shinyBadge; g_nag = 0;
    OSD::Notify(Utils::Format("SHINY after %u resets! Save your game.", (unsigned)g_state.resets));
}
static void BeginReset(void) { g_stage = Stage::Reset; g_frames = 0; }

static void OnCombo(bool toggle, bool unlock, bool alert, bool scan)
{
    if (alert && g_state.found) { g_badgeHidden = !g_badgeHidden; return; }
    if (unlock && g_state.found) { g_state.found = 0; SaveState(); OSD::Notify("Shiny lock cleared."); return; }
    if (scan)
    {
        if (g_state.active) { OSD::Notify("Stop the hunt (L+Down) before scanning."); return; }
        if (g_scanning) { g_scanning = false; OSD::Notify("Scan cancelled."); return; }
        if (!g_cfg.hasSpecies) { OSD::Notify(g_cfgError); return; }
        BeginScan();
        OSD::Notify(Utils::Format("Scanning for species #%u... (L+Left cancels)", (unsigned)g_cfg.species));
        return;
    }
    if (!toggle) return;
    if (g_state.found) { OSD::Notify("Shiny lock is on. L+Up clears it."); return; }
    if (g_scanning) { OSD::Notify("Finish or cancel the scan first."); return; }
    if (g_state.active) { Stop("Hunt stopped."); return; }

    std::string note;
    std::string err = StartChecks(note);
    if (!err.empty()) { OSD::Notify(err); return; }
    if (!note.empty()) OSD::Notify(note);
    g_state.active = 1;
    g_state.timeoutStreak = 0;
    g_state.sessionStart = g_state.resets;
    SaveState();
    g_stage = Stage::Run; g_frames = 0;
    if (g_cfg.battle)
        OSD::Notify(Utils::Format("Hunt started: battle mode, %u copies watched (resets: %u)",
                                  (unsigned)g_nBattle, (unsigned)g_state.resets));
    else
        OSD::Notify(Utils::Format("Hunt started: watching party slot %u (resets: %u)",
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
        OSD::Notify(Utils::Format("Re-check (%s): not shiny (PSV %u). Resetting.", isNew ? "new" : "same", (unsigned)pk7::Psv(a.pid)));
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
        OSD::Notify(Utils::Format("Gift found in party slot %u; watching that slot now.", (unsigned)slot));
    }
    if (found)
    {
        bool isNew = ec != g_state.lastEc;
        g_state.lastEc = ec;
        if (IsShiny(a)) { LockShiny(a, ec); return true; }
        if (isNew) g_state.resets++;
        g_state.timeoutStreak = 0;
        SaveState();
        OSD::Notify(Utils::Format("Re-check (%s): not shiny (PSV %u). Resetting.", isNew ? "new" : "same", (unsigned)pk7::Psv(a.pid)));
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
        OSD::Notify(Utils::Format("Timed out (%u/%u): %s. Resetting.", (unsigned)g_state.timeoutStreak,
                                  (unsigned)g_cfg.maxTimeoutRetries, why.c_str()));
        BeginReset();
        return true;
    }
    g_state.timeoutStreak = 0;
    Stop(Utils::Format("Stopped after repeated timeouts: %s.", why.c_str()));
    return true;
}

static void HuntCallback(void)
{
    bool toggle = Controller::IsKeysDown(kToggleCombo), unlock = Controller::IsKeysDown(kUnlockCombo);
    bool alert = Controller::IsKeysDown(kAlertCombo), scan = Controller::IsKeysDown(kScanCombo);
    if (toggle || unlock || alert || scan)
    {
        if (!g_comboHeld) { g_comboHeld = true; OnCombo(toggle, unlock, alert, scan); return; }
    }
    else g_comboHeld = false;

    if (g_scanning) { ScanStep(); return; }

    if (g_state.found)
    {
        if (g_cfg.shinyReminder && ++g_nag % kNagFrames == 1)
            OSD::Notify(Utils::Format("SHINY FOUND after %u resets (PID %08X) - save your game!",
                                      (unsigned)g_state.resets, (unsigned)g_state.foundPid));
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
            g_state.resets++;
            g_state.timeoutStreak = 0;
            SaveState();
            OSD::Notify(Utils::Format("Reset %u - not shiny (PSV %u, %s)", (unsigned)g_state.resets,
                                      (unsigned)pk7::Psv(a.pid), g_cfg.battle ? "battle" : viaPreview ? "preview" : "party"));
            BeginReset();
            return;
        }
        if (g_frames >= RunTimeout()) { HandleTimeout(); return; }
        if (g_frames % g_cfg.mashInterval < g_cfg.pressFrames) Controller::InjectKey(Key::A);
        return;
    }

    // Stage::Reset — keep trying until the game resets (the plugin reloads) or give up.
    if (g_frames <= kPreResetDelay) return;
    u32 t = g_frames - kPreResetDelay - 1;
    if (t >= kResetGiveUpFrames) { OSD::Notify("Reset didn't take after 30 s - re-checking."); g_stage = Stage::Run; g_frames = 0; return; }
    if (t % (kResetHoldFrames + kResetReleaseFrames) < kResetHoldFrames) Controller::InjectKey(kResetCombo);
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

    // A new target species starts a fresh count, but never silently drops a shiny lock.
    if (g_cfg.hasSpecies && g_state.species != g_cfg.species)
    {
        u32 found = g_state.found, pid = g_state.foundPid;
        std::memset(&g_state, 0, sizeof(g_state));
        g_state.magic = kMagic;
        g_state.found = found; g_state.foundPid = pid;
        g_state.species = g_cfg.species;
        SaveState();
    }
    if (g_state.found || !g_cfgOk) g_state.active = 0;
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
        SaveState();
        stoppedAfter = true;
    }

    PluginMenu *menu = new PluginMenu("Auto Shiny Hunter", 1, 0, 0,
        "Soft-reset hunts for gifts and static encounters. Settings: autoshinyhunter.ini.\n"
        "L+Down: start/stop. L+Left: scan. L+Up: clear lock. L+Right: hide badge.");
    menu->SynchronizeWithFrame(true);
    menu->Callback(HuntCallback);
    OSD::Run(ShinyBadge);

    std::string game = g_game ? g_game->name : ("unknown title " + Hex64(g_titleId));
    OSD::Notify(Utils::Format("Auto Shiny Hunter %s - %s", kVersion, game.c_str()));
    if (!g_cfgOk) OSD::Notify(g_cfgError);
    for (size_t i = 0; i < warnings.size() && i < 2; i++) OSD::Notify(warnings[i]);
    if (g_game && !g_game->verified && !g_cfg.partyAddress && g_party)
        OSD::Notify(Utils::Format("%s party address is unconfirmed; starting the hunt checks it.", g_game->name));
    if (g_cfgOk && g_cfg.battle && g_game && g_game->battle && !g_game->battleVerified && !g_cfg.battleAddress)
        OSD::Notify(Utils::Format("%s battle addresses are unconfirmed. Watch the first run.", g_game->name));

    if (stoppedAfter)
        OSD::Notify(Utils::Format("Stopped after %u resets (stop_after). Total: %u. L+Down starts another session.",
                                  (unsigned)(g_state.resets - g_state.sessionStart), (unsigned)g_state.resets));
    else if (g_state.found)  OSD::Notify("SHINY LOCK ON - L+Up clears it");
    else if (g_state.active) OSD::Notify(Utils::Format("Resuming hunt (resets: %u)", (unsigned)g_state.resets));
    else if (g_cfgOk)        OSD::Notify(Utils::Format("Target #%u (%s). Ready: L+Down to start", (unsigned)g_cfg.species,
                                                       g_cfg.battle ? "battle" : "gift"));
    else                     OSD::Notify("Fix autoshinyhunter.ini, then restart the game.");
    menu->Run();
    delete menu;
    return 0;
}

} // namespace CTRPluginFramework
