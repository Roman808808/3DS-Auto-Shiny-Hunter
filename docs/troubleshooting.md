# Troubleshooting

Messages the plugin shows, and what to do about them. Setup and settings are in the [README](../README.md).

| What you see | What to do |
|---|---|
| No "Auto Shiny Hunter" message at launch | Turn on the plugin loader, and check the .3gx is the only one in the right title ID folder |
| `No autoshinyhunter.ini found...` | Put the .ini in the game's folder, `/luma/plugins/<TitleID>/`, or in `/luma/plugins/` for every game |
| `autoshinyhunter.ini: line N: ...` | Fix that line as the message says, then restart the game |
| `... is shiny-locked ... Hunt refused.` / `Ultra Beasts ... can't be shiny ... in Sun/Moon` | That encounter can never be shiny. Check `species`. Ultra Beasts can be hunted in Ultra Sun/Ultra Moon |
| `No Pokemon in party slot 1 at ...` | Load your save first. If you did, see [the scanner](../README.md#finding-addresses-with-the-scanner) |
| `Party reads as full...` | An empty slot holds leftover data. Set `slot` to the slot that's empty in-game |
| `Stopped: the gift's TSV is X ...` | Fix `tsv`. In-game gifts carry your TSV; Partner Cap Pikachu carries 1009 |
| `Timed out (1/2) ...` | Occasional timeouts are normal. If every run times out, check the gift lands in your party, or raise `timeout_seconds` |
| `Stopped after repeated timeouts` / `Stopped, no reset` | Runs went nowhere; the message says why. Check your save spot and `species` |
| Your character doesn't walk to a wormhole legendary | The plugin only presses A, and Gen 7 ignores the D-Pad for walking. Hold the Circle Pad with a rubber band (see [Setting up a hunt](../README.md#setting-up-a-hunt)) |
| `Battle mode doesn't know ...'s battle memory yet` | Sun/Moon: find an address with the scanner during a battle and set `battle_address`. X/Y: use gift mode; every legendary there is shiny-locked |
| `Shiny lock is on. L+Up clears it.` | Save your game, then press L + D-Pad Up to hunt again |
| `Input hook doesn't match this version of ...` | Install the game's latest update (Omega Ruby / Alpha Sapphire v1.4, X / Y v1.5), then restart the game |
| `Battery low - hunt stopped.` | Plug the 3DS in, then press L + D-Pad Down to carry on |
| `Egg mode needs this game's party address` | This game or version has no built-in party address. Switch to `mode = gift`, find it with [the scanner](../README.md#finding-addresses-with-the-scanner), set `party_address`, then switch back |
| `... has no SOS battles / chain fishing / DexNav. Use chain = auto.` | `sos` works in Sun, Moon, Ultra Sun and Ultra Moon; `fishing` in X, Y, Omega Ruby and Alpha Sapphire; `dexnav` in Omega Ruby and Alpha Sapphire |
