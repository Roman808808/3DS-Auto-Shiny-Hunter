// test_hunt.cpp — PC simulation of the hunt: fake party memory, simulated resets.
// Build:  g++ -std=gnu++17 -O1 -Isim -I../Includes test_hunt.cpp -o test_hunt && ./test_hunt
#include "../Sources/main.cpp"
#include <cstdlib>
#include <iostream>
#include <random>

using namespace CTRPluginFramework;
using namespace pk7;

static const char *kOrders[24] = {
    "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
    "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA"};

static void Encrypt(uint8_t *data)
{
    uint16_t sum = 0;
    for (uint32_t i = kDataStart; i < kStoredSize; i += 2) sum += rd16(data + i);
    wr16(data + 0x06, sum);
    uint8_t tmp[kStoredSize];
    std::memcpy(tmp, data, kStoredSize);
    uint32_t sv = ((rd32(data) >> 13) & 31) % 24;
    for (int pos = 0; pos < 4; pos++)
        std::memcpy(data + kDataStart + pos * kBlockSize, tmp + kDataStart + (kOrders[sv][pos] - 'A') * kBlockSize, kBlockSize);
    Crypt(data);
}

static std::mt19937 rng(77);
static const u16 TID = 12345, SID = 54321;
static const u16 MYTSV = (TID ^ SID) >> 4;

static void PutMon(u32 slot, u16 species, bool shiny, u16 tid = TID, u16 sid = SID, u32 ec = 0, int egg = -1, u32 esv = 0xFFFF)
{
    uint8_t d[kStoredSize];
    for (auto &b : d) b = (uint8_t)rng();
    if (!ec) ec = rng() | 1;
    d[0] = (u8)ec; d[1] = (u8)(ec >> 8); d[2] = (u8)(ec >> 16); d[3] = (u8)(ec >> 24);
    u16 tsv = (tid ^ sid) >> 4;
    u32 pid;
    do { pid = rng(); } while (!shiny && Psv(pid) == tsv);
    if (shiny) { u16 hi = (u16)(pid >> 16); u16 lo = (u16)(hi ^ (tsv << 4) ^ (pid & 0xF)); pid = ((u32)hi << 16) | lo; }
    if (esv <= 4095) { u16 hi = (u16)(pid >> 16); pid = ((u32)hi << 16) | (u16)(hi ^ (esv << 4) ^ (pid & 0xF)); }
    if (egg == -1) d[0x77] &= ~0x40;           // not an egg unless asked
    else d[0x77] = (u8)((d[0x77] & ~0x40) | (egg ? 0x40 : 0));
    wr16(d + 0x08, species); wr16(d + 0x0C, tid); wr16(d + 0x0E, sid);
    std::memcpy(d + 0x18, &pid, 4);
    Encrypt(d);
    u32 at = 0x33F7FA44 + (slot - 1) * 0x1E4 - sim::memBase;
    std::memset(&sim::mem[at], 0, 0x1E4);
    std::memcpy(&sim::mem[at], d, kStoredSize);
}
// Writes an encrypted Pokemon at any mapped address (for scanner tests).
static void PutAt(u32 addr, u16 species, u32 ec)
{
    uint8_t d[kStoredSize];
    for (auto &b : d) b = (uint8_t)rng();
    d[0] = (u8)ec; d[1] = (u8)(ec >> 8); d[2] = (u8)(ec >> 16); d[3] = (u8)(ec >> 24);
    wr16(d + 0x08, species); wr16(d + 0x0C, TID); wr16(d + 0x0E, SID);
    u32 pid = 0x184F7552; std::memcpy(d + 0x18, &pid, 4);
    Encrypt(d);
    std::memcpy(reinterpret_cast<void *>((uintptr_t)addr), d, kStoredSize);
}
// An encrypted Pokemon with your TID/SID at any mapped address (battle copies store yours).
static void MakeAt(u32 addr, u16 species, bool shiny, u32 ec, bool corrupt = false)
{
    uint8_t d[kStoredSize];
    for (auto &b : d) b = (uint8_t)rng();
    d[0] = (u8)ec; d[1] = (u8)(ec >> 8); d[2] = (u8)(ec >> 16); d[3] = (u8)(ec >> 24);
    u32 pid;
    do { pid = rng(); } while (!shiny && Psv(pid) == MYTSV);
    if (shiny) { u16 hi = (u16)(pid >> 16); pid = ((u32)hi << 16) | (u16)(hi ^ (MYTSV << 4) ^ (pid & 0xF)); }
    wr16(d + 0x08, species); wr16(d + 0x0C, TID); wr16(d + 0x0E, SID);
    std::memcpy(d + 0x18, &pid, 4);
    Encrypt(d);
    if (corrupt) d[0x80] ^= 0x5A;   // half-written data: checksum fails
    std::memcpy(reinterpret_cast<void *>((uintptr_t)addr), d, kStoredSize);
}
static const u32 kB[5] = { 0x3002F9A0, 0x30030544, 0x3254F4AC, 0x32991CBC, 0x32993404 };
static void ClearBattle() { for (u32 a : kB) std::memset(reinterpret_cast<void *>((uintptr_t)a), 0, kStoredSize); }
static void PutBattle(u16 species, bool shiny, u32 ec, int only = -1)
{
    for (int i = 0; i < 5; i++) if (only < 0 || only == i) MakeAt(kB[i], species, shiny, ec);
}
static void ClearSlot(u32 slot) { std::memset(&sim::mem[0x33F7FA44 + (slot - 1) * 0x1E4 - sim::memBase], 0, 0x1E4); }
static void FreshParty(int n) { std::memset(sim::mem, 0, sim::memSize); for (int s = 1; s <= n; s++) PutMon(s, 10 + s, false); }

static void WriteIni(const std::string &t, const std::string &path = "/luma/plugins/autoshinyhunter.ini")
{
    FILE *f = std::fopen(sim::Path(path).c_str(), "wb"); std::fwrite(t.data(), 1, t.size(), f); std::fclose(f);
}
static void Wipe() { if (std::system(("rm -rf " + sim::root + " && mkdir -p " + sim::root).c_str())) std::exit(2); }

// A soft reset restarts the game process, so every static starts over.
static void Boot()
{
    g_cfg = hunt::Config(); g_cfgOk = false; g_cfgError.clear(); g_cfgPath.clear();
    g_game = nullptr; g_party = g_stride = 0;
    g_timing = { kTimingMagic, 0, 0, 0 };
    g_scanning = false; g_badgeHidden = false;
    g_ptmTried = false; g_ptmOk = false; g_batteryLow = false; g_lastBatteryMs = 0;
    g_numScanning = false; g_nNum = 0; g_numRounds = 0; g_numFull = false;
    g_overlayOn = false; g_chainNow = 0; g_chainBest = 0; g_chainTick = 0; g_chainAddr = 0;
    g_dexNow = 0; g_dexBest = 0; g_dexSpecies = 0; g_dexLevel = 0; g_dexAddr = 0; g_levelsAddr = 0; g_levelsOk = false;
    sim::osds.clear(); sim::osd = nullptr;
    g_stage = Stage::Run; g_frames = 0; g_nag = 0; g_comboHeld = false; g_lastSeen = Mon::Empty;
    sim::notes.clear(); sim::resetPresses = 0;
    CTRPluginFramework::main();
}
static void Frame(u32 keys = 0) { sim::keysDown = keys; sim::injected = 0; sim::callback(); }
static void Press(u32 combo) { for (u32 i = 0; i < kComboDelayFrames; i++) Frame(combo); Frame(0); }
// A long message arrives as two notifications ("... -" then "- ..."); rejoin such pairs to search it whole.
static bool Joins(const std::string &a, const std::string &b)
{
    return a.size() > 2 && a.compare(a.size() - 2, 2, " -") == 0 && b.compare(0, 2, "- ") == 0;
}
static bool Saw(const std::string &s)
{
    auto &n = sim::notes;
    for (size_t i = 0; i < n.size(); i++)
        if (n[i].find(s) != std::string::npos ||
            (i + 1 < n.size() && Joins(n[i], n[i + 1]) &&
             (n[i].substr(0, n[i].size() - 2) + " " + n[i + 1].substr(2)).find(s) != std::string::npos))
            return true;
    return false;
}
static void Dump() { for (auto &n : sim::notes) std::cout << "    | " << n << "\n"; }

static std::string ReadFile(const std::string &path)
{
    FILE *f = std::fopen(sim::Path(path).c_str(), "rb");
    if (!f) return "";
    std::string t; char b[512]; size_t n;
    while ((n = std::fread(b, 1, sizeof b, f)) > 0) t.append(b, n);
    std::fclose(f);
    return t;
}
static int Count(const std::string &t, const std::string &sub)
{
    int c = 0;
    for (size_t p = t.find(sub); p != std::string::npos; p = t.find(sub, p + 1)) c++;
    return c;
}

