// hunt_config.hpp — config file parser, game table and shiny-lock list.
// Pure C++ (no CTRPluginFramework), so it is unit-tested on PC.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace hunt {

// ---------------------------------------------------------------- config
struct Config
{
    bool     hasSpecies = false;
    uint16_t species = 0;
    bool     hasTsv = false;          // optional: verify the gift's OT before trusting it
    uint16_t tsv = 0;
    uint8_t  slot = 0;                // 0 = auto (first empty party slot when the hunt starts)
    uint32_t partyAddress = 0;        // 0 = use the built-in table for this game
    uint32_t partyStride = 0;         // 0 = use the built-in table for this game
    uint32_t previewAddress = 0;      // optional earlier copy (e.g. shown on screen); 0 = off
    uint32_t mashInterval = 12;       // frames between A presses (12 = 5 per second)
    uint32_t pressFrames = 4;         // frames each press is held
    uint32_t timeoutSeconds = 45;     // longest a run may take before it counts as stuck
    uint32_t maxTimeoutRetries = 2;   // timeout resets allowed in a row before stopping
    bool     ignoreShinyLock = false;
    bool     shinyBadge = true;       // show the SHINY! badge when a shiny is found
    bool     battle = false;          // mode = battle: static encounters, read from battle memory
    bool     egg = false;             // mode = egg: L+Down lists the party eggs' ESVs; no hunting
    uint16_t esvWatch[8] = {};        // esv_watch: other TSVs to flag eggs for (friends, trades)
    uint8_t  nEsvWatch = 0;
    bool     eggAuto = true;          // egg_auto: list a new egg as soon as it joins the party
    // mode = chain (3.0.0, in progress): overlay for chain fishing (Gen 6), DexNav (ORAS), SOS (Gen 7)
    bool     chain = false;
    uint8_t  chainType = 0;           // chain: 0 auto, 1 fishing, 2 dexnav, 3 sos
    bool     shinyCharm = false;      // shiny_charm: you have the Shiny Charm (battle and chain odds; gifts unaffected)
    uint32_t chainAddress = 0;        // chain_address: the game's chain counter, for versions without one built in
    uint32_t stopAfter = 0;           // stop the hunt after this many resets in one session; 0 = never
    bool     shinyReminder = true;    // repeat the "save your game" reminder every 30 s
    bool     batteryGuard = true;     // battery_guard: stop the hunt on a low battery that isn't charging
    uint32_t battleAddress = 0;       // optional: one battle copy to watch instead of the built-in list
};

struct ParseResult
{
    std::vector<std::string> errors;    // any error: the hunt refuses to start
    std::vector<std::string> warnings;  // shown, but the hunt can run
    bool Ok() const { return errors.empty(); }
};

namespace detail {

inline std::string Trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) b--;
    return s.substr(a, b - a);
}
inline std::string Lower(std::string s)
{
    for (char &c : s) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}
// Decimal, or hex with 0x. The whole string must be a number.
inline bool ToU32(const std::string &s, uint32_t &out)
{
    if (s.empty()) return false;
    bool hex = s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
    const char *p = s.c_str() + (hex ? 2 : 0);
    if (!*p || *p == '-' || *p == '+') return false;
    char *end = nullptr;
    unsigned long v = std::strtoul(p, &end, hex ? 16 : 10);
    if (*end != '\0' || v > 0xFFFFFFFFul) return false;
    out = (uint32_t)v;
    return true;
}
inline std::string Line(int n) { return "line " + std::to_string(n) + ": "; }
// yes/no, true/false or 1/0. Returns false if the value is none of these.
inline bool ToBool(const std::string &lval, bool &out)
{
    if (lval == "1" || lval == "yes" || lval == "true")  { out = true;  return true; }
    if (lval == "0" || lval == "no"  || lval == "false") { out = false; return true; }
    return false;
}

} // namespace detail

