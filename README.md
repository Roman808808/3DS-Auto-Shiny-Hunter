# Auto Shiny Hunter

A Luma3DS plugin that soft-resets gift Pokémon and static encounters in **Pokémon Sun, Moon, Ultra Sun and Ultra Moon** until one is shiny. It reads the Pokémon straight from memory, so it never resets past a shiny. When it finds one it stops all input and waits for you to save.

You pick the target in a text file on the SD card. Nothing needs compiling.

- Mashes A through the dialogue, checks the gift as soon as it reaches your party, and soft-resets if it isn't shiny.
- Saves its state to the SD card, so it picks up again after every reset.
- Stops everything on a shiny and keeps that "shiny found" lock even if the game restarts.
- Has a kill switch and safety checks. It won't start on a full party, an unloaded save, a wrong address or a shiny-locked species.

## Status

| | |
|---|---|
| Ultra Sun and Ultra Moon | Tested on hardware (3,590-reset Partner Cap Pikachu shiny hunt) |
| Sun / Moon | Supported. Party address confirmed on hardware (same for both) |
| Cartridge copies | Same title IDs as digital. Works and tested |
| Static encounters (battle mode) | Ultra Sun and Ultra Moon. Tested on hardware (Pheromosa). Sun/Moon need `battle_address` |
| Wild encounters (SOS, random) | Not supported |

## Requirements

- A 3DS with Luma3DS custom firmware (plugin loader on in Rosalina: L + D-Pad Down + Select → Plugin loader)
- Pokémon Sun, Moon, Ultra Sun or Ultra Moon
- Your TSV, if you want the plugin to double-check each gift (PKSM shows it)

## Install

