# Auto Shiny Hunter

A Luma3DS plugin that soft-resets gift Pokémon in **Pokémon Sun, Moon, Ultra Sun and Ultra Moon** until one is shiny. It reads the Pokémon straight from memory, so it never resets past a shiny. When it finds one it stops all input and waits for you to save.

You pick the target in a text file on the SD card. Nothing needs compiling.

- Mashes A through the dialogue, checks the gift as soon as it reaches your party, and soft-resets if it isn't shiny.
- Saves its state to the SD card, so it picks up again after every reset.
- Stops everything on a shiny and keeps that "shiny found" lock even if the game restarts.
- Has a kill switch and safety checks. It won't start on a full party, an unloaded save, a wrong address or a shiny-locked species.

## Status

| | |
|---|---|
| Ultra Sun (digital) and Ultra Moon (cartridge) | Tested on hardware (3,590-reset Partner Cap Pikachu shiny hunt) |
| Cartridge copies | Same title IDs as digital. Works and tested |
| Sun / Moon | Supported. Party address confirmed on hardware (same for both) |
| Static / wild encounters | Not in v1.1.1 (gifts only) |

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
3. Copy `autoshinyhunter.ini` to `/luma/plugins/` and edit it (see below).
4. Start the game. An "Auto Shiny Hunter 1.1.1" message confirms the plugin loaded.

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
- on a shiny, stops all input, shows a small **SHINY!** badge in the corner, and reminds you every 30 seconds to save.

Watch the first few loops to confirm you see `Reset 1 - not shiny`, `Reset 2 ...` and so on.

## Recommended hunts

These gifts land in your party and can be shiny, so they work as-is. Odds are 1/4096 per reset; the Shiny Charm doesn't apply to gifts.

Locations are for Ultra Sun and Ultra Moon. In Sun and Moon, Type: Null comes from Gladion at Aether Paradise after the Elite Four; Poipole and Partner Cap Pikachu aren't in Sun and Moon.

| Gift | `species` | `tsv` | Where | Notes |
|---|---|---|---|---|
| Type: Null | `772` | your TSV | Wicke, Ancient Poni Path, after the Elite Four | If your party and boxes are both full there, Wicke gives it later at Aether Paradise instead. Either way, have a free party slot when you actually receive it |
| Poipole | `803` | your TSV | Ultra Recon Squad, Megalo Tower, after Ultra Necrozma | Save before the Ultra Recon Squad hands it over |
| Partner Cap Pikachu | `25` | `1009` | Deliveryman in Pikachu Valley, after scanning its QR Code | Its OT is Ash, so its TSV is 1009, not yours. A bug makes it possible to get shiny, **unless your own TSV is also 1009**, in which case it can never be shiny for you |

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
| `tsv` | `none` | The gift's TSV (0–4095). In-game gifts carry yours. Wonder Card gifts with a fixed OT carry that OT's TSV. If set, a gift with a different TSV stops the hunt instead of being trusted. `none` skips the check |
| `slot` | `auto` | Party slot the gift lands in. `auto` is the first empty slot when you start, which is where the game puts it. Empty slots can still hold leftover data from a Pokémon that left your party, which makes them read as occupied. If the plugin says the party is full but a slot is empty in-game, set `slot` to that slot's number |
| `preview_address` | off | Optional earlier copy of the gift (see [Speed-up](#speed-up-preview-address)) |
| `party_address` | built in | Live party slot 1. Only needed for unsupported versions |
| `party_stride` | `0x1E4` | Bytes between party slots |
| `mash_interval` | `12` | Frames between A presses |
| `press_frames` | `4` | Frames each A press is held. Must be smaller than `mash_interval` |
| `timeout_seconds` | `45` | Longest a run may take before it counts as stuck. The plugin also learns your usual time and shortens this |
| `max_timeout_retries` | `2` | Stuck runs in a row that get a reset before the hunt stops. `0` stops on the first one |
| `ignore_shiny_lock` | `no` | `yes` lets you start on a species listed below |
| `shiny_badge` | `yes` | Shows the small SHINY! badge when a shiny is found. `no` keeps it hidden; L + D-Pad Right still shows it. The text messages appear either way |

Changing `species` starts a fresh reset count. A "shiny found" lock is never cleared automatically.

## Safety

- **Checks before pressing anything** every frame, so a shiny that appears is seen before the next input.
- **Re-checks every party slot** before a timeout reset, in case the gift landed somewhere unexpected. Pokémon that were already in your party when you started are ignored.
- **Shiny lock** is saved to the SD card. While it's on, the plugin presses nothing, even after a restart.
- **Retries resets** until one takes, so a reset pressed during an animation isn't lost.

## Shiny-locked species

These can't be shiny from gifts or static encounters in Gen 7, so the plugin refuses them: Zygarde, Tapu Koko, Tapu Lele, Tapu Bulu, Tapu Fini, Cosmog, Cosmoem, Solgaleo, Lunala, Necrozma, Magearna, Marshadow, Zeraora. Type: Null is not on the list.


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