// key = value lines; ';' or '#' starts a comment. Keys are case-insensitive.
inline ParseResult ParseConfig(const std::string &text, Config &cfg)
{
    using namespace detail;
    ParseResult r;
    cfg = Config();
    bool seenPress = false;
    std::string speciesError;
    int n = 0;
    size_t pos = 0;
    while (pos <= text.size())
    {
        size_t nl = text.find('\n', pos);
        std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        pos = (nl == std::string::npos) ? text.size() + 1 : nl + 1;
        n++;

        size_t c = line.find_first_of(";#");
        if (c != std::string::npos) line.erase(c);
        line = Trim(line);
        if (line.empty()) continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) { r.errors.push_back(Line(n) + "expected key = value"); continue; }
        std::string key = Lower(Trim(line.substr(0, eq)));
        std::string val = Trim(line.substr(eq + 1));
        std::string lval = Lower(val);
        uint32_t v = 0;
        bool num = ToU32(val, v);
        auto bad = [&](const char *what) { r.errors.push_back(Line(n) + key + " must be " + what); };

        if (key == "species")
        {
            // Checked after the loop: egg mode ignores species, whatever it says.
            if (lval == "none") { cfg.species = 0; cfg.hasSpecies = false; speciesError.clear(); }
            else if (!num || v < 1 || v > 807) speciesError = Line(n) + key + " must be a species number from 1 to 807";
            else { cfg.species = (uint16_t)v; cfg.hasSpecies = true; speciesError.clear(); }
        }
        else if (key == "tsv")
        {
            if (lval == "none" || val.empty()) cfg.hasTsv = false;
            else if (!num || v > 4095) bad("0-4095, or none");
            else { cfg.tsv = (uint16_t)v; cfg.hasTsv = true; }
        }
        else if (key == "mode")
        {
            cfg.battle = cfg.egg = cfg.chain = false;
            if (lval == "battle") cfg.battle = true;
            else if (lval == "gift") {}
            else if (lval == "egg") cfg.egg = true;
            else if (lval == "chain") cfg.chain = true;
            else bad("gift, battle, egg or chain");
        }
        else if (key == "battle_address")
        {
            if (!num || (v != 0 && (v < 0x08000000 || (v & 3)))) bad("0 or a 4-byte-aligned hex address");
            else cfg.battleAddress = v;
        }
        else if (key == "slot")
        {
            if (lval == "auto") cfg.slot = 0;
            else if (!num || v < 1 || v > 6) bad("auto or 1-6");
            else cfg.slot = (uint8_t)v;
        }
        else if (key == "party_address")
        {
            if (!num || (v != 0 && (v < 0x08000000 || (v & 3)))) bad("0 or a 4-byte-aligned hex address like 0x33F7FA44");
            else cfg.partyAddress = v;
        }
        else if (key == "party_stride")
        {
            if (!num || (v != 0 && (v < 0xE8 || v > 0x400 || (v & 3)))) bad("0 or a hex size like 0x1E4");
            else cfg.partyStride = v;
        }
        else if (key == "preview_address")
        {
            if (!num || (v != 0 && (v < 0x08000000 || (v & 3)))) bad("0 or a 4-byte-aligned hex address");
            else cfg.previewAddress = v;
        }
        else if (key == "mash_interval")
        {
            if (!num || v < 2 || v > 120) bad("2-120 (frames)");
            else cfg.mashInterval = v;
        }
        else if (key == "press_frames")
        {
            if (!num || v < 1 || v > 60) bad("1-60 (frames)");
            else { cfg.pressFrames = v; seenPress = true; }
        }
        else if (key == "timeout_seconds")
        {
            if (!num || v < 10 || v > 300) bad("10-300");
            else cfg.timeoutSeconds = v;
        }
        else if (key == "max_timeout_retries")
        {
            if (!num || v > 10) bad("0-10");
            else cfg.maxTimeoutRetries = v;
        }
        else if (key == "ignore_shiny_lock")
        {
            if (!ToBool(lval, cfg.ignoreShinyLock)) bad("yes or no");
        }
        else if (key == "shiny_badge")
        {
            if (!ToBool(lval, cfg.shinyBadge)) bad("yes or no");
        }
        else if (key == "shiny_reminder")
        {
            if (!ToBool(lval, cfg.shinyReminder)) bad("yes or no");
        }
        else if (key == "battery_guard")
        {
            if (!ToBool(lval, cfg.batteryGuard)) bad("yes or no");
        }
        else if (key == "shiny_odds")   // replaced by shiny_charm in 3.0.0
            r.warnings.push_back(Line(n) + "shiny_odds was replaced by shiny_charm; ignored");
        else if (key == "esv_watch")
        {
            cfg.nEsvWatch = 0;
            std::string list = lval, tok;
            for (char &c : list) if (c == ',') c = ' ';
            size_t i = 0;
            bool ok = true;
            while (ok && i < list.size())
            {
                while (i < list.size() && list[i] == ' ') i++;
                size_t j = i;
                while (j < list.size() && list[j] != ' ') j++;
                if (j > i)
                {
                    uint32_t e = 0;
                    if (!ToU32(list.substr(i, j - i), e) || e > 4095 || cfg.nEsvWatch >= 8) ok = false;
                    else cfg.esvWatch[cfg.nEsvWatch++] = (uint16_t)e;
                }
                i = j;
            }
            if (!ok) { cfg.nEsvWatch = 0; bad("up to 8 TSVs (0-4095), separated by commas"); }
        }
        else if (key == "chain")
        {
            if (lval == "auto") cfg.chainType = 0;
            else if (lval == "fishing") cfg.chainType = 1;
            else if (lval == "dexnav") cfg.chainType = 2;
            else if (lval == "sos") cfg.chainType = 3;
            else bad("auto, fishing, dexnav or sos");
        }
        else if (key == "shiny_charm")
        {
            if (!ToBool(lval, cfg.shinyCharm)) bad("yes or no");
        }
        else if (key == "chain_address")
        {
            if (!num || (v != 0 && (v < 0x00100000 || (v & 1)))) bad("0 or a 2-byte-aligned hex address");
            else cfg.chainAddress = v;
        }
        else if (key == "egg_auto")
        {
            if (lval == "yes" || lval == "on" || lval == "1") cfg.eggAuto = true;
            else if (lval == "no" || lval == "off" || lval == "0") cfg.eggAuto = false;
            else bad("yes or no");
        }
        else if (key == "stop_after")
        {
            if (!num || v > 100000) bad("0 (off) or a number of resets up to 100000");
            else cfg.stopAfter = v;
        }
        else r.warnings.push_back(Line(n) + "unknown key '" + key + "' ignored");
    }

    if (cfg.egg) { cfg.species = 0; cfg.hasSpecies = false; }   // egg mode never uses species
    else if (!speciesError.empty()) r.errors.push_back(speciesError);
    else if (cfg.chain) {}   // species is optional: DexNav uses it only until it sees an encounter
    else if (!cfg.hasSpecies) r.errors.push_back("species is missing");
    if (cfg.pressFrames >= cfg.mashInterval)
    {
        if (seenPress) r.errors.push_back("press_frames must be smaller than mash_interval");
        else cfg.pressFrames = cfg.mashInterval / 2;   // only mash_interval was changed
    }
    if (cfg.partyStride != 0 && cfg.partyAddress == 0)
        r.warnings.push_back("party_stride is set without party_address; the built-in address is used");
    return r;
}