static int g_fail = 0;
static void Check(bool ok, const char *what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (!ok) { g_fail++; Dump(); } }

static const u32 TOGGLE = Key::L | Key::DPadDown, UNLOCK = Key::L | Key::DPadUp;
static const u32 SCAN = Key::L | Key::DPadLeft;

// ---------------------------------------------------------------- config parser
static void TestParser()
{
    std::cout << "parser\n";
    hunt::Config c;
    auto r = hunt::ParseConfig("species = 772\ntsv = 1234 ; mine\n# comment\nslot=auto\nmode=gift\n", c);
    Check(r.Ok() && c.species == 772 && c.hasTsv && c.tsv == 1234 && c.slot == 0, "basic file");
    r = hunt::ParseConfig("SPECIES = 0x304\r\nTsv = none\r\n", c);
    Check(r.Ok() && c.species == 772 && !c.hasTsv, "hex, CRLF, case, tsv none");
    r = hunt::ParseConfig("tsv = 0\n", c);
    Check(!r.Ok() && r.errors[0] == "species is missing", "missing species is an error");
    r = hunt::ParseConfig("species = 772\ntsv = 0\n", c);
    Check(r.Ok() && c.hasTsv && c.tsv == 0, "TSV 0 is a real TSV");
    r = hunt::ParseConfig("species = 900\n", c);
    Check(!r.Ok(), "species out of range");
    r = hunt::ParseConfig("species = 77x\n", c);
    Check(!r.Ok(), "junk after number");
    r = hunt::ParseConfig("species = 795\nmode = battle\nbattle_address = 0x3002F9A0\n", c);
    Check(r.Ok() && c.battle && c.battleAddress == 0x3002F9A0, "mode = battle, battle_address");
    r = hunt::ParseConfig("species = 795\nmode = wild\n", c);
    Check(!r.Ok(), "unknown mode refused");
    r = hunt::ParseConfig("species = 772\nslot = 7\n", c);
    Check(!r.Ok(), "slot 7 refused");
    r = hunt::ParseConfig("species = 772\nfoo = 1\n", c);
    Check(r.Ok() && r.warnings.size() == 1, "unknown key is a warning");
    r = hunt::ParseConfig("species = 772\nmash_interval = 4\n", c);
    Check(r.Ok() && c.pressFrames == 2, "press_frames follows a short mash_interval");
    r = hunt::ParseConfig("species = 772\nmash_interval = 4\npress_frames = 4\n", c);
    Check(!r.Ok(), "press_frames >= mash_interval refused");
    r = hunt::ParseConfig("species = 772\nparty_address = 0x33F7FA46\n", c);
    Check(!r.Ok(), "unaligned address refused");
    r = hunt::ParseConfig("species = 772\nno equals sign\n", c);
    Check(!r.Ok() && r.errors[0].rfind("line 2", 0) == 0, "line numbers in errors");
    r = hunt::ParseConfig("species = 772\nshiny_badge = no\n", c);
    Check(r.Ok() && !c.shinyBadge, "shiny_badge = no");
    r = hunt::ParseConfig("species = 772\n", c);
    Check(r.Ok() && c.shinyBadge, "shiny_badge defaults to yes");
    r = hunt::ParseConfig("species = 772\nshiny_badge = maybe\n", c);
    Check(!r.Ok(), "shiny_badge = maybe refused");
    r = hunt::ParseConfig("species = 772\nstop_after = 500\nshiny_reminder = no\n", c);
    Check(r.Ok() && c.stopAfter == 500 && !c.shinyReminder, "stop_after, shiny_reminder");
    r = hunt::ParseConfig("species = 772\nstop_after = -1\n", c);
    Check(!r.Ok(), "stop_after = -1 refused");
    Check(hunt::ShinyLockedName(785) && !hunt::ShinyLockedName(772) && !hunt::ShinyLockedName(25), "lock list");
    Check(hunt::ShinyLockedName(382, 1) && hunt::ShinyLockedName(252, 1) && !hunt::ShinyLockedName(785, 1)
          && !hunt::ShinyLockedName(377, 1) && !hunt::ShinyLockedName(380, 1) && !hunt::ShinyLockedName(382, 0), "ORAS lock list");
    Check(hunt::ShinyLockedName(716, 2) && hunt::ShinyLockedName(150, 2) && hunt::ShinyLockedName(144, 2)
          && hunt::ShinyLockedName(448, 2) && !hunt::ShinyLockedName(448, 1)
          && !hunt::ShinyLockedName(150, 1) && !hunt::ShinyLockedName(142, 2), "X/Y lock list (Korrina's Lucario included)");
}

// Runs frames until the game would reset (plugin presses the reset combo) or `limit` frames pass.
static bool RunUntilReset(u32 limit, std::function<void(u32)> onFrame = nullptr)
{
    for (u32 f = 0; f < limit; f++)
    {
        if (onFrame) onFrame(f);
        Frame();
        if (sim::injected == (Key::L | Key::R | Key::Start)) return true;
    }
    return false;
}

extern "C" void ash_InputHookCb(void) {}

