# Auto Shiny Hunter

A Luma3DS plugin that soft-resets gift Pokémon and static encounters in **Pokémon X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun and Ultra Moon** until one is shiny (static encounters aren't built in for every game; see [Status](#status)). It reads the Pokémon straight from memory, so it never resets past a shiny it can see, and settings live in a text file on the SD card, so nothing needs compiling.

It also has two modes that don't hunt: egg mode lists your eggs' ESVs, and chain mode shows your chain fishing, DexNav or SOS odds on screen.

> **Pokémon Bank closes on February 26, 2027** (03:00 UTC, so the evening of February 25 in the Americas), and transfers to Pokémon HOME end with it. If you want a shiny from these games in HOME, move it before then.
>
> Hunting in Crystal on the Virtual Console? This plugin doesn't support it, but [CelebiHunter](https://github.com/Kou1236/CelebiHunter) and [crystal-auto-reset](https://github.com/ilex-labs/crystal-auto-reset) do (English version only).

- Mashes A through the dialogue, checks the Pokémon before every button press, and soft-resets if it isn't shiny.
- Picks up again by itself after every reset, and retries a reset until it takes.
- On a shiny, stops all input and keeps that lock even if the game restarts.
- Won't start on an unloaded save, a wrong address or a shiny-locked species.

## Status

| | |
|---|---|
| Ultra Sun and Ultra Moon | Tested on hardware (3,590-reset Partner Cap Pikachu shiny hunt) |
| Sun / Moon | Supported. Party address confirmed on hardware (same for both) |
| Omega Ruby / Alpha Sapphire | v1.4 only. Battle mode tested on hardware in Alpha Sapphire; Omega Ruby's button presses and resets tested. In-game gifts appear to be shiny-locked, so use battle mode |
| X / Y | v1.5 only. Gift mode tested on hardware in X (the Route 12 Lapras); Y is assumed to match and not tested yet. Every legendary is shiny-locked there, so gift mode only |
| Static encounters (battle mode) | Ultra Sun / Ultra Moon and Omega Ruby / Alpha Sapphire. Tested on hardware (Pheromosa, and Zekrom from an Ultra Wormhole; ORAS above). Sun / Moon need `battle_address` |
| Egg mode (ESVs) | All eight games. Tested on hardware in Alpha Sapphire |
| Chain mode: chain fishing | X / Y, Omega Ruby / Alpha Sapphire. Tested on hardware in X and Alpha Sapphire |
| Chain mode: DexNav | Omega Ruby / Alpha Sapphire. Tested on hardware in Alpha Sapphire |
| Chain mode: SOS | Sun / Moon, Ultra Sun / Ultra Moon. Counter tested on hardware in Ultra Sun; Sun / Moon not tested yet |
| Cartridge copies | Same title IDs as digital. Works and tested |
| Random wild encounters | Not supported |

## Install

You need a 3DS with Luma3DS, with the plugin loader on (Rosalina menu: L + D-Pad Down + Select → Plugin loader).

1. Download `autoshinyhunter_vX-X-X.3gx` from the [latest release](../../releases/latest) (X-X-X is the version number) and copy it into your game's folder (create it if needed). Only one .3gx per folder: when updating, delete the old version first.
   - Sun: `/luma/plugins/0004000000164800/`
   - Moon: `/luma/plugins/0004000000175E00/`
   - Ultra Sun: `/luma/plugins/00040000001B5000/`
   - Ultra Moon: `/luma/plugins/00040000001B5100/`
   - Omega Ruby: `/luma/plugins/000400000011C400/`
   - Alpha Sapphire: `/luma/plugins/000400000011C500/`
   - X: `/luma/plugins/0004000000055D00/`
   - Y: `/luma/plugins/0004000000055E00/`
2. Copy `autoshinyhunter.ini` into the same folder and set it up (see [Settings](#settings)), or use a ready-made file from [`examples`](examples). That way each game keeps its own settings. To share one .ini between every game, put it in `/luma/plugins/` instead.
3. Start the game. An "Auto Shiny Hunter" message confirms the plugin loaded.

## Setting up a hunt

**Gifts** (the default, `mode = gift`):
1. Set `species` in the .ini, and `tsv` to your TSV (PKSM shows it).
2. Keep a party slot free: a gift sent to a box can't be seen. Full boxes are fine.
3. Save in front of the NPC, load the save, and press **L + D-Pad Down**.

**Static encounters** (`mode = battle`):
1. Set `mode = battle` and `species`. `tsv` is optional: the plugin reads your TSV from the encounter itself.
2. Save facing the encounter, load the save, and press **L + D-Pad Down**.

**Wormhole legendaries** only appear once you step onto a spot, and the plugin can't walk: Gen 7 only moves with the Circle Pad, which a plugin can't press. Save one step before the spot and hold the Circle Pad toward it with a rubber band; the plugin does the rest. Take the band off before catching. See `examples/wormhole-legendary.ini`.

It then resets until a shiny appears, showing `Reset N - not shiny` each time. On a shiny it stops all input, shows a **SHINY!** badge and reminds you to save every 30 seconds. Each shiny is logged in `/luma/plugins/completed_hunts_log.txt`.

Battle mode never resets without having seen the encounter: if no battle starts in time, it stops and says why.

### Modes that don't hunt

These only read memory and never press buttons. A hunt you were running is paused with its count kept; set `mode` back and press L + D-Pad Down to resume. A shiny lock from that hunt stays on but doesn't get in the way; chain mode also hides its badge and reminder.

**Checking eggs** (`mode = egg`, all eight games, Masuda method included): each egg is listed with its ESV as soon as it joins your party, and **L + D-Pad Down** lists them all again. An egg hatches shiny for the trainer whose TSV equals its ESV, so `- SHINY for you` marks yours. `esv_watch` flags eggs for other TSVs, such as friends you trade with. The list is also saved to `autoshinyhunter_eggs.txt`. See `examples/eggs.ini`.

**Chain fishing** (`mode = chain`, X, Y, Omega Ruby and Alpha Sapphire): **L + D-Pad Down** shows `Fishing chain N - 1/odds` on the top screen, **L + Select** shows the chain, your best this session and the odds, and a broken chain is reported. Set `shiny_charm = yes` if you have it. Running from or catching the Pokémon keeps the chain; moving or a missed hook breaks it. In X, Y, Omega Ruby and Alpha Sapphire the D-Pad also walks, so the L + D-Pad combos turn or step your character; use them during the battle (L + Select is safe anywhere). See `examples/chain-fishing.ini`.

**DexNav** (`mode = chain`, `chain = dexnav` or `auto`, Omega Ruby and Alpha Sapphire): the overlay follows the species you just encountered and shows its search level and the odds for its next encounter, e.g. `Wurmple's Odds` over `DexNav chain 23 - #265 Lv 145 - 1/1059`. The game updates these at different times: the species and search level change when the battle menu appears, and the chain goes up when the battle ends. The 50th and 100th encounters are flagged, and L + Select adds the odds with the random 4% boost. See `examples/dexnav.ini`.

**SOS chains** (`mode = chain`, `chain = sos` or `auto`, Sun, Moon, Ultra Sun and Ultra Moon): the overlay shows `SOS chain N - 1/odds`. The odds go up at chains of 11, 21 and 31 (1/316, or 1/274 with the Shiny Charm). In Sun and Moon the count goes back to 0 after 255 and the odds reset with it; the plugin tells you when that happens. In Ultra Sun and Ultra Moon it stops at 255 and the odds stay. See `examples/sos.ini`.

## Controls

| Combo | Gift / battle mode | Egg mode | Chain mode |
|---|---|---|---|
| L + D-Pad Down | Start / stop the hunt (kill switch) | List the eggs in your party | Show / hide the overlay |
| L + Select | Status: resets, seconds per reset, time hunting, and the odds so far | Status of the paused hunt | Chain, best chain this session, odds |
| L + D-Pad Left | Scan memory for the target species (hunt must be stopped) | Not used | Number search, to find a chain counter (see [`docs/chain-mode.md`](docs/chain-mode.md)) |
| L + D-Pad Up | Clear the "shiny found" lock | Same | Same |
| L + D-Pad Right | Hide / show the SHINY! badge | Same | Not used |

A combo acts once it's been held for about a tenth of a second. Holding D-Pad Down and Select together (Rosalina's menu combo) does nothing until you let go, so opening Rosalina doesn't start or stop anything if you press them together. Select on its own opens the CTRPF menu.

While a hunt runs, the plugin checks the battery about once a minute (`battery_guard`). If it's low and not charging, the hunt stops. If a shiny is waiting to be saved, the reminder tells you to save now.

## Settings

The plugin reads `/luma/plugins/<TitleID>/autoshinyhunter.ini` first, then `/luma/plugins/autoshinyhunter.ini`. Mistakes are shown on screen with the line number. Restart the game after editing.

The default `autoshinyhunter.ini` lists the main settings and the egg and chain mode ones; add any of the others as `key = value` lines.

**Main**

| Key | Default | Meaning |
|---|---|---|
| `species` | required | National Dex number, 1–807. Ignored in egg mode, optional in chain mode |
| `mode` | `gift` | `gift`, `battle`, `egg` (lists your eggs' ESVs) or `chain` (chain fishing / DexNav / SOS overlay) |
| `slot` | `auto` | Gift mode: the party slot the gift lands in. Set it if the plugin says the party reads as full |
| `tsv` | `none` | The target's TSV (0–4095). If it doesn't match, the hunt stops instead of trusting it. In battle mode the encounter's own TSV is always used. In egg mode it's your TSV, read from the eggs if `none` |
| `stop_after` | `0` (off) | Stops after this many resets, at the title screen. L + D-Pad Down starts another session |
| `preview_address` | off | An earlier copy of the gift, for faster resets (see [Scanner](#finding-addresses-with-the-scanner)) |
| `shiny_charm` | `no` | `yes` if you have the Shiny Charm. The odds shown follow the mode: battle mode 1/1366 (gifts stay 1/4096; the Charm doesn't apply to them), and the extra attempts in chain mode |
| `shiny_badge` | `yes` | `no` keeps the SHINY! badge hidden (L + D-Pad Right still shows it) |
| `shiny_reminder` | `yes` | `no` turns off the 30-second "save your game" reminder |
| `battery_guard` | `yes` | `no` turns off the battery guard (no low-battery stop or warning) |

**Egg and chain mode**

| Key | Default | Meaning |
|---|---|---|
| `esv_watch` | off | Egg mode: up to 8 more TSVs (0–4095), comma-separated. Eggs that hatch shiny for them are flagged |
| `egg_auto` | `yes` | Egg mode: `no` only lists eggs when you press L + D-Pad Down |
| `chain` | `auto` | Chain mode: `auto`, `fishing`, `dexnav` or `sos`. `auto` picks what the game has |

**Advanced, rarely needed**

| Key | Default | Meaning |
|---|---|---|
| `timeout_seconds` | `45` | How long a run may take before it counts as stuck. The plugin also learns your usual time |
| `max_timeout_retries` | `2` | Stuck runs in a row that get a reset before the hunt stops |
| `ignore_shiny_lock` | `no` | `yes` lets you start on a species the plugin knows is shiny-locked |
| `party_address` / `party_stride` | built in / `0x1E4` | Live party slot 1 and the bytes between slots, for unsupported versions |
| `battle_address` | built in | One address of the opponent's battle data, for unsupported versions |
| `chain_address` | built in | The chain counter, for versions without a built-in one (find it with the number search) |
| `mash_interval` / `press_frames` | `12` / `4` | Frames between A presses / frames each press is held |

Changing `species` starts a new reset count. A shiny lock is never cleared automatically.

## Finding addresses with the scanner

In gift or battle mode, with the hunt stopped, **L + D-Pad Left** scans memory for `species` and lists every copy found, with its PID and TSV. Results are also saved to `autoshinyhunter_scan.txt` in the game's plugin folder. Scans take up to a few minutes; wait for "Scan done".

- **Preview address:** scan while the gift is on screen, before it joins the party. Reset and scan again. An address that appears both times with a different PID, isn't a party slot and shows your TSV goes in `preview_address`. It differs per gift. To be sure, check its PID matches the party slot's once the gift joins your party.
- **Party address** (if the start check says "No Pokemon in party slot 1"): set `species` to your lead Pokémon and scan. Move it to slot 2 without saving and scan again. The address that moved is `party_address`, and the distance it moved is `party_stride`.

Please open an issue with any addresses you find, so they can be built in.

## Troubleshooting

See [`docs/troubleshooting.md`](docs/troubleshooting.md) for what each message means and what to do about it.

## Building from source

1. Install devkitPro with `libctrpf` and `3gxtool`.
2. Get the [CTRPluginFramework blank template](https://gitlab.com/thepixellizeross/ctrpluginframework-blanktemplate).
3. Rename the template folder to `autoshinyhunter` (the .3gx is named after the folder; releases add the version, as `autoshinyhunter_vX-X-X.3gx`), replace its `Sources/` and `Includes/` with the ones from this repo, then run `make`. The project path must not contain spaces.

### Tests

The parser, the PK7 decryption and the hunt loop are tested on PC against a fake 3DS:

```
cd test
g++ -std=gnu++17 -O1 -Isim -I../Includes test_hunt.cpp -o test_hunt && ./test_hunt
g++ -std=c++17 -O2 -I../Includes test_pk7.cpp -o test_pk7 && ./test_pk7 --selftest
```

`test_pk7` can also read a real `.ek7` exported from PKHeX: `./test_pk7 file.ek7`.

## Credits

- [CTRPluginFramework](https://gitlab.com/thepixellizeross/ctrpluginframework) by Nanquitas and PabloMK7
- PK7 format as documented by the PKHeX project
- [Luma3DS](https://github.com/LumaTeam/Luma3DS): the plugin loader, and the debugger used to find the ORAS input hook
- [PokeReader](https://github.com/zaksabeast/PokeReader): the SOS chain counter addresses

## License

MIT, see [LICENSE](LICENSE).

The released .3gx includes CTRPluginFramework, which is under its own license (see its repository).
