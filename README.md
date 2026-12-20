# Auto Shiny Hunter

A Luma3DS plugin that soft-resets gift Pokémon and static encounters in **Pokémon Sun, Moon, Ultra Sun, Ultra Moon, Omega Ruby and Alpha Sapphire** until one is shiny. It reads the Pokémon straight from memory, so it never resets past a shiny, and settings live in a text file on the SD card, so nothing needs compiling.

- Mashes A through the dialogue, checks the Pokémon before every button press, and soft-resets if it isn't shiny.
- Picks up again by itself after every reset, and retries a reset until it takes.
- On a shiny, stops all input and keeps that lock even if the game restarts.
- Won't start on an unloaded save, a wrong address or a shiny-locked species.

## Status

| | |
|---|---|
| Ultra Sun and Ultra Moon | Tested on hardware (3,590-reset Partner Cap Pikachu shiny hunt) |
| Sun / Moon | Supported. Party address confirmed on hardware (same for both) |
| Cartridge copies | Same title IDs as digital. Works and tested |
| Static encounters (battle mode) | Ultra Sun and Ultra Moon. Tested on hardware (Pheromosa, and Zekrom from an Ultra Wormhole). Sun/Moon need `battle_address` |
| Omega Ruby / Alpha Sapphire | v1.4 only. Battle mode tested on hardware in Alpha Sapphire; Omega Ruby's button presses and resets tested. In-game gifts appear to be shiny-locked, so use battle mode |
| X / Y | In progress for 3.0.0 (v1.5): party address and input hook found in X, not yet tested in a hunt. Every legendary is shiny-locked there, so gift mode only |
| Wild encounters (SOS, random) | Not supported |

## Install

You need a 3DS with Luma3DS, with the plugin loader on (Rosalina menu: L + D-Pad Down + Select → Plugin loader).

1. Download `autoshinyhunter.3gx` from [Releases](../../releases) and copy it into your game's folder (create it if needed). Only one .3gx per folder.
   - Sun: `/luma/plugins/0004000000164800/`
   - Moon: `/luma/plugins/0004000000175E00/`
   - Ultra Sun: `/luma/plugins/00040000001B5000/`
   - Ultra Moon: `/luma/plugins/00040000001B5100/`
   - Omega Ruby: `/luma/plugins/000400000011C400/`
   - Alpha Sapphire: `/luma/plugins/000400000011C500/`
   - X: `/luma/plugins/0004000000055D00/`
   - Y: `/luma/plugins/0004000000055E00/`
