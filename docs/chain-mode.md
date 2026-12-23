# Chain mode (3.0.0, in progress)

Working notes for `mode = chain`. The README covers using it; this file is the plan and the details (the number search steps below are linked from the README).

## Status

| Part | State |
|---|---|
| `.ini` settings (`mode = chain`, `chain`, `shiny_charm`, `chain_address`) | Parsed and tested |
| Pausing a running hunt in chain mode | Done (same as egg mode) |
| Number search (L+Left) | Built; used on X to find the chain fishing counter |
| Overlay (L+Down) and chain status (L+Select) | Chain fishing: built and tested on hardware in X and Alpha Sapphire |
| Built-in counter addresses | Chain fishing (1 byte): X 0x08D1B2C4 (Y assumed the same), Alpha Sapphire 0x08D3B460 (Omega Ruby assumed the same). DexNav (ORAS): chain 0x08D3B57C (1 byte), search levels at 0x08C82668 + 2 x dex (u16, live). SOS (1 byte): Sun/Moon 0x3003960D, USUM 0x300397F9, both from PokeReader's source |
| DexNav overlay | Built: follows the species whose search level just went up; odds checked against Serebii's table. Tested on hardware in Alpha Sapphire |
| SOS overlay | Built. Counter tested on hardware in Ultra Sun (Ultra Moon shares the address); Sun/Moon not tested yet |

## Settings

```
mode        = chain
chain       = auto     ; auto, fishing, dexnav or sos
shiny_charm = no       ; adds the Charm's rolls to the odds shown
species     = none     ; optional, DexNav only: the species to show before the first encounter
; chain_address = 0x00000000   ; for versions without a built-in counter address
```

- `chain = auto`: SOS in Sun/Moon and USUM; in ORAS whichever chain is running (fishing or DexNav).
- `species` is optional and only read for DexNav: the overlay shows it until the first DexNav encounter, then follows whichever species' search level goes up.
- `shiny_charm` only changes the odds shown. It's shared with the hunter's L+Select status (battle mode: 3 rolls).

## Controls

| Combo | Action |
|---|---|
| L+Down | Show / hide the overlay, e.g. `Fishing chain 12 - 1/171` |
| L+Select | Chain, best chain this session, odds; search level for DexNav |
| L+Left | Number search: type the chain value on CTRPF's keyboard; the first search covers all memory, each later one narrows the matches |

## Number search

1. Start a chain and note its value (for example 3 hooks).
2. L+Left, type 3: every address holding 3 is kept (u8 and u16 both checked).
3. Raise or break the chain, L+Left again with the new value: only addresses that changed to it stay.
4. Repeat until one or two remain, then confirm with `chain_address` and report it so it can be built in.

Values up to 255 are searched as 1 byte, larger ones as 2 bytes. It covers the game's own data (0x00100000-0x06000000) plus the species scanner's ranges, and skips the plugin's memory. Up to 32,768 matches are kept; if the first search fills that, start with a bigger chain value. Cancelling the keyboard clears the matches; L+Left during a first search cancels it. Writes the matches to `autoshinyhunter_numbers.txt` (up to 500 listed).

## Odds

- Chain fishing (Gen 6), confirmed on Bulbapedia ("Fishing"): attempts = 1 + 2 x chain, capped at 41 from a chain of 20 (about 1/100); the Shiny Charm adds 2. Built in.
- SOS (Gen 7), built in: 1 attempt up to a chain of 10, 5 from 11, 9 from 21, 13 from 31 (Bulbapedia, 3DSRNGTool); the Shiny Charm adds 2. Sun/Moon's counter wraps from 255 to 0 and the bonus with it; USUM's stops at 255.
- DexNav (ORAS), built in: forced-shiny checks = 1 (+4 on the random 4% boost, +2 Charm, +5 on the 50th, +10 on the 100th encounter), each passing with ceil(target)/10000 where target = 6/level to 100, 2/level to 200, then 1/level, over 100; plus the normal 1/4096 (3 rolls with the Charm). Matches Serebii for the unboosted and boosted columns. Serebii's 50th/100th columns look like they include the boost; the overlay shows them without it.
- Shiny Charm: +2 rolls in all three.

Odds shown = 1 - (4095/4096)^rolls, written as 1/N.

## Open questions

- SOS: whether the counter goes up before or after an ally's shininess is rolled (the odds could step up one ally sooner than shown), when it drops to 0 (battle end or next battle), and whether it carries on after the original caller is knocked out.
- Omega Ruby and Y: the fishing (and, for Omega Ruby, DexNav) addresses are assumed to match Alpha Sapphire and X; not confirmed yet.

Answered: the fishing and DexNav counters are 1 byte and stay at one address between areas and battles. A failed SOS call doesn't change the SOS counter (Ultra Sun). In Alpha Sapphire the search level goes up when the battle menu appears, and the DexNav chain when the battle ends.