1. Download `autoshinyhunter.3gx` from [Releases](../../releases).
2. Copy it into the folder for your game (create the folder if it doesn't exist):
   - Sun: `/luma/plugins/0004000000164800/`
   - Moon: `/luma/plugins/0004000000175E00/`
   - Ultra Sun: `/luma/plugins/00040000001B5000/`
   - Ultra Moon: `/luma/plugins/00040000001B5100/`
3. Copy `autoshinyhunter.ini` to `/luma/plugins/` and edit it (see below). For the hunts listed under [Recommended hunts](#recommended-hunts) and the Ultra Beasts, you can use a ready-made file from the [`examples`](examples) folder instead: rename it to `autoshinyhunter.ini`, and in the gift files change `tsv = none` to your own TSV (PKSM shows it). The Partner Cap Pikachu file already has the right TSV (1009), so leave it as is. The Ultra Beast file doesn't need one.
4. Start the game. An "Auto Shiny Hunter 1.2.1" message confirms the plugin loaded.

Only one .3gx per game folder: remove any other plugins there.

## Setting up a hunt

1. Put the gift's species number in `autoshinyhunter.ini`. For gifts with your OT, also set `tsv` to your TSV.
2. **Keep at least one party slot empty.** The gift has to land in your party; a full party sends it to a box, where the plugin can't see it. Full boxes are fine.
3. Save right in front of the NPC who gives the gift.
4. Load the save, then press **L + D-Pad Down** to start.

The plugin then:
- mashes A (5 presses a second) until the gift shows up in the party,
- shows `Reset N - not shiny` and soft-resets (L + R + Start) if it isn't shiny,
- resumes by itself after the game reloads, back at step 4,
- on a shiny, stops all input, shows a small **SHINY!** badge in the corner, and reminds you every 30 seconds to save,
- and records the hunt in `/luma/plugins/completed_hunts_log.txt`: date and time (from the 3DS clock), game, species, number of resets, PID and EC. Every game adds to the same file.

Watch the first few loops to confirm you see `Reset 1 - not shiny`, `Reset 2 ...` and so on.

### Static encounters (battle mode)

For Pokémon you battle once from a save in front of them, such as the Ultra Beasts in Ultra Space Wilds:

1. Set `mode = battle` and the encounter's `species` in `autoshinyhunter.ini`. `tsv` is optional here: the plugin takes your TSV from the encounter itself, so it can't miss a shiny because of a wrong setting.
2. Save right in front of the encounter, facing it.
3. Load the save, then press **L + D-Pad Down** to start.

The plugin mashes A to start the battle, reads the opponent as the battle loads, and stops pressing anything the moment it sees it. If it isn't shiny, it resets. If it is, it stops all input so you can catch it.

Battle mode never resets without having seen the encounter. If no battle starts in time, it stops and tells you why, so a shiny it couldn't read is never thrown away.

Ultra Beasts can't be shiny as static encounters in Sun and Moon, so the plugin refuses them there.

## Recommended hunts

These gifts land in your party and can be shiny, so they work as-is in gift mode. Odds are 1/4096 per reset; the Shiny Charm doesn't apply to gifts. Ready-made settings for each are in the [`examples`](examples) folder. For static encounters such as the Ultra Beasts, see [battle mode](#static-encounters-battle-mode).

| Gift | Games | `species` | `tsv` | Where | Notes |
|---|---|---|---|---|---|
| Type: Null | USUM | `772` | your TSV | Wicke, Ancient Poni Path, after the Elite Four | If your party and boxes are both full there, Wicke gives it later at Aether Paradise instead. Either way, have a free party slot when you actually receive it |
| Type: Null | SM | `772` | your TSV | Gladion, Aether Paradise, after the Elite Four | |
| Poipole | USUM | `803` | your TSV | Ultra Recon Squad, Megalo Tower, after Ultra Necrozma | Save before the Ultra Recon Squad hands it over |
| Partner Cap Pikachu | USUM | `25` | `1009` | Deliveryman in Pikachu Valley, after scanning its QR Code | Its OT is Ash, so its TSV is 1009, not yours. A bug makes it possible to get shiny, **unless your own TSV is also 1009**, in which case it can never be shiny for you |
| Porygon | All four | `137` | your TSV | Aether House, Route 15 | Sun/Moon: after the Elite Four. Ultra Sun/Ultra Moon: after Team Rainbow Rocket |
| Aerodactyl | All four | `142` | your TSV | Ace Trainer on the Huntail boat, Seafolk Village | |

USUM = Ultra Sun and Ultra Moon, SM = Sun and Moon.

## Controls

| Combo | Action |
|---|---|
| L + D-Pad Down | Start / stop the hunt (kill switch) |
| L + D-Pad Up | Clear the "shiny found" lock |
| L + D-Pad Right | Hide / show the SHINY! badge |
| L + D-Pad Left | Scan memory for the target species (hunt must be stopped) |

## autoshinyhunter.ini

The plugin looks in `/luma/plugins/<TitleID>/autoshinyhunter.ini` first, then `/luma/plugins/autoshinyhunter.ini`. Errors are shown on screen with the line number, and the hunt won't start until they're fixed. Restart the game after editing.

| Key | Default | Meaning |
|---|---|---|
| `species` | required | National Dex number of the gift, 1–807 |
| `mode` | `gift` | `gift` for Pokémon you receive, `battle` for static encounters |
| `tsv` | `none` | The gift's TSV (0–4095). In-game gifts carry yours. Wonder Card gifts with a fixed OT carry that OT's TSV. If set, a gift with a different TSV stops the hunt instead of being trusted. `none` skips the check. In battle mode it's only a double-check: the encounter's own TSV is always used |
| `slot` | `auto` | Gift mode only. Party slot the gift lands in. `auto` is the first empty slot when you start, which is where the game puts it. Empty slots can still hold leftover data from a Pokémon that left your party, which makes them read as occupied. If the plugin says the party is full but a slot is empty in-game, set `slot` to that slot's number |
| `preview_address` | off | Optional earlier copy of the gift (see [Speed-up](#speed-up-preview-address)) |
| `party_address` | built in | Live party slot 1. Only needed for unsupported versions |
| `party_stride` | `0x1E4` | Bytes between party slots |
| `mash_interval` | `12` | Frames between A presses |
| `press_frames` | `4` | Frames each A press is held. Must be smaller than `mash_interval` |
| `timeout_seconds` | `45` | Longest a run may take before it counts as stuck. The plugin also learns your usual time and shortens this |
| `max_timeout_retries` | `2` | Stuck runs in a row that get a reset before the hunt stops. `0` stops on the first one |
| `ignore_shiny_lock` | `no` | `yes` lets you start on a species the plugin knows is shiny-locked. It names the species when it refuses |
| `battle_address` | built in | Battle mode, unsupported versions only: one memory address of the opponent's battle data, found with the scanner during a battle |
| `stop_after` | `0` (off) | Stops the hunt after this many resets, counted from when you last pressed L + D-Pad Down. It stops at the title screen after the last reset, never on a received gift or mid-battle. Press L + D-Pad Down for another session. A shiny stops it sooner as usual |
| `shiny_reminder` | `yes` | `no` turns off the "save your game" reminder that repeats every 30 seconds after a shiny. The first message still appears |
| `shiny_badge` | `yes` | Shows the small SHINY! badge when a shiny is found. `no` keeps it hidden; L + D-Pad Right still shows it. The text messages appear either way |

Changing `species` starts a fresh reset count. A "shiny found" lock is never cleared automatically.

## Safety

- **Checks before pressing anything** every frame, so a shiny that appears is seen before the next input.
- **Re-checks every party slot** before a timeout reset, in case the gift landed somewhere unexpected. Pokémon that were already in your party when you started are ignored.
- **Shiny lock** is saved to the SD card. While it's on, the plugin presses nothing, even after a restart.
- **Retries resets** until one takes, so a reset pressed during an animation isn't lost.

## Speed-up: preview address

Some gifts are copied into memory while they're shown on screen, a few seconds before they join the party. Watching that copy makes each loop faster.

1. Stop the hunt. Talk to the NPC and, while the gift is on screen (before it's added to the party), press **L + D-Pad Left**.
2. Results are shown and saved to `autoshinyhunter_scan.txt` in the game's plugin folder. Party slots are labelled.
3. Reset and do it again. An address that shows up both times with a **different PID**, and isn't a party slot, is the preview copy.
4. Put it in `preview_address`. If nothing qualifies, leave it off; the party check works without it.

## Other versions

A game version where the start check reports "No Pokemon in party slot 1" needs the live party address. The scan takes up to a few minutes and shows its progress; wait for "Scan done" before moving anything.

1. Set `species` to your **lead Pokémon's** species and `tsv = none`.
2. Load your save, stop the hunt, and scan (L + D-Pad Left). Note every hit.
3. Without saving, move the lead to party slot 2 and scan again.
4. The address that moved is the live party. Its first-scan address is `party_address`, and the distance it moved is `party_stride`. Addresses that didn't move are save or box copies.
5. Set both, set `species` back to your target, and restart the game.

Please open an issue with the addresses so the version can be added to the built-in table.

## Troubleshooting

| What you see | What it means and what to do |
|---|---|
| No "Auto Shiny Hunter" message when the game starts | The plugin didn't load. Check that the plugin loader is on in Rosalina, the .3gx is in the right title ID folder, and it's the only .3gx there |
| `No autoshinyhunter.ini found...` | Put `autoshinyhunter.ini` in `/luma/plugins/` or the game's plugin folder |
| `autoshinyhunter.ini: line N: ...` | That line has a mistake; the message says what's expected. Fix it and restart the game |
| `... can't be shiny from gifts in Gen 7. Hunt refused.` | That species is shiny-locked, so hunting it can't succeed. Check `species` |
| `No Pokemon in party slot 1 at ...` | Load your save before starting the hunt. If you did, your game version needs `party_address` (see [Other versions](#other-versions)) |
| `Party reads as full...` | An empty slot still holds data from a Pokémon that left your party. Set `slot` to the number of the slot that's empty in-game. With `preview_address` set, the hunt starts anyway and shows `relying on preview_address` |
| `Slot N holds data... Watching it anyway.` | Normal when `slot` is set and that slot has leftover data. The hunt works as usual |
| `Stopped: the gift's TSV is X, autoshinyhunter.ini says Y.` | `tsv` doesn't match the gift. In-game gifts carry your TSV; Partner Cap Pikachu carries 1009. Fix `tsv`, or set it to `none` |
| `Timed out (1/2): ... Resetting.` | The gift didn't appear in time. Once in a while is normal (slow loads). If it happens every run, check that the gift lands in your party and raise `timeout_seconds` |
| `Stopped after repeated timeouts: ...` | Several runs in a row went nowhere. The reason at the end says why. Watch one run to see where it gets stuck |
| `Stopped, no reset: ...` (battle mode) | No encounter was seen in time, so the plugin stopped rather than risk resetting past a shiny. Check that you saved facing the encounter and that `species` is right |
| `Battle mode doesn't know ...'s battle memory yet` | Battle addresses for that game aren't built in. Find one with the scanner during a battle and set `battle_address` |
| `Ultra Beasts (#...) can't be shiny as static encounters in Sun/Moon` | They're shiny-locked there. Hunt them in Ultra Sun or Ultra Moon |
| `Reset didn't take after 30 s - re-checking.` | The soft reset was blocked, often by an animation. It retries by itself |
| The hunt starts again after a restart | Expected: it resumes after every reset. Press L + D-Pad Down to stop it |
| `Stopped after N resets (stop_after)...` | The limit you set in `stop_after` was reached. Press L + D-Pad Down to run another session |
| `Shiny lock is on. L+Up clears it.` | A shiny was found earlier. Save your game, then press L + D-Pad Up to hunt again |
| The game crashes during a scan (data abort) | Fixed in v1.1.0. Update the plugin |
| Windows offers to scan and fix the SD card | The 3DS was switched off without a clean shutdown. Back up the card, let Windows fix it, and turn the 3DS off from the power menu |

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

## License

MIT, see [LICENSE](LICENSE).

The released .3gx includes CTRPluginFramework, which is under its own license (see its repository).
