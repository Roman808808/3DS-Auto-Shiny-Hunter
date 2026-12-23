# Changelog

## 3.0.0 (2026-12-23)

### Added (plugin)
- Egg mode (`mode = egg`): lists the eggs in your party with their ESV (the egg's PSV), and marks the ones that hatch shiny for you. Your TSV is read from the eggs, or from `tsv`. L+Down lists them; with `egg_auto` (on by default) a new egg is listed as soon as it joins the party. The list is saved to `autoshinyhunter_eggs.txt`. Works in all eight games (X/Y, Omega Ruby/Alpha Sapphire, Sun/Moon, Ultra Sun/Ultra Moon).
- `esv_watch`: up to 8 other TSVs; eggs that hatch shiny for them are flagged (for trading).
- Egg and chain modes pause a running hunt without touching its reset count, time or shiny lock, and keep working while that lock is on. Chain mode doesn't show the lock's SHINY! badge, launch message or save reminder.
- Chain mode (`mode = chain`, settings `chain = auto/fishing/dexnav/sos` and `chain_address`):
  - Number search (L+Left): type the chain value on CTRPF's keyboard; each later search narrows the matches; results in `autoshinyhunter_numbers.txt`.
  - Chain fishing overlay (X/Y, Omega Ruby/Alpha Sapphire): L+Down shows `Fishing chain N - 1/odds`, L+Select shows the chain, the best this session and the odds, and a broken chain is reported. Odds follow Bulbapedia (1 + 2 attempts per hook up to 20). Counters found with the number search: X 0x08D1B2C4 (Y assumed the same), Alpha Sapphire 0x08D3B460 (Omega Ruby assumed the same).
  - DexNav overlay (Omega Ruby/Alpha Sapphire): shows the species just encountered (whichever species' search level went up), its search level and the odds for its next encounter, e.g. `Wurmple's Odds` / `DexNav chain 23 - #265 Lv 145 - 1/1059`; flags the 50th and 100th encounters and reports a broken chain; L+Select adds the 4% boost, 50th and 100th odds. Odds reproduce Serebii's DexNav table. `chain = auto` shows DexNav while a DexNav chain runs, fishing otherwise. Counters: DexNav chain 0x08D3B57C, search levels from 0x08C82668 (2 bytes per species).
  - SOS overlay (Sun/Moon, Ultra Sun/Ultra Moon): `SOS chain N - 1/odds`, with odds stepping up at 11, 21 and 31 (1/316, or 1/274 with the Charm). In Sun/Moon the counter's rollover after 255 is reported as such, not as an ended chain. Counters from PokeReader's source: Sun/Moon 0x3003960D, USUM 0x300397F9.
  - A `chain` type the game doesn't have (SOS in Gen 6, chain fishing in Gen 7, DexNav outside ORAS) is refused with a message.
- X and Y (v1.5): gift mode, tested on hardware in X with the Route 12 Lapras. Party address 0x08CE1CF8 (slots 0x1E4 apart), found by scanning in X; the input hook at 0x1EF54C (the same routine as ORAS, found by searching X's code for its bytes); a shiny-lock list (every X/Y legendary: Xerneas, Yveltal, Zygarde, Mewtwo and the three birds; plus Korrina's Lucario). No battle addresses: use gift mode. Y is assumed to match X; the hook's byte check confirms it at launch.
- `battery_guard` setting (default `yes`): `no` turns off the battery guard.

### Changed (plugin)
- L+Select no longer opens the CTRPF menu along with the status message. Select on its own still opens it.
- Combos act after being held 5 frames (about a tenth of a second), and nothing fires while D-Pad Down and Select are both held. Opening the Rosalina menu (L + D-Pad Down + Select) used to also start or stop the hunt, toggle the chain overlay or list eggs.
- `shiny_charm` applies to every mode's odds: L+Select shows 1/1366 in battle mode with the Charm (three rolls), 1/4096 for gifts (the Charm doesn't apply to them), and the chain overlay adds its extra attempts.
- `species = none` is accepted. Egg mode ignores `species` entirely, whatever it's set to; chain mode only uses it as DexNav's starting species; gift and battle modes still require it.

### Removed (plugin)
- `shiny_odds` (added in 2.0.0): replaced by `shiny_charm`. An old `shiny_odds` line is ignored with a notice at launch, not an error.

### Changed
- The default `autoshinyhunter.ini` is down to the main settings (species, mode, slot, tsv, shiny_badge, shiny_reminder, battery_guard, stop_after, shiny_charm, preview_address) and the egg and chain mode ones (chain, egg_auto, esv_watch); the examples only list what their hunt needs. Every other setting still works and is listed in the README, now grouped into Main, Egg and chain mode, and Advanced.
- Troubleshooting moved out of the README into `docs/troubleshooting.md`.
- README: the Recommended hunts section is removed (the examples folder and the Status table cover it).

### Added
- `examples/eggs.ini`, `examples/chain-fishing.ini`, `examples/dexnav.ini` and `examples/sos.ini`.
- `Includes/species_names.hpp`: National Dex names 1-721, for the DexNav overlay.
- `docs/chain-mode.md`: chain mode in detail (settings, controls, number search, odds).

## 2.0.0 (2026-12-19)

### Added (plugin)
- Omega Ruby and Alpha Sapphire: built-in party address (0x08CFB26C, slots 0x1E4 apart) and four battle copies (0x081FEEC8, 0x081FFA6C, 0x08803F50, 0x08805698), found by scanning in Alpha Sapphire. ORAS gifts appear to be shiny-locked, so battle mode is the one to use there.
- Shiny-lock list for Omega Ruby and Alpha Sapphire: the Hoenn starters, Castform, Kyogre, Groudon, Rayquaza and Deoxys. The refusal names the game ("... is shiny-locked in Alpha Sapphire").
- Input hook for Omega Ruby and Alpha Sapphire v1.4 (same code in both). ORAS ignores CTRPF's injected presses, so the plugin hooks the game's button routine (0x202BEC) and adds its presses to the game's own held buttons; the game then sees them as real presses. The hook is only placed if the code there matches byte for byte; other versions refuse to hunt and say why.
- Status combo, L+Select: total and session resets, seconds per reset, time spent hunting, the chance you'd have found it by now, and the reset count by which the odds pass 50%.
- `shiny_odds` setting (`4096` or `1/4096`) for the status. Blank uses the default for the mode, 1/4096 in every supported game.
- Hunt time: the plugin times each reset with the 3DS clock and keeps the totals in the state file. Gaps over 10 minutes count as pauses. Older state files load with the time at zero.
- Session summary when a hunt ends (L+Down, `stop_after`, battery guard or a shiny): `Session: N resets, Xh YYm, Z s/reset`.
- Battery guard: about once a minute during a hunt, the battery is checked. Low and not charging stops the hunt; with a shiny waiting, the reminder says to save now.
- `completed_hunts_log.txt` lines get two more columns, `Hours` and `s/reset`. An existing log keeps its old header.

### Changed (plugin)
- The 30-second "save your game" reminder now includes the reset count: `SHINY FOUND after N resets - save your game!` (the PID is no longer shown)
- On-screen messages longer than 50 characters are split at a space into two stacked lines so they fit the 3DS screen. The first line ends with ` -` and the second starts with `- `. A split never lands next to a ` - ` separator.

### Changed
- `examples/type-null.ini` sets `preview_address = 0x329B1164`, found and tested at Aether Paradise in Ultra Moon. It replaces the untested Poipole address the file suggested before.

### Added
- `examples/wormhole-legendary.ini` for Ultra Wormhole legendaries, with every version exclusive's dex number.
- README: how to hunt wormhole legendaries (Circle Pad held with a rubber band), a Troubleshooting row for it, and how to confirm a preview address.
- README: Omega Ruby and Alpha Sapphire in the intro, Status table and install paths (X/Y listed as not supported yet); L+Select and `shiny_odds`; the battery guard; Troubleshooting rows for the input-hook version message and the battery stop.
- Every example .ini has a commented `shiny_odds` line.
- README: a note on hunting in Omega Ruby and Alpha Sapphire (battle mode on static legendaries), and Luma3DS in Credits.

## 1.2.2 (2026-12-09)

### Added
- `examples/poipole.ini` sets `preview_address = 0x32991F5C`, so Poipole is checked while it's on screen and resets are faster. Tested on hardware.
- `examples/type-null.ini` includes the same address, commented out and untested for Type: Null.

### Changed
- With `preview_address` set, a party that reads as full (leftover data in an empty slot) no longer stops the hunt from starting. The preview copy is checked first, and the party slots stay a backup.

## 1.2.1 (2026-12-07)

### Added
- `stop_after = N`: stops the hunt after N resets in one session, at the title screen after the last reset.
- `shiny_reminder = yes/no`: turns the 30-second "save your game" reminder off.
- Porygon and Aerodactyl in Recommended hunts, with example files, plus Sun/Moon locations for Type: Null.

### Changed
- State files from older versions load correctly after the update, shiny lock included.

## 1.2.0 (2026-12-07)

### Added
- Battle mode (`mode = battle`) for static encounters in Ultra Sun and Ultra Moon, such as the Ultra Space Ultra Beasts. The plugin watches the opponent's battle data, stops pressing buttons as soon as it sees it, and resets or stops on a shiny so you can catch it.
- In battle mode the shiny check uses the TSV stored in the encounter itself, so a wrong `tsv` setting can never cause a missed shiny; if `tsv` is set and disagrees, the hunt stops.
- Battle mode never resets without having seen the encounter: a timeout stops the hunt instead.
- `battle_address` option for game versions without built-in battle addresses.
- Ultra Beasts are refused in battle mode in Sun and Moon, where they're shiny-locked.
- Scan results show each hit's TSV.
- Example file `examples/ultra-beast.ini`.

### Changed
- Lighter per-frame check in both modes: two small memory reads per watched address, with the full Pokémon only read when a new target appears.

## 1.1.2 (2026-12-06)

### Added
- Completed hunts log: every shiny found adds a line to `/luma/plugins/completed_hunts_log.txt` with the date and time (from the 3DS clock), game, species, number of resets, PID and EC. All games share the same file, and it's only written when a shiny is found.

## 1.1.1 (2026-12-01)

### Added
- `shiny_badge = yes/no` option. With `no`, the SHINY! badge starts hidden when a shiny is found; L + D-Pad Right still shows it.

## 1.1.0 (2026-12-01)

### Added
- Sun and Moon support, with their party address built in.
- The scanner also covers the game's main heap (`0x08000000`–`0x10000000`), and keeps up to 32 hits.

### Fixed
- The game could crash (data abort) during a scan if it had freed memory the scanner was about to read. Memory is now checked right before it's read.
- The scanner missed a Pokémon sitting at the very end of a block of memory.

### Changed
- Scans skip unmapped memory in one step, so they finish faster.
- Ultra Moon's party address is confirmed on hardware.

## 1.0.0 (2026-11-30)

First release.

- Soft-resets gift Pokémon in Ultra Sun and Ultra Moon and stops on a shiny, checking the gift straight from memory.
- Settings in `autoshinyhunter.ini`: species, TSV check, party slot, timing and more.
- Picks the empty party slot automatically, or uses `slot`; handles leftover data in empty party slots.
- Shiny lock saved to the SD card, kill switch, and safety checks before starting (unloaded save, full party, shiny-locked species).
- Built-in memory scanner for finding addresses on other game versions.