int main()
{
    sim::mem = sim::Map(sim::memBase, sim::memSize);
    sim::Map(0x08100000, 0x3000);                 // three mapped heap pages
    sim::Map(0x08200000, 0x1000, 0);              // mapped but not readable: touching it crashes the test
    sim::Map(0x3002F000, 0x2000);                 // battle memory (Ultra Sun / Ultra Moon copies)
    sim::Map(0x3254F000, 0x1000);
    sim::Map(0x32991000, 0x3000);
    TestParser();
    const std::string ini = "species = 772\ntsv = " + std::to_string(MYTSV) + "\n";

    std::cout << "no config\n";
    Wipe(); FreshParty(5); Boot();
    Check(Saw("No autoshinyhunter.ini found"), "missing ini reported");
    Press(TOGGLE);
    Check(!g_state.active, "hunt refuses to start");

    std::cout << "normal hunt, auto slot\n";
    Wipe(); WriteIni(ini); FreshParty(5); Boot();
    Check(Saw("Auto Shiny Hunter 3.0.0 - Ultra Sun") && Saw("Target #772 (gift)"), "launch messages");
    Press(TOGGLE);
    Check(g_state.active && g_state.watchSlot == 6 && Saw("watching party slot 6"), "auto slot = 6");
    bool reset = RunUntilReset(3000, [](u32 f) { if (f == 400) PutMon(6, 772, false); });
    Check(reset && g_state.resets == 1 && Saw("Reset 1 - not shiny"), "non-shiny -> reset 1");
    // the game resets: party reloads from the save (5 Pokémon), plugin reloads
    for (int i = 2; i <= 4; i++)
    {
        FreshParty(5); Boot();
        Check(Saw("Resuming hunt (resets: " + std::to_string(i - 1) + ")"), "resumes after reset");
        u32 arrive = 400 + rng() % 50;
        reset = RunUntilReset(3000, [arrive](u32 f) { if (f == arrive) PutMon(6, 772, false); });
        Check(reset && g_state.resets == (u32)i, "next reset counted");
    }
    FreshParty(5); Boot();
    bool pressedAfter = false;
    reset = RunUntilReset(4000, [&](u32 f) { if (f == 400) PutMon(6, 772, true); if (g_state.found && sim::injectCount) pressedAfter = true; });
    Check(!reset && g_state.found && !g_state.active && Saw("SHINY after 4 resets"), "shiny locks, no reset");
    Screen top;
    Check(sim::osd && sim::osd(top), "badge drawn");
    sim::injectCount = 0;
    for (int i = 0; i < 600; i++) Frame();
    Check(sim::injectCount == 0, "no input at all while locked");
    FreshParty(5); Boot();
    Check(Saw("SHINY LOCK ON") && !g_state.active, "lock survives a reboot");
    Press(TOGGLE);
    Check(!g_state.active && Saw("Shiny lock is on"), "can't start while locked");
    Press(UNLOCK);
    Check(!g_state.found, "L+Up clears the lock");

    std::cout << "shiny_badge = no\n";
    Wipe(); WriteIni(ini + "shiny_badge = no\n"); FreshParty(5); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, true); });
    Check(!reset && g_state.found && Saw("SHINY after"), "shiny still locks and announces");
    Check(!sim::osd(top), "badge not drawn");
    Press(Key::L | Key::DPadRight);
    Check(sim::osd(top), "L+Right shows it");
    Press(Key::L | Key::DPadRight);
    Check(!sim::osd(top), "L+Right hides it again");
    FreshParty(5); Boot();
    Check(Saw("SHINY LOCK ON") && !sim::osd(top), "stays hidden after a reboot");

    std::cout << "refusals\n";
    Wipe(); WriteIni(ini); FreshParty(6); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("Party reads as full"), "full party refused");
    Wipe(); WriteIni(ini); FreshParty(0); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("No Pokemon in party slot 1"), "save not loaded / wrong address refused");
    Wipe(); WriteIni("species = 785\n"); FreshParty(5); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("Tapu Koko (#785) is shiny-locked in Ultra Sun"), "shiny-locked species refused, game named");
    Wipe(); WriteIni("species = 785\nignore_shiny_lock = yes\n"); FreshParty(5); Boot(); Press(TOGGLE);
    Check(g_state.active, "ignore_shiny_lock overrides");
    sim::titleId = 0x000400000011C500ull;
    Wipe(); WriteIni("species = 382\nmode = battle\n"); FreshParty(5); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("Kyogre (#382) is shiny-locked in Alpha Sapphire"), "ORAS lock list used in Alpha Sapphire");
    Wipe(); WriteIni("species = 785\n"); FreshParty(5); Boot(); Press(TOGGLE);
    Check(!Saw("shiny-locked"), "Gen 7 lock list not used in Alpha Sapphire");
    sim::titleId = 0x00040000001B5000ull;
    Wipe(); WriteIni(ini + "slot = 3\n"); FreshParty(5); Boot(); Press(TOGGLE);
    Check(g_state.active && g_state.watchSlot == 3 && Saw("Slot 3 holds data"), "occupied manual slot trusted, with a note");
    {
        bool split = false, fits = true;
        for (auto &n : sim::notes) { if (n.rfind("Slot 3 holds data", 0) == 0) split = n.find("Watching") == std::string::npos && n.back() == '-'; fits &= n.size() <= 60; }
        Check(split && fits && Saw("Slot 3 holds data (likely leftover from a Pokemon that left the party). Watching it anyway."),
              "long message split into two lines, rejoins exactly");
    }
    Wipe(); WriteIni(ini); FreshParty(5); sim::titleId = 0x0004000000164800ull; Boot();
    Check(Saw("- Sun") && g_party == 0x34195E10 && g_stride == 0x1E4 && !Saw("unconfirmed"), "Sun: built-in address");
    sim::titleId = 0x0004000000175E00ull; Boot();
    Check(Saw("- Moon") && g_party == 0x34195E10 && g_stride == 0x1E4 && !Saw("unconfirmed"), "Moon: built-in address");
    sim::titleId = 0x000400000011C500ull; Boot();
    Check(Saw("- Alpha Sapphire") && g_party == 0x08CFB26C && g_stride == 0x1E4 && !Saw("unconfirmed"), "Alpha Sapphire: built-in address");
    Check(g_nBattle == 4 && g_battle[0] == 0x081FEEC8 && g_battle[3] == 0x08805698, "Alpha Sapphire: built-in battle copies");
    sim::titleId = 0x000400000011C400ull; Boot();
    Check(Saw("- Omega Ruby") && g_party == 0x08CFB26C && g_stride == 0x1E4 && !Saw("unconfirmed"), "Omega Ruby: built-in address");
    sim::titleId = 0x00040000001B5100ull; Wipe(); WriteIni(ini); FreshParty(5); Boot();
    Check(!Saw("unconfirmed"), "Ultra Moon confirmed");
    Press(TOGGLE);
    Check(g_state.active, "Ultra Moon starts");
    sim::titleId = 0x0004000000ABCD00ull; Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("No party address known for this game"), "unknown game without party_address refused");
    sim::titleId = 0x00040000001B5000ull;

    std::cout << "leftover data in an empty slot\n";
    Wipe(); WriteIni(ini); FreshParty(5); PutMon(6, 99, false); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("If a slot is empty in-game, set slot"), "auto: full-party error points to slot =");
    WriteIni(ini + "slot = 6\n"); FreshParty(5); PutMon(6, 99, false); Boot(); Press(TOGGLE);
    Check(g_state.active && g_state.watchSlot == 6 && Saw("Slot 6 holds data"), "slot = 6 starts despite leftover data");
    reset = RunUntilReset(3000, [](u32 f) { if (f == 500) PutMon(6, 772, false); });
    Check(reset && g_state.resets == 1, "gift overwriting the leftover is detected");
    FreshParty(5); PutMon(6, 99, false); Boot();
    reset = RunUntilReset(3000, [](u32 f) { if (f == 500) PutMon(6, 772, true); });
    Check(!reset && g_state.found, "shiny over leftover data locks");
    // leftover data of the TARGET species must not be taken for the gift
    Wipe(); WriteIni(ini + "slot = 6\n"); FreshParty(5); PutMon(6, 772, true, TID, SID, 0x1234567); Boot(); Press(TOGGLE);
    for (int i = 0; i < 300; i++) Frame();
    Check(g_state.active && !g_state.found && g_state.resets == 0, "leftover shiny Type: Null ignored");
    reset = RunUntilReset(3000, [](u32 f) { if (f == 200) PutMon(6, 772, false); });
    Check(reset && g_state.resets == 1, "real gift after leftover target detected");
    FreshParty(5); PutMon(6, 772, true, TID, SID, 0x1234567); Boot();
    reset = RunUntilReset(4000);
    Check(!g_state.found && Saw("Timed out (1/2)"), "leftover target ignored on timeout re-check too");

    std::cout << "full-looking party with preview_address\n";
    {
        const u32 kPrev = 0x33F7FA44 + 0x1E4 * 8;   // spare memory after the party for the preview copy
        const std::string pini = ini + "preview_address = 0x" + [&]{ char b[16]; std::snprintf(b, 16, "%08X", kPrev); return std::string(b); }() + "\n";
        Wipe(); WriteIni(pini); FreshParty(5); PutMon(6, 99, false); Boot(); Press(TOGGLE);
        Check(g_state.active && g_state.watchSlot == 6 && Saw("relying on preview_address"), "starts despite leftover data");
        reset = RunUntilReset(3000, [&](u32 f) { if (f == 300) MakeAt(kPrev, 772, false, 0xD0000001); });
        Check(reset && g_state.resets == 1 && Saw("preview)"), "preview copy detected");
        FreshParty(5); PutMon(6, 99, false); std::memset(reinterpret_cast<void *>((uintptr_t)kPrev), 0, kStoredSize); Boot();
        reset = RunUntilReset(3000, [&](u32 f) { if (f == 300) MakeAt(kPrev, 772, true, 0xD0000002); });
        Check(!reset && g_state.found, "shiny in the preview copy locks");
        Press(UNLOCK);
        // preview missed: gift lands in slot 4 (leftover-filled), found by the timeout re-check
        Wipe(); WriteIni(pini); FreshParty(5); PutMon(6, 99, false); std::memset(reinterpret_cast<void *>((uintptr_t)kPrev), 0, kStoredSize); Boot(); Press(TOGGLE);
        reset = RunUntilReset(4000, [](u32 f) { if (f == 300) PutMon(4, 772, true); });
        Check(!reset && g_state.found && Saw("Gift found in party slot 4"), "backup: shiny in another slot still caught");
        Press(UNLOCK);
        Wipe(); WriteIni(ini); FreshParty(5); PutMon(6, 99, false); Boot(); Press(TOGGLE);
        Check(!g_state.active && Saw("Party reads as full"), "without preview_address it still refuses");
    }

    std::cout << "per-game ini beats the global one\n";
    Wipe(); WriteIni("species = 25\n"); WriteIni(ini, "/luma/plugins/00040000001B5000/autoshinyhunter.ini"); FreshParty(5); Boot();
    Check(g_cfg.species == 772, "game folder ini used");

    std::cout << "wrong TSV stops\n";
    Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, false, 1, 2); });
    Check(!reset && !g_state.active && Saw("the gift's TSV is"), "TSV mismatch stops the hunt");

    std::cout << "tsv = none skips the OT check\n";
    Wipe(); WriteIni("species = 25\ntsv = none\n"); FreshParty(5); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 25, true, 1009 << 4, 0); });
    Check(!reset && g_state.found, "fixed-OT shiny caught without tsv");

    std::cout << "gift lands in an unwatched slot\n";
    Wipe(); WriteIni(ini + "slot = 6\n"); FreshParty(5); ClearSlot(4); Boot(); Press(TOGGLE);
    Check(g_state.watchSlot == 6, "watching slot 6 as configured");
    reset = RunUntilReset(4000, [](u32 f) { if (f == 300) PutMon(4, 772, true); });
    Check(!reset && g_state.found && Saw("Gift found in party slot 4"), "timeout re-check finds the shiny in slot 4");

    std::cout << "existing Type: Null in the party is ignored\n";
    Wipe(); WriteIni(ini); FreshParty(4); PutMon(2, 772, true); Boot(); Press(TOGGLE);
    Check(g_state.watchSlot == 5, "auto slot = 5");
    reset = RunUntilReset(4000);
    Check(!g_state.found && Saw("Timed out (1/2)"), "own shiny Type: Null not mistaken for the gift");

    std::cout << "timeouts: retries then stop\n";
    Wipe(); WriteIni(ini + "max_timeout_retries = 1\n"); FreshParty(5); Boot(); Press(TOGGLE);
    Check(RunUntilReset(3000), "timeout 1 resets");
    FreshParty(5); Boot(); RunUntilReset(3000);
    Check(!g_state.active && Saw("Stopped after repeated timeouts"), "second timeout stops");

    std::cout << "changing species resets the count but keeps a lock\n";
    Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, false); });
    WriteIni("species = 25\ntsv = none\n"); FreshParty(5); Boot();
    Check(g_state.resets == 0 && g_state.species == 25 && !g_state.active, "count reset for new species");
    g_state.found = 1; SaveState();
    WriteIni(ini); Boot();
    Check(g_state.found && Saw("SHINY LOCK ON"), "lock kept across a species change");

    std::cout << "kill switch\n";
    Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
    for (int i = 0; i < 100; i++) Frame();
    Press(TOGGLE);
    sim::injectCount = 0;
    for (int i = 0; i < 300; i++) Frame();
    Check(!g_state.active && sim::injectCount == 0 && Saw("Hunt stopped"), "L+Down stops all input");

    std::cout << "combo timing and Rosalina's menu combo\n";
    {
        Wipe(); WriteIni(ini); FreshParty(5); Boot();
        for (u32 i = 1; i < kComboDelayFrames; i++) Frame(TOGGLE);
        Frame();
        Check(!g_state.active, "a combo released before the delay does nothing");
        Press(TOGGLE | Key::Select);
        Check(!g_state.active && !Saw("Hunt started"), "Rosalina's L+Down+Select doesn't start the hunt");
        Frame(TOGGLE); Frame(TOGGLE); Frame(TOGGLE | Key::Select);
        for (u32 i = 0; i < kComboDelayFrames; i++) Frame(TOGGLE | Key::Select);
        Frame(TOGGLE); Frame(TOGGLE); Frame(TOGGLE); Frame(TOGGLE); Frame(TOGGLE); Frame();
        Check(!g_state.active, "L+Down first, then Select: ignored until every key is released");
        Press(Key::L | Key::Select);
        Check(Saw("No resets yet for #772"), "L+Select alone still shows the status");
        auto menuOpens = [&](u32 keys) { sim::keysDown = keys; bool ok = sim::onOpening && sim::onOpening(); sim::keysDown = 0; return ok; };
        Check(menuOpens(Key::Select) && !menuOpens(Key::L | Key::Select) && !menuOpens(TOGGLE | Key::Select),
              "Select opens the CTRPF menu, L+Select doesn't");
        Press(TOGGLE);
        Check(g_state.active && Saw("Hunt started"), "L+Down alone still starts the hunt");
        Press(TOGGLE);
    }

    std::cout << "stop_after\n";
    Wipe(); WriteIni(ini + "stop_after = 2\n"); FreshParty(5); Boot(); Press(TOGGLE);
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, false); });
    FreshParty(5); Boot();
    Check(g_state.active && Saw("Resuming hunt (resets: 1)"), "keeps going before the limit");
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, false); });
    FreshParty(5); Boot();
    Check(!g_state.active && Saw("Stopped after 2 resets (stop_after). Total: 2."), "stops on the boot after the limit");
    sim::injectCount = 0;
    for (int i = 0; i < 300; i++) Frame();
    Check(sim::injectCount == 0, "no input once stopped");
    Press(TOGGLE);
    Check(g_state.active && g_state.sessionStart == 2, "L+Down starts a new session");
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, false); });
    FreshParty(5); Boot();
    Check(g_state.active, "new session counts from its own start");
    FreshParty(5); Boot();
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, true); });
    Check(g_state.found, "a shiny still locks normally with stop_after");
    Press(UNLOCK);

    std::cout << "shiny_reminder = no\n";
    Wipe(); WriteIni(ini + "shiny_reminder = no\n"); FreshParty(5); Boot(); Press(TOGGLE);
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, true); });
    for (int i = 0; i < 4000; i++) Frame();
    Check(g_state.found && Saw("SHINY after") && !Saw("SHINY FOUND after"), "first message only, no 30 s reminder");
    Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, true); });
    for (int i = 0; i < 4000; i++) Frame();
    Check(Saw("SHINY FOUND after 0 resets - save your game!"), "reminder on by default, with the reset count");

    std::cout << "state files from older versions\n";
    Wipe(); WriteIni(ini); FreshParty(5);
    {
        u32 old[16] = {};
        old[0] = kMagic; old[1] = 772; old[3] = 1; old[4] = 1234; old[6] = 0xABCDEF01;   // found, 1234 resets
        FILE *f = std::fopen(sim::Path(g_dir.empty() ? "/luma/plugins/00040000001B5000/autoshinyhunter_state.bin" : g_statePath).c_str(), "wb");
        std::fwrite(old, 4, 16, f); std::fclose(f);
    }
    Boot();
    Check(g_state.found && g_state.resets == 1234 && g_state.sessionStart == 0 && Saw("SHINY LOCK ON"), "64-byte state from 1.2.0 still loads, lock kept");
    Press(UNLOCK);

    std::cout << "completed hunts log\n";
    Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
    Check(ReadFile(kHuntLogPath).empty(), "no log before a shiny");
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, false); });
    Check(ReadFile(kHuntLogPath).empty(), "non-shiny resets write nothing");
    FreshParty(5); Boot();
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, true, TID, SID, 0xC0FFEE01); });
    std::string log = ReadFile(kHuntLogPath);
    std::cout << log;
    Check(Count(log, "completed hunts") == 1 && Count(log, "Date ") == 1, "header written once");
    Check(log.find("2026-12-06 23:30  Ultra Sun    #772     1       ") != std::string::npos && log.find("C0FFEE01") != std::string::npos,
          "line has date, game, species, resets, EC");
    for (int i = 0; i < 600; i++) Frame();
    FreshParty(5); Boot();
    for (int i = 0; i < 600; i++) Frame();
    Check(Count(ReadFile(kHuntLogPath), "\n2026") == 1, "logged once, not on reminders or reboots");
    Press(UNLOCK);
    WriteIni("species = 25\ntsv = none\n"); sim::titleId = 0x0004000000164800ull; Boot();
    Check(g_party == 0x34195E10, "now Sun");
    // Sun's party isn't in the fake memory; use a party_address override that is
    WriteIni("species = 25\ntsv = none\nparty_address = 0x33F7FA44\n"); FreshParty(5); Boot(); Press(TOGGLE);
    ::simTimeMs = 3160814700000ull;   // 2000-02-29 12:05
    RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 25, true); });
    log = ReadFile(kHuntLogPath);
    std::cout << log;
    Check(Count(log, "completed hunts") == 1 && log.find("2000-02-29 12:05  Sun          #25 ") != std::string::npos,
          "second hunt appended (other game, leap day)");
    sim::titleId = 0x00040000001B5000ull;
    ::simTimeMs = 3918240000000ull; Check(NowText() == "2024-03-01 00:00", "date: 2024-03-01");
    ::simTimeMs = 3155673540000ull; Check(NowText() == "1999-12-31 23:59", "date: 1999-12-31");
    ::simTimeMs = 4005588600000ull;

    std::cout << "hunt time, status, session summary\n";
    {
        const u32 STATUS = Key::L | Key::Select;
        auto run = [](bool shiny) { RunUntilReset(3000, [shiny](u32 f) { if (f == 300) PutMon(6, 772, shiny); }); };
        Wipe(); WriteIni(ini); FreshParty(5); Boot();
        Press(STATUS);
        Check(Saw("No resets yet for #772"), "status before any reset");
        Press(TOGGLE);
        ::simTimeMs += 30000; run(false); FreshParty(5); Boot();
        ::simTimeMs += 28000; run(false); FreshParty(5); Boot();
        ::simTimeMs += 20 * 60 * 1000; run(false); FreshParty(5); Boot();   // a 20-minute gap is a pause
        Check(g_state.resets == 3 && g_state.huntSecs == 58 && g_state.timedResets == 2, "reset time from the clock, long gaps skipped");
        Press(STATUS);
        Check(Saw("Resets 3 (this session 3)") && Saw("29.0 s/reset, 0h 00m hunting"), "status: resets, rate, time");
        Check(Saw("0% by now, 50% by 2,842 (1/4096, gift)"), "status: gift odds");
        Press(TOGGLE);
        Check(!g_state.active && Saw("Session: 3 resets, 0h 00m, 29.0 s/reset"), "summary when stopped with L+Down");
        Press(TOGGLE);
        ::simTimeMs += 40000; run(true);
        std::string log = ReadFile(kHuntLogPath);
        Check(g_state.found && Saw("Session: 0 resets, 0h 00m, 40.0 s/reset"), "summary when a shiny is found");
        Check(log.find("Hours  s/reset") != std::string::npos && log.find("    0.0  32.7\n") != std::string::npos,
              "hunt log gets hours and seconds per reset");
        Press(UNLOCK);
        g_state.resets = 9000; g_state.sessionStart = 0; g_state.huntSecs = 255600; g_state.timedResets = 9000;
        Press(STATUS);
        Check(Saw("Resets 9,000 (this session 9,000)") && Saw("28.4 s/reset, 71h 00m hunting") && Saw("88% by now, 50% by 11,839 (1/4096, gift)"), "status with big numbers");

        Wipe(); WriteIni(ini + "shiny_charm = yes\n"); FreshParty(5); Boot(); Press(TOGGLE); Press(STATUS);
        Check(Saw("0% by now, 50% by 2,839 (1/4096, gift)"), "Shiny Charm doesn't change gift odds");
        Press(TOGGLE);
        Check(hunt::HuntRolls(true, true) == 3 && hunt::HuntRolls(true, false) == 1 && hunt::HuntRolls(false, true) == 1,
              "Charm: 3 rolls in battle mode only");
        hunt::Config c;
        auto pr = hunt::ParseConfig("species = 1\nshiny_odds = 4096\n", c);
        Check(pr.Ok() && !pr.warnings.empty() && pr.warnings[0].find("replaced by shiny_charm") != std::string::npos,
              "old shiny_odds line: notice, not an error");
        Wipe(); WriteIni("species = 795\nmode = battle\nshiny_charm = yes\n"); Boot();
        g_state.resets = 1000; g_state.sessionStart = 0; Press(STATUS);
        Check(Saw("51% by now, 50% by 1,947 (1/1366, battle, Charm)"), "battle mode with the Charm: 3 rolls (1/1366)");
    }

    std::cout << "battery guard\n";
    {
        Wipe(); WriteIni(ini); FreshParty(5); Boot();
        simBatteryLevel = 1; simCharging = 1;
        Press(TOGGLE); Frame();
        Check(g_state.active, "low but charging: keeps hunting");
        simCharging = 0; Frame();
        Check(g_state.active, "checked at most once a minute");
        ::simTimeMs += 61000; Frame();
        Check(!g_state.active && Saw("Battery low - hunt stopped") && Saw("Session: 0 resets"), "low and not charging: hunt stops");
        simBatteryLevel = 5;
        Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
        RunUntilReset(3000, [](u32 f) { if (f == 300) PutMon(6, 772, true); });
        simBatteryLevel = 0; ::simTimeMs += 61000;
        for (int i = 0; i < 4000; i++) Frame();
        Check(g_state.found && Saw("SHINY FOUND after 0 resets - battery low, save NOW!"), "shiny waiting and battery low: urgent reminder");
        bool dashes = false;
        for (auto &n : sim::notes) dashes |= n.find("- -") != std::string::npos;
        Check(!dashes, "never splits next to a separator dash");
        Press(UNLOCK);
        simPtmFails = true;
        Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
        ::simTimeMs += 61000; Frame(); ::simTimeMs += 61000; Frame();
        Check(g_state.active && simPtmInits > 0, "power service unavailable: guard stays off");
        Press(TOGGLE);
        simPtmFails = false; simBatteryLevel = 0;
        Wipe(); WriteIni(ini + "battery_guard = no\n"); FreshParty(5); Boot(); Press(TOGGLE);
        ::simTimeMs += 61000; Frame(); ::simTimeMs += 61000; Frame();
        Check(g_state.active && !Saw("Battery low"), "battery_guard = no: no stop");
        Press(TOGGLE);
        simPtmFails = false; simBatteryLevel = 5;
    }

    std::cout << "battle mode\n";
    const std::string bini = "species = 795\nmode = battle\n";
    sim::titleId = 0x00040000001B5100ull;                       // Ultra Moon: battle addresses confirmed
    Wipe(); WriteIni(bini); FreshParty(5); ClearBattle();
    PutBattle(795, true, 0x01DBA771);                           // an old battle's shiny Pheromosa, still in memory
    Boot();
    Check(Saw("Target #795 (battle)") && !Saw("battle addresses are unconfirmed"), "battle launch text, Ultra Moon confirmed");
    Press(TOGGLE);
    Check(g_state.active && g_state.watchSlot == 7 && Saw("battle mode, 5 copies watched"), "battle hunt starts");
    for (int i = 0; i < 200; i++) Frame();
    Check(!g_state.found, "leftover battle data ignored");
    bool aAfter = false;
    reset = RunUntilReset(3000, [&](u32 f) { if (f == 400) PutBattle(795, false, 0xB0000001, 2); if (g_state.resets && (sim::injected & Key::A)) aAfter = true; });
    Check(reset && g_state.resets == 1 && Saw("Reset 1 - not shiny") && Saw("battle)"), "first copy written is enough");
    Check(!aAfter, "no A press once the encounter is seen");
    FreshParty(5); ClearBattle(); Boot();
    Check(Saw("Resuming hunt (resets: 1)"), "battle hunt resumes after reset");
    u32 before = g_state.resets;
    reset = RunUntilReset(3000, [](u32 f) {
        if (f == 300) MakeAt(kB[0], 795, false, 0xB0000003, true);   // half-written: must wait
        if (f == 310) MakeAt(kB[0], 795, false, 0xB0000003);        // now complete
    });
    Check(reset && g_state.resets == before + 1, "half-written data waited for, then read");
    FreshParty(5); ClearBattle(); Boot();
    sim::injectCount = 0;
    u32 lockFrame = 0, f2 = 0;
    reset = RunUntilReset(4000, [&](u32 f) { if (f == 300) PutBattle(795, true, 0xB0000004); if (g_state.found && !lockFrame) { lockFrame = f; sim::injectCount = 0; } f2 = f; });
    for (int i = 0; i < 300; i++) Frame();
    Check(!reset && g_state.found && sim::injectCount == 0, "shiny in battle: locks, no input at all");
    Check(ReadFile(kHuntLogPath).find("Ultra Moon   #795") != std::string::npos, "battle shiny logged");
    Press(UNLOCK);

    std::cout << "battle mode safety\n";
    Wipe(); WriteIni(bini + "tsv = 1\n"); FreshParty(5); ClearBattle(); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000, [](u32 f) { if (f == 300) PutBattle(795, true, 0xB0000005); });
    Check(!reset && !g_state.found && !g_state.active && Saw("encounter's TSV is " + std::to_string(MYTSV)), "wrong tsv stops, never resets");
    Wipe(); WriteIni(bini + "tsv = " + std::to_string(MYTSV) + "\n"); FreshParty(5); ClearBattle(); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000, [](u32 f) { if (f == 300) PutBattle(795, false, 0xB0000006); });
    Check(reset && g_state.resets == 1, "matching tsv works");
    Wipe(); WriteIni(bini + "timeout_seconds = 10\nmax_timeout_retries = 5\n"); FreshParty(5); ClearBattle(); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000);
    Check(!reset && !g_state.active && Saw("Stopped, no reset: no battle started"), "timeout in battle: stop, never a blind reset");
    Wipe(); WriteIni(bini + "timeout_seconds = 10\n"); FreshParty(5); ClearBattle(); Boot(); Press(TOGGLE);
    reset = RunUntilReset(3000, [](u32 f) { if (f == 100) PutBattle(10, false, 0xB0000007); });
    Check(!reset && Saw("a different Pokemon is in battle"), "wrong species in battle explained");
    Wipe(); WriteIni(bini); FreshParty(0); ClearBattle(); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("Load your save first"), "battle mode needs a loaded save");
    sim::titleId = 0x0004000000164800ull;
    Wipe(); WriteIni(bini); FreshParty(5); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("Ultra Beasts (#795) can't be shiny") && Saw("in Sun"), "Sun/Moon Ultra Beasts refused");
    Wipe(); WriteIni("species = 144\nmode = battle\n"); Boot(); Press(TOGGLE);
    Check(!g_state.active && Saw("doesn't know Sun's battle memory"), "Sun battle needs battle_address");
    Wipe(); WriteIni("species = 144\nmode = battle\nbattle_address = 0x3002F9A0\nparty_address = 0x33F7FA44\n"); FreshParty(5); ClearBattle(); Boot(); Press(TOGGLE);
    Check(g_state.active && Saw("1 copies watched"), "battle_address override");
    sim::titleId = 0x00040000001B5000ull;
    Wipe(); WriteIni(bini); FreshParty(5); Boot();
    Check(!Saw("unconfirmed"), "Ultra Sun battle addresses confirmed");
    Press(TOGGLE);
    Check(g_state.active, "Ultra Sun battle hunt running");
    WriteIni("species = 795\nmode = gift\n"); FreshParty(5); Boot();
    Check(!g_state.active && Saw("mode changed"), "mode change mid-hunt stops the hunt");
    ClearBattle();

    std::cout << "scanner covers both ranges\n";
    Wipe(); WriteIni("species = 725\ntsv = none\n"); FreshParty(5); PutMon(1, 725, false); Boot();
    PutAt(0x08100040, 725, 0xAAAA0001);            // heap copy
    PutAt(0x08101000 - 0x40, 725, 0xAAAA0002);     // straddles a page boundary
    PutAt(0x08103000 - kStoredSize, 725, 0xAAAA0003); // ends exactly at the end of mapped memory
    Press(Key::L | Key::DPadLeft);
    u32 frames = 0;
    while (g_scanning && frames < 5000) { Frame(); frames++; }
    bool live = false, h1 = false, h2 = false, h3 = false;
    for (u32 i = 0; i < g_nHits; i++)
    {
        if (g_hit[i] == 0x33F7FA44) live = true;
        if (g_hit[i] == 0x08100040) h1 = true;
        if (g_hit[i] == 0x08101000 - 0x40) h2 = true;
        if (g_hit[i] == 0x08103000 - kStoredSize) h3 = true;
    }
    std::cout << "    (" << frames << " frames, " << g_nHits << " hits)\n";
    Check(!g_scanning && g_nHits == 4, "scan finishes with 4 hits");
    Check(live && Saw("33F7FA44  PID") && Saw("(party slot 1)"), "live party hit labelled");
    Check(Saw("PID 184F7552  TSV " + std::to_string(MYTSV)), "hits show the stored TSV");
    Check(h1 && h2 && h3, "heap hits found, including across a page boundary and at the edge");
    Check(frames < 50, "unmapped memory is skipped quickly");
    Check(Saw("Scan done: 4 hit(s)") && Saw("08102F18  PID"), "result messages");
    Check(g_scanDone == ScanTotal(), "progress reaches exactly 100%");

    std::cout << "egg mode\n";
    {
        const u16 myTsv = (TID ^ SID) >> 4;
        Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
        u32 resetsBefore = g_state.resets; bool wasActive = g_state.active;
        WriteIni("species = none\nmode = egg\nesv_watch = 3077, 512\n"); Boot();
        Check(g_cfgOk && g_cfg.egg && g_cfg.nEsvWatch == 2 && Saw("Egg mode. L+Down lists the eggs"), "egg mode loads without species");
        Check(wasActive && !g_state.active && g_state.resets == resetsBefore && g_state.species == 772 && Saw("the hunt is paused"),
              "egg mode pauses the hunt, keeps its count and species");
        FreshParty(1);
        PutMon(2, 133, false, TID, SID, 0, 1, myTsv);
        PutMon(3, 133, false, TID, SID, 0, 1, 3077);
        PutMon(4, 133, false, TID, SID, 0, 1, 1234);
        Press(TOGGLE);
        Check(Saw(Utils::Format("Eggs (your TSV %04u):", (unsigned)myTsv)), "egg list: your TSV from the eggs");
        Check(Saw(Utils::Format("Slot 2: #133 egg, ESV %04u - SHINY for you", (unsigned)myTsv)), "egg that hatches shiny for you");
        Check(Saw("Slot 3: #133 egg, ESV 3077 - matches 3077"), "egg matching an esv_watch TSV");
        Check(Saw("Slot 4: #133 egg, ESV 1234") && !Saw("Slot 1:") && !g_state.active, "plain egg listed, non-egg skipped, no hunt started");
        std::string eggs = ReadFile(g_dir + "/autoshinyhunter_eggs.txt");
        Check(eggs.find("Slot 3: #133 egg, ESV 3077") != std::string::npos, "egg list saved to autoshinyhunter_eggs.txt");
        for (int i = 0; i < 130; i++) Frame();
        PutMon(5, 25, false, TID, SID, 0, 1, 99);
        for (int i = 0; i < 70; i++) Frame();
        Check(Saw("New egg - Slot 5: #25 egg, ESV 0099"), "egg_auto: a new egg is listed when it arrives");
        Check(!Saw("New egg - Slot 2"), "eggs already there aren't announced again");
        g_state.found = 1; SaveState();
        PutMon(6, 133, false, TID, SID, 0, 1, 77);
        for (int i = 0; i < 70; i++) Frame();
        Check(Saw("New egg - Slot 6: #133 egg, ESV 0077"), "egg_auto still works while a shiny lock is on");
        g_state.found = 0; SaveState();
        FreshParty(1); Boot(); Press(TOGGLE);
        Check(Saw("No eggs in the party."), "no eggs");
        WriteIni("species = none\nmode = gift\n"); Boot();
        Check(!g_cfgOk && Saw("species is missing"), "gift mode still needs species");
        hunt::Config c;
        Check(!hunt::ParseConfig("mode = egg\nesv_watch = 5000\n", c).Ok(), "esv_watch out of range rejected");
        Check(hunt::ParseConfig("mode = egg\negg_auto = no\n", c).Ok() && !c.eggAuto
              && hunt::ParseConfig("mode = egg\negg_auto = true\n", c).Ok() && c.eggAuto, "egg_auto = no / true");
        Wipe(); WriteIni("mode = egg\nshiny_charm = yes\n"); Boot();
        g_state.resets = 1000; g_state.watchSlot = kBattleSlot; Press(Key::L | Key::Select);
        Check(Saw("(1/1366, battle, Charm)"), "egg mode: a paused battle hunt keeps battle odds");
        Check(hunt::ParseConfig("species = 772\nmode = egg\n", c).Ok() && !c.hasSpecies && c.species == 0, "egg mode ignores a set species");
        Check(hunt::ParseConfig("species = banana\nmode = egg\n", c).Ok(), "egg mode ignores even a bad species line");
        Check(!hunt::ParseConfig("species = banana\n", c).Ok(), "gift mode still rejects a bad species");
        Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE); Press(TOGGLE);
        u32 kept = g_state.resets;
        WriteIni("species = 25\nmode = egg\n"); Boot();
        Check(g_cfgOk && g_state.species == 772 && g_state.resets == kept, "egg mode with another species leaves the hunt's count alone");
    }

    std::cout << "chain mode settings\n";
    {
        hunt::Config c;
        Check(hunt::ParseConfig("mode = chain\nchain = fishing\nshiny_charm = yes\n", c).Ok() && c.chain && c.chainType == 1 && c.shinyCharm,
              "chain mode: fishing with the Charm");
        Check(hunt::ParseConfig("mode = chain\n", c).Ok() && c.chainType == 0 && !c.shinyCharm, "chain mode: auto by default, no species needed");
        Check(hunt::ParseConfig("mode = chain\nchain = dexnav\n", c).Ok() && hunt::ParseConfig("mode = chain\nchain = dexnav\nspecies = 41\n", c).Ok(),
              "chain = dexnav: species optional");
        Check(!hunt::ParseConfig("mode = chain\nchain = surfing\n", c).Ok() && !hunt::ParseConfig("mode = chain\nchain_address = 0x123\n", c).Ok(),
              "bad chain type and address rejected");
        Wipe(); WriteIni(ini); FreshParty(5); Boot(); Press(TOGGLE);
        u32 kept = g_state.resets;
        WriteIni("mode = chain\nchain = fishing\n"); Boot();
        Check(g_cfgOk && !g_state.active && g_state.resets == kept && g_state.species == 772 && Saw("Chain mode: the hunt is paused"),
              "chain mode pauses the hunt and keeps it");
        Press(TOGGLE);
        Check(!g_state.active && Saw("No chain counter for this game yet"), "chain mode: L+Down doesn't hunt");
    }

    std::cout << "number search\n";
    {
        u8 *m = sim::Map(0x08400000, 0x1000);
        u8 *lo = sim::Map(0x00500000, 0x1000);
        const u32 A = 0x08400123, B = 0x08400777, C = 0x00500010, W = 0x08400200;
        auto set8 = [&](u32 a, u8 v) { if (a >= 0x08400000) m[a - 0x08400000] = v; else lo[a - 0x00500000] = v; };
        auto has = [&](u32 a) { for (u32 i = 0; i < g_nNum; i++) if (g_numHit[i] == a) return true; return false; };
        auto finish = [&]() { for (int i = 0; i < 4000 && g_numScanning; i++) Frame(); };
        Wipe(); WriteIni("mode = chain\nchain = fishing\n"); Boot();
        set8(A, 37); set8(B, 37); set8(C, 37);      // the real counter is A; B and C are decoys
        sim::kbCancel = false; sim::kbValue = 37; Press(SCAN); finish();
        Check(!g_numScanning && has(A) && has(B) && has(C) && g_numWidth == 1 && Saw("Number search: looking for 37"),
              "first search finds every byte holding the value, game data included");
        set8(A, 38); set8(B, 37); set8(C, 12);
        sim::kbValue = 38; Press(SCAN);
        Check(g_nNum == 1 && has(A) && Saw("Number search: 1 match(es) for 38") && Saw("number 08400123"), "next search narrows to the one that changed");
        std::string t = ReadFile(g_dir + "/autoshinyhunter_numbers.txt");
        Check(t.find("08400123") != std::string::npos && t.find("round 2") != std::string::npos, "matches saved to autoshinyhunter_numbers.txt");
        Check(sim::kbTitle.find("narrows") != std::string::npos, "keyboard says when it's narrowing");
        sim::kbCancel = true; Press(SCAN); sim::kbCancel = false;
        Check(g_nNum == 0 && Saw("Number search reset."), "cancelling the keyboard resets");
        m[W - 0x08400000] = 0x2C; m[W - 0x08400000 + 1] = 0x01;   // 300 as a 2-byte value
        sim::kbValue = 300; Press(SCAN); finish();
        Check(g_numWidth == 2 && has(W), "values over 255 are searched as 2 bytes");
        for (u32 i = 1; i < kComboDelayFrames; i++) Frame(SCAN);
        g_numScanning = true; g_numRange = 0; g_numAt = 0x00100000; Frame(SCAN); Frame();   // a search still running
        Check(!g_numScanning && Saw("Number search cancelled."), "L+Left during a search cancels it");
        WriteIni(ini); Boot(); g_nNum = 0; sim::kbOpened = 0; Press(SCAN); for (int i = 0; i < 20; i++) Frame();
        Check(sim::kbOpened == 0, "gift mode: L+Left is still the species scanner");
        g_scanning = false;
    }

    std::cout << "chain overlay\n";
    {
        CTRPluginFramework::Screen top;
        Check(FishingOdds(0) == 4096 && FishingOdds(20) == 100 && FishingOdds(35) == 100, "fishing odds: 1/4096 at 0, capped at 1/100 from 20");
        u8 *cm = sim::Map(0x08D1B000, 0x1000);
        auto setChain = [&](u8 v) { cm[0x2C4] = v; };
        sim::titleId = 0x0004000000055D00ull;
        setChain(12);
        Wipe(); WriteIni("mode = chain\nchain = fishing\n"); Boot();
        Check(g_chainAddr == 0x08D1B2C4 && Saw("Chain mode. L+Down: overlay"), "Pokemon X: built-in chain fishing counter");
        auto overlayText = [&]() { sim::drawn.clear(); bool d = sim::osds.size() > 1 && sim::osds[1](top); return d ? (sim::drawn.empty() ? std::string("?") : sim::drawn.back()) : std::string(); };
        Frame(); Frame();
        Check(overlayText().empty(), "overlay starts hidden");
        Press(TOGGLE); for (int i = 0; i < 15; i++) Frame();
        Check(Saw("Chain overlay on.") && overlayText() == Utils::Format("Fishing chain 12 - 1/%u", (unsigned)FishingOdds(12)), "L+Down shows the chain and the odds");
        setChain(15); for (int i = 0; i < 15; i++) Frame();
        Check(overlayText() == Utils::Format("Fishing chain 15 - 1/%u", (unsigned)FishingOdds(15)), "overlay follows the counter");
        g_state.found = 1;
        setChain(16); for (int i = 0; i < 15; i++) Frame();
        Check(overlayText() == Utils::Format("Fishing chain 16 - 1/%u", (unsigned)FishingOdds(16)), "overlay still follows the counter while a shiny lock is on");
        SaveState(); Boot();
        auto badge = [&]() { return !sim::osds.empty() && sim::osds[0](top); };
        for (u32 i = 0; i < kNagFrames + 60; i++) Frame();
        Check(g_state.found && !badge() && !Saw("SHINY") && Saw("Chain mode. L+Down: overlay"), "chain mode: no badge, launch message or reminder for a shiny lock");
        g_cfg.chain = false;
        Check(badge(), "the badge is back outside chain mode");
        g_cfg.chain = true;
        g_state.found = 0; SaveState(); Boot(); Press(TOGGLE); for (int i = 0; i < 15; i++) Frame();
        setChain(0); for (int i = 0; i < 15; i++) Frame();
        Check(Saw("Chain broken (was 16)") && overlayText() == "Fishing chain 0 - 1/4096", "break reported, overlay back to 1/4096");
        setChain(7); for (int i = 0; i < 15; i++) Frame();
        Press(Key::L | Key::Select);
        Check(Saw("Fishing chain 7 (best this session 16)") && Saw("Next hook: 1/") && Saw("20+: 1/100"), "L+Select: chain status with the best this session");
        Press(TOGGLE);
        Check(Saw("Chain overlay off.") && overlayText().empty(), "L+Down hides it");
        WriteIni("mode = chain\nchain = fishing\nshiny_charm = yes\n"); Boot();
        Check(FishingOdds(20) == 96 && FishingOdds(0) == 1366, "Shiny Charm adds two attempts");
        WriteIni("mode = chain\nchain_address = 0x08D1B2C0\n"); Boot();
        Check(g_chainAddr == 0x08D1B2C0, "chain_address overrides the built-in counter");
        sim::titleId = 0x000400000011C500ull;
        WriteIni("mode = chain\n"); Boot();
        Check(g_chainAddr == 0x08D3B460 && !Saw("No chain fishing counter"), "Alpha Sapphire: built-in chain fishing counter");
        // DexNav (Alpha Sapphire): chain counter, search levels, species from encounters.
        Check(DexNavOdds(0, 1, false) == 4096 && DexNavOdds(16, 1, false) == 2906 && DexNavOdds(1, 1, true) == 1344
              && DexNavOdds(33, 1, false) == 2252 && DexNavOdds(33, 1, true) == 804 && DexNavOdds(50, 1, false) == 1838,
              "DexNav odds match Serebii's table");
        {
            u8 *dn = sim::Map(0x08D3B000, 0x1000);
            u8 *lv = sim::Map(0x08C82000, 0x1000);
            auto setLevel = [&](u32 dex, u16 v) { std::memcpy(lv + 0x668 + 2 * dex, &v, 2); };
            auto setDex = [&](u8 v) { dn[0x57C] = v; };
            setLevel(261, 145); setLevel(265, 12); setDex(0);
            WriteIni("mode = chain\nspecies = 261\n"); Boot();
            Check(g_chainKind == ChainKind::DexNav && g_levelsOk && g_dexSpecies == 261, "Alpha Sapphire: DexNav found, starts on species from the .ini");
            Press(TOGGLE); for (int i = 0; i < 16; i++) Frame();
            Check(overlayText() == Utils::Format("Fishing chain 0 - 1/4096"), "auto: fishing shown while no DexNav chain runs");
            setDex(23); setLevel(261, 146); for (int i = 0; i < 16; i++) Frame();
            Check(g_dexSpecies == 261 && overlayText() == Utils::Format("DexNav chain 23 - #261 Lv 146 - 1/%u", (unsigned)DexNavOdds(146, 24, false)),
                  "DexNav chain shown with the encountered species' level");
            sim::drawn.clear(); sim::osds[1](top);
            Check(sim::drawn.size() == 2 && sim::drawn[0] == "Poochyena's Odds", "name line above the odds");
            setDex(24); setLevel(265, 13); for (int i = 0; i < 16; i++) Frame();
            Check(g_dexSpecies == 265 && overlayText().find("#265 Lv 13") != std::string::npos, "a different species encountered: switches to it");
            sim::drawn.clear(); sim::osds[1](top);
            Check(sim::drawn[0] == "Wurmple's Odds", "and names it");
            setDex(49); for (int i = 0; i < 16; i++) Frame();
            Check(overlayText().find("(50th next)") != std::string::npos, "50th encounter flagged");
            Press(Key::L | Key::Select);
            Check(Saw("Wurmple: DexNav chain 49 (best 49), search level 13") && Saw("50th: 1/") && Saw("4% boost: 1/"), "DexNav status");
            setDex(0); for (int i = 0; i < 16; i++) Frame();
            Check(Saw("DexNav chain broken (was 49)"), "DexNav break reported");
            for (u32 d = 300; d < 310; d++) setLevel(d, 5);   // many at once (a save loaded): no switch
            for (int i = 0; i < 16; i++) Frame();
            Check(g_dexSpecies == 265, "many level changes at once don't switch species");
            WriteIni("mode = chain\nchain = dexnav\n"); Boot();
            Check(g_chainKind == ChainKind::DexNav && g_dexSpecies == 0, "chain = dexnav without species");
            Press(TOGGLE); for (int i = 0; i < 16; i++) Frame();
            Check(overlayText() == "DexNav chain 0 - no species yet", "no species yet until an encounter");
        }
        sim::titleId = 0x0004000000164800ull;
        WriteIni("mode = chain\nchain = fishing\n"); Boot();
        Check(g_chainAddr == 0 && Saw("Sun has no chain fishing. Use chain = auto."), "chain = fishing in Gen 7 refused");
        WriteIni("mode = chain\nchain = dexnav\n"); Boot();
        Check(g_chainKind == ChainKind::None && Saw("Sun has no DexNav. Use chain = auto."), "chain = dexnav outside ORAS refused");
        Press(TOGGLE);
        Check(Saw("No chain counter for this game yet"), "L+Down without a counter");
        sim::titleId = 0x00040000001B5000ull;
        WriteIni("mode = chain\nshiny_charm = yes\n"); Boot();
        Check(SosOdds(0) == 1366 && SosOdds(11) == 586 && SosOdds(21) == 373 && SosOdds(31) == 274, "SOS odds with the Charm");
        // SOS: USUM's counter stops at 255, Sun/Moon's wraps to 0.
        {
            u8 *sm = sim::Map(0x30039000, 0x1000);
            WriteIni("mode = chain\n"); sm[0x7F9] = sm[0x60D] = 0; Boot();
            Check(g_chainKind == ChainKind::Sos && g_chainAddr == 0x300397F9 && !Saw("known for"), "Ultra Sun: auto means SOS, counter built in");
            Check(SosOdds(0) == 4096 && SosOdds(10) == 4096 && SosOdds(11) == 820 && SosOdds(20) == 820 && SosOdds(21) == 456
                  && SosOdds(30) == 456 && SosOdds(31) == 316 && SosOdds(255) == 316, "SOS odds steps");
            Press(TOGGLE); sm[0x7F9] = 11; for (int i = 0; i < 16; i++) Frame();
            Check(overlayText() == "SOS chain 11 - 1/820", "SOS overlay");
            Press(Key::L | Key::Select);
            Check(Saw("SOS chain 11 (best this session 11)") && Saw("Now: 1/820 - 31+: 1/316"), "L+Select: SOS status");
            sm[0x7F9] = 255; for (int i = 0; i < 16; i++) Frame();
            sm[0x7F9] = 0; for (int i = 0; i < 16; i++) Frame();
            Check(Saw("SOS chain ended (was 255)") && !Saw("passed 255"), "Ultra Sun: 0 always means the chain ended");
            sim::titleId = 0x0004000000164800ull;
            WriteIni("mode = chain\nchain = sos\n"); Boot();
            Check(g_chainAddr == 0x3003960D && g_chainKind == ChainKind::Sos, "Sun: SOS counter built in");
            sm[0x60D] = 255; for (int i = 0; i < 16; i++) Frame();
            sm[0x60D] = 0; for (int i = 0; i < 16; i++) Frame();
            Check(Saw("SOS chain passed 255: back to 0, odds reset."), "Sun: rollover isn't reported as a broken chain");
            WriteIni("mode = chain\nchain_address = 0x30039701\n"); Boot();
            Check(g_cfgOk && g_chainAddr == 0x30039701 && g_chainKind == ChainKind::Sos, "chain_address overrides the SOS counter, odd addresses included");
            sim::titleId = 0x000400000011C500ull;
            WriteIni("mode = chain\nchain = sos\n"); Boot();
            Check(g_chainKind == ChainKind::None && Saw("Alpha Sapphire has no SOS battles"), "chain = sos in Gen 6 refused");
            sim::titleId = 0x00040000001B5000ull;
        }
    }

    std::cout << "ORAS input hook\n";
    {
        const u32 code[10] = { 0xE5940000, 0xE3C00A02, 0xE5840000, 0xE5951008, 0xE0202001,
                               0xE1C21001, 0xE5841004, 0xE5951008, 0xE1C10000, 0xE5840008 };
        u8 *text = sim::Map(0x00202000, 0x1000, 1);
        std::memcpy(text + 0xBEC, code, sizeof code);
        sim::titleId = 0x000400000011C500ull;
        Wipe(); WriteIni("species = 380\nmode = battle\n"); Boot();
        Check(g_inputHook == InputHook::On && sim::hookTarget == 0x00202BEC
              && sim::hookFlags == (USE_LR_TO_RETURN | EXECUTE_OI_AFTER_CB) && !Saw("Input hook"), "Alpha Sapphire: hook placed at 0x202BEC");
        g_padInject = Key::A; u32 held = Key::L; ash_OrPad(&held);
        Check(held == (Key::L | Key::A), "hook adds the plugin's buttons to the game's held buttons");
        g_state.active = 1; g_stage = Stage::Reset; g_frames = 0;
        bool sawReset = false;
        for (int i = 0; i < 400 && !sawReset; i++) { Frame(); sawReset = g_padInject == (Key::L | Key::R | Key::Start); }
        Check(sawReset, "reset combo goes through the hook");
        Frame(TOGGLE); Frame();
        u32 inj = g_padInject;
        g_state.active = 0; Frame();
        Check(g_padInject == 0, "nothing held when the plugin isn't pressing");
        (void)inj;
        text[0xBF0] ^= 1;   // a different game version
        Wipe(); WriteIni("species = 380\nmode = battle\n"); FreshParty(5); Boot();
        Check(g_inputHook == InputHook::Mismatch && Saw("Input hook doesn't match this version of Alpha Sapphire (needs the latest update)"), "other version: no hook, told why");
        Press(TOGGLE);
        Check(!g_state.active && Saw("Hunting is off"), "other version: hunt refused");
        text[0xBF0] ^= 1;
        sim::hookResult = 2;
        Wipe(); WriteIni("species = 380\nmode = battle\n"); Boot();
        Check(g_inputHook == InputHook::Failed && Saw("Input hook failed to start"), "hook that won't enable: reported");
        sim::hookResult = 0;
        sim::titleId = 0x000400000011C400ull;
        Wipe(); WriteIni("species = 380\nmode = battle\n"); Boot();
        Check(g_inputHook == InputHook::On && sim::hookTarget == 0x00202BEC && !Saw("Input hook"), "Omega Ruby: same hook as Alpha Sapphire");
        u8 *xtext = sim::Map(0x001EF000, 0x1000, 1);
        std::memcpy(xtext + 0x54C, code, sizeof code);
        sim::titleId = 0x0004000000055D00ull;
        Wipe(); WriteIni("species = 696\n"); Boot();
        Check(g_inputHook == InputHook::On && sim::hookTarget == 0x001EF54C && Saw("- Pokemon X") && g_party == 0x08CE1CF8
              && g_stride == 0x1E4 && !Saw("unconfirmed"), "Pokemon X: party address and hook at 0x1EF54C");
        sim::titleId = 0x0004000000055E00ull;
        Wipe(); WriteIni("species = 716\n"); Boot(); Press(TOGGLE);
        Check(!g_state.active && Saw("Xerneas (#716) is shiny-locked in Pokemon Y"), "Pokemon Y: X/Y lock list");
        sim::titleId = 0x00040000001B5000ull;
        Wipe(); WriteIni(ini); Boot();
        Check(g_inputHook == InputHook::NotNeeded && !Saw("Input hook") && !Saw("press buttons"), "Gen 7: no hook needed");
    }

    std::cout << (g_fail ? "FAILED: " : "ALL PASSED") << (g_fail ? std::to_string(g_fail) : "") << "\n";
    return g_fail ? 1 : 0;
}