// ---------------------------------------------------------------- games
// The opponent in a static encounter is copied to several places in battle memory. The
// plugin watches all of them and reacts to whichever the game writes first.
static const uint32_t kUsumBattle[] = { 0x3002F9A0, 0x30030544, 0x3254F4AC, 0x32991CBC, 0x32993404 };
// Omega Ruby / Alpha Sapphire: found by scanning a static battle in Alpha Sapphire, stable across resets.
static const uint32_t kOrasBattle[] = { 0x081FEEC8, 0x081FFA6C, 0x08803F50, 0x08805698 };
static const uint32_t kMaxBattleCopies = 5;

struct Game
{
    uint64_t        titleId;
    const char     *name;
    uint32_t        party;           // live party slot 1; 0 = not known yet
    uint32_t        stride;
    bool            verified;        // party address confirmed on hardware
    const uint32_t *battle;          // battle copies of the opponent; nullptr = not known
    uint32_t        nBattle;
    bool            battleVerified;  // battle addresses confirmed on hardware
    bool            ubLocked;        // Ultra Beast static encounters can't be shiny
    uint8_t         gen;             // 6 or 7 (Gen 6 needs the input hook)
    uint8_t         locks;           // shiny-lock list: 0 = Gen 7, 1 = ORAS, 2 = X/Y
    uint32_t        fishChain;       // chain fishing counter (1 byte); 0 = not known
    uint32_t        dexnavChain;     // DexNav chain counter (1 byte); 0 = not known
    uint32_t        searchLevels;    // DexNav search levels: u16 per species at searchLevels + 2 * dex; 0 = none
    uint32_t        sosChain;        // SOS chain counter (1 byte); 0 = not known
    bool            sosWraps;        // the SOS counter goes from 255 back to 0 (Sun / Moon); USUM stops at 255
};

// SOS counters: Sun/Moon's was posted on GBAtemp in 2017 and is in PokeReader's source, which also
// has USUM's. Both sit right after the SOS random number state.
static const Game kGames[] = {
    { 0x00040000001B5000ull, "Ultra Sun",  0x33F7FA44, 0x1E4, true, kUsumBattle, 5, true,  false, 7, 0, 0, 0, 0, 0x300397F9, false },
    { 0x00040000001B5100ull, "Ultra Moon", 0x33F7FA44, 0x1E4, true, kUsumBattle, 5, true,  false, 7, 0, 0, 0, 0, 0x300397F9, false },
    { 0x0004000000164800ull, "Sun",        0x34195E10, 0x1E4, true, nullptr,     0, false, true,  7, 0, 0, 0, 0, 0x3003960D, true },
    { 0x0004000000175E00ull, "Moon",       0x34195E10, 0x1E4, true, nullptr,     0, false, true,  7, 0, 0, 0, 0, 0x3003960D, true },
    // Gen 6. Party, battle copies, chain fishing and DexNav counters and search levels found in Alpha Sapphire;
    // Omega Ruby shares the layout.
    { 0x000400000011C500ull, "Alpha Sapphire", 0x08CFB26C, 0x1E4, true, kOrasBattle, 4, true, false, 6, 1, 0x08D3B460, 0x08D3B57C, 0x08C82668, 0, false },
    { 0x000400000011C400ull, "Omega Ruby",     0x08CFB26C, 0x1E4, true, kOrasBattle, 4, true, false, 6, 1, 0x08D3B460, 0x08D3B57C, 0x08C82668, 0, false },
    // X / Y: party and chain fishing counter found in X v1.5; Y assumed to share them. No battle copies:
    // X/Y's static legendaries are all shiny-locked, so gift mode is the one to use.
    { 0x0004000000055D00ull, "Pokemon X",      0x08CE1CF8, 0x1E4, true, nullptr,     0, false, false, 6, 2, 0x08D1B2C4, 0, 0, 0, false },
    { 0x0004000000055E00ull, "Pokemon Y",      0x08CE1CF8, 0x1E4, true, nullptr,     0, false, false, 6, 2, 0x08D1B2C4, 0, 0, 0, false },
};