2. Copy `autoshinyhunter.ini` to `/luma/plugins/` and set it up (see [Settings](#settings)), or use a ready-made file from [`examples`](examples).
3. Start the game. An "Auto Shiny Hunter" message confirms the plugin loaded.

## Setting up a hunt

**Gifts** (the default, `mode = gift`):
1. Set `species` in the .ini, and `tsv` to your TSV (PKSM shows it).
2. Keep a party slot free: a gift sent to a box can't be seen. Full boxes are fine.
3. Save in front of the NPC, load the save, and press **L + D-Pad Down**.

**Static encounters** (`mode = battle`):
1. Set `mode = battle` and `species`. `tsv` is optional: the plugin reads your TSV from the encounter itself.
2. Save facing the encounter, load the save, and press **L + D-Pad Down**.

**Checking eggs** (`mode = egg`): no hunting. Each egg is listed with its ESV as soon as it joins your party, and **L + D-Pad Down** lists them all again. An egg hatches shiny for the trainer whose TSV equals its ESV, so `- SHINY for you` marks yours. `esv_watch` flags eggs for other TSVs, such as friends you trade with. The list is also saved to `autoshinyhunter_eggs.txt`. A hunt you were running is paused, with its count kept; set `mode` back and press L + D-Pad Down to resume. See `examples/eggs.ini`.

**Chain fishing** (`mode = chain`, X, Y, Omega Ruby and Alpha Sapphire): no hunting. **L + D-Pad Down** shows `Fishing chain N - 1/odds` on the top screen, **L + Select** shows the chain, your best this session and the odds, and a broken chain is reported. Set `shiny_charm = yes` if you have it. Running from or catching the Pokémon keeps the chain; moving or a missed hook breaks it. Pressing L + D-Pad Left turns your character, so use the combos during the battle. See `examples/chain-fishing.ini`.

**DexNav** (`mode = chain`, `chain = dexnav` or `auto`, Omega Ruby and Alpha Sapphire): the overlay follows the species you just encountered and shows its search level and the odds for its next encounter, e.g. `Wurmple's Odds` over `DexNav chain 23 - #265 Lv 145 - 1/1012`. The 50th and 100th encounters are flagged, and L + Select adds the odds with the random 4% boost. See `examples/dexnav.ini`.

**Wormhole legendaries** only appear once you step onto a spot, and the plugin can't walk: Gen 7 only moves with the Circle Pad, which a plugin can't press. Save one step before the spot and hold the Circle Pad toward it with a rubber band; the plugin does the rest. Take the band off before catching. See `examples/wormhole-legendary.ini`.

It then resets until a shiny appears, showing `Reset N - not shiny` each time. On a shiny it stops all input, shows a **SHINY!** badge and reminds you to save every 30 seconds. Each shiny is logged in `/luma/plugins/completed_hunts_log.txt`.

Battle mode never resets without having seen the encounter: if no battle starts in time, it stops and says why.

## Recommended hunts

Gifts that can be shiny, at 1/4096 per reset (the Shiny Charm doesn't apply). Each has a ready-made file in [`examples`](examples): rename it to `autoshinyhunter.ini` and set your TSV. The Partner Cap Pikachu file already has the right one. For the Ultra Beasts, use `examples/ultra-beast.ini`, which needs no TSV.

| Gift | Games | `species` | `tsv` | Where | Notes |
|---|---|---|---|---|---|
| Type: Null | USUM | `772` | yours | Wicke, Ancient Poni Path, after the Elite Four | With party and boxes full, Wicke gives it at Aether Paradise instead. Example file includes a preview address for faster resets |
| Type: Null | SM | `772` | yours | Gladion, Aether Paradise, after the Elite Four | |
| Poipole | USUM | `803` | yours | Ultra Recon Squad, Megalo Tower, after Ultra Necrozma | Example file includes a preview address for faster resets |
| Partner Cap Pikachu | USUM | `25` | `1009` | Deliveryman in Pikachu Valley, after its QR Code | Its OT is Ash. It can never be shiny for you if your own TSV is also 1009 |
| Porygon | All | `137` | yours | Aether House, Route 15 | SM: after the Elite Four. USUM: after Team Rainbow Rocket |
| Aerodactyl | All | `142` | yours | Ace Trainer on the Huntail boat, Seafolk Village | |

USUM = Ultra Sun and Ultra Moon, SM = Sun and Moon.

In **Omega Ruby and Alpha Sapphire**, the in-game gifts appear to be shiny-locked, so hunt static legendaries in battle mode (`mode = battle`, `species` set to the legendary). The plugin refuses the ones it knows are shiny-locked there (Kyogre, Groudon, Rayquaza, Deoxys).

## Controls

| Combo | Action |
|---|---|
| L + D-Pad Down | Start / stop the hunt (kill switch). Egg mode: list the eggs in your party |
| L + D-Pad Up | Clear the "shiny found" lock |
| L + D-Pad Right | Hide / show the SHINY! badge |
| L + Select | Status: resets, seconds per reset, time hunting, and the odds so far |
| L + D-Pad Left | Scan memory for the target species (hunt must be stopped) |

While a hunt runs, the plugin checks the battery about once a minute. If it's low and not charging, the hunt stops. If a shiny is waiting to be saved, the reminder tells you to save now.

## Settings

The plugin reads `/luma/plugins/<TitleID>/autoshinyhunter.ini` first, then `/luma/plugins/autoshinyhunter.ini`. Mistakes are shown on screen with the line number. Restart the game after editing.

The default `autoshinyhunter.ini` only lists the main settings; add any of the others as `key = value` lines.

**Main**

| Key | Default | Meaning |
|---|---|---|
| `species` | required | National Dex number, 1–807. Ignored in egg mode, optional in chain mode |
| `mode` | `gift` | `gift`, `battle`, `egg` (lists your eggs' ESVs) or `chain` (chain fishing / DexNav overlay) |
| `tsv` | `none` | The target's TSV (0–4095). If it doesn't match, the hunt stops instead of trusting it. In battle mode the encounter's own TSV is always used |
| `stop_after` | `0` (off) | Stops after this many resets, at the title screen. L + D-Pad Down starts another session |
| `preview_address` | off | An earlier copy of the gift, for faster resets (see [Scanner](#finding-addresses-with-the-scanner)) |

**Egg and chain mode**

| Key | Default | Meaning |
|---|---|---|
| `esv_watch` | off | Egg mode: up to 8 more TSVs (0–4095), comma-separated. Eggs that hatch shiny for them are flagged |
| `egg_auto` | `yes` | Egg mode: `no` only lists eggs when you press L + D-Pad Down |
| `chain` | `auto` | Chain mode: `auto`, `fishing` or `dexnav` |
| `shiny_charm` | `no` | Chain mode: `yes` counts the Shiny Charm's extra attempts in the odds shown |

**Advanced, rarely needed**

| Key | Default | Meaning |
|---|---|---|
| `slot` | `auto` | Gift mode: the party slot the gift lands in. Set it if the plugin says the party reads as full |
| `shiny_odds` | blank | Odds the L + Select status uses, as `4096` or `1/4096`. Blank uses 1/4096 (gifts never get the Shiny Charm) |
| `timeout_seconds` | `45` | How long a run may take before it counts as stuck. The plugin also learns your usual time |
| `max_timeout_retries` | `2` | Stuck runs in a row that get a reset before the hunt stops |
| `shiny_badge` | `yes` | `no` keeps the SHINY! badge hidden (L + D-Pad Right still shows it) |
| `shiny_reminder` | `yes` | `no` turns off the 30-second "save your game" reminder |
| `battery_guard` | `yes` | `no` turns off the battery guard (no low-battery stop or warning) |
| `ignore_shiny_lock` | `no` | `yes` lets you start on a species the plugin knows is shiny-locked |
| `party_address` / `party_stride` | built in / `0x1E4` | Live party slot 1 and the bytes between slots, for unsupported versions |
| `battle_address` | built in | One address of the opponent's battle data, for unsupported versions |
| `chain_address` | built in | The chain counter, for versions without a built-in one (find it with the number search) |
| `mash_interval` / `press_frames` | `12` / `4` | Frames between A presses / frames each press is held |

Changing `species` starts a new reset count. A shiny lock is never cleared automatically.

## Finding addresses with the scanner

With the hunt stopped, **L + D-Pad Left** scans memory for `species` and lists every copy found, with its PID and TSV. Results are also saved to `autoshinyhunter_scan.txt` in the game's plugin folder. Scans take up to a few minutes; wait for "Scan done".

- **Preview address:** scan while the gift is on screen, before it joins the party. Reset and scan again. An address that appears both times with a different PID, isn't a party slot and shows your TSV goes in `preview_address`. It differs per gift. To be sure, check its PID matches the party slot's once the gift joins your party.
- **Party address** (if the start check says "No Pokemon in party slot 1"): set `species` to your lead Pokémon and scan. Move it to slot 2 without saving and scan again. The address that moved is `party_address`, and the distance it moved is `party_stride`.

Please open an issue with any addresses you find, so they can be built in.

## Troubleshooting

| What you see | What to do |
|---|---|
| No "Auto Shiny Hunter" message at launch | Turn on the plugin loader, and check the .3gx is the only one in the right title ID folder |
| `No autoshinyhunter.ini found...` | Put the .ini in `/luma/plugins/` or the game's plugin folder |
| `autoshinyhunter.ini: line N: ...` | Fix that line as the message says, then restart the game |
| `... is shiny-locked ... Hunt refused.` / `Ultra Beasts ... can't be shiny ... in Sun/Moon` | That encounter can never be shiny. Check `species`, or hunt it in Ultra Sun/Ultra Moon |
| `No Pokemon in party slot 1 at ...` | Load your save first. If you did, see [the scanner](#finding-addresses-with-the-scanner) |
| `Party reads as full...` | An empty slot holds leftover data. Set `slot` to the slot that's empty in-game |
| `Stopped: the gift's TSV is X ...` | Fix `tsv`. In-game gifts carry your TSV; Partner Cap Pikachu carries 1009 |
| `Timed out (1/2) ...` | Occasional timeouts are normal. If every run times out, check the gift lands in your party, or raise `timeout_seconds` |
| `Stopped after repeated timeouts` / `Stopped, no reset` | Runs went nowhere; the message says why. Check your save spot and `species` |
| Your character doesn't walk to a wormhole legendary | The plugin only presses A, and Gen 7 ignores the D-Pad for walking. Hold the Circle Pad with a rubber band (see [Setting up a hunt](#setting-up-a-hunt)) |
| `Battle mode doesn't know ...'s battle memory yet` | Find an address with the scanner during a battle and set `battle_address` |
| `Shiny lock is on. L+Up clears it.` | Save your game, then press L + D-Pad Up to hunt again |
| `Input hook doesn't match this version of ...` | Install the game's latest update (Omega Ruby / Alpha Sapphire v1.4, X / Y v1.5), then restart the game |
| `Battery low - hunt stopped.` | Plug the 3DS in, then press L + D-Pad Down to carry on |

## Building from source

1. Install devkitPro with `libctrpf` and `3gxtool`.
2. Get the [CTRPluginFramework blank template](https://gitlab.com/thepixellizeross/ctrpluginframework-blanktemplate).
3. Rename the template folder to `autoshinyhunter` (the .3gx is named after the folder), replace its `Sources/` and `Includes/` with the ones from this repo, then run `make`. The project path must not contain spaces.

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

## License

MIT, see [LICENSE](LICENSE).

The released .3gx includes CTRPluginFramework, which is under its own license (see its repository).