inline const Game *FindGame(uint64_t tid)
{
    for (const Game &g : kGames) if (g.titleId == tid) return &g;
    return nullptr;
}

// ---------------------------------------------------------------- shiny locks
// Species whose gift or static encounters can never be shiny. The game locks encounters, not
// species: a species is listed only if every encounter the plugin could hunt is locked.
struct Locked { uint16_t species; const char *name; };

// Gen 7 (Sun, Moon, Ultra Sun, Ultra Moon).
static const Locked kShinyLocked7[] = {
    { 718, "Zygarde" },
    { 785, "Tapu Koko" },  { 786, "Tapu Lele" },  { 787, "Tapu Bulu" },  { 788, "Tapu Fini" },
    { 789, "Cosmog" },     { 790, "Cosmoem" },    { 791, "Solgaleo" },   { 792, "Lunala" },
    { 800, "Necrozma" },   { 801, "Magearna" },   { 802, "Marshadow" },  { 807, "Zeraora" },
};

// Omega Ruby / Alpha Sapphire. Sources: Bulbapedia's in-game event list (Hoenn starters),
// Project Pokemon's Castform entry, and Bulbapedia's unobtainable-Shiny list (Gen VI only via
// events: Kyogre, Groudon, Rayquaza, Deoxys).
// Left off on purpose: Latios/Latias (the gift is locked, but the Eon Ticket one can be shiny).
// Left off until verified: Pikachu (cosplay gift), Wynaut and Togepi eggs, the other regions'
// starters from Birch, Beldum, the fossils.
static const Locked kShinyLocked6[] = {
    { 252, "Treecko" },  { 255, "Torchic" },  { 258, "Mudkip" },
    { 351, "Castform" },
    { 382, "Kyogre" },   { 383, "Groudon" },  { 384, "Rayquaza" }, { 386, "Deoxys" },
};

// Shiny rolls per reset for the hunter's odds. The Shiny Charm adds two rolls to static
// encounters (battle mode) but has no effect on gifts (Bulbapedia, "Shiny Charm").
inline uint32_t HuntRolls(bool battle, bool charm) { return battle && charm ? 3 : 1; }

// X / Y. Smogon's X/Y legendary guide: every legendary in X and Y is shiny-locked
// (Xerneas, Yveltal, Zygarde, Mewtwo, Articuno, Zapdos, Moltres); Bulbapedia and TCRF agree for
// Mewtwo and Zygarde.
// Left off until verified: the Kalos and Kanto starter gifts, Lucario, Lapras, the fossils,
// Snorlax.
static const Locked kShinyLockedXY[] = {
    { 144, "Articuno" }, { 145, "Zapdos" },  { 146, "Moltres" }, { 150, "Mewtwo" },
    { 716, "Xerneas" },  { 717, "Yveltal" }, { 718, "Zygarde" },
    { 448, "Lucario" },   // Korrina's gift at the Tower of Mastery
};

// list: 0 = Gen 7, 1 = ORAS, 2 = X/Y (Game::locks).
inline const char *ShinyLockedName(uint16_t species, uint8_t list = 0)
{
    if (list == 1) { for (const Locked &l : kShinyLocked6) if (l.species == species) return l.name; return nullptr; }
    if (list == 2) { for (const Locked &l : kShinyLockedXY) if (l.species == species) return l.name; return nullptr; }
    for (const Locked &l : kShinyLocked7) if (l.species == species) return l.name;
    return nullptr;
}

// Nihilego to Guzzlord: shiny-locked as static encounters in Sun and Moon only.
inline bool IsSunMoonUltraBeast(uint16_t species) { return species >= 793 && species <= 799; }

} // namespace hunt
