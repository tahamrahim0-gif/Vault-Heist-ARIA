# Galaxy Map - how it works and how to extend it

## Run it
Same as before: `run.bat` (Windows) / `sh build.sh` or `make` (Linux/macOS). It now also links **sfml-audio** (the sounds are generated in code, no audio files).
No audio library? `build.sh` / `run.bat` fall back to a silent build automatically (or `make NOAUDIO=1`).
Menu -> Campaign opens the Galaxy Map. Settings -> "Galaxy map: ON/OFF" switches back to the classic maps. `M` mutes sound.

## What you do on the map
* Mouse hover or arrow keys = focus a galaxy (it brightens, grows, spins faster, shows a tooltip). Click / Enter = select.
* Unlocked galaxy: ~3.6 s zoom-in (warp streaks, flash through the core, planets appear). Click a planet = the existing level briefing + level.
  "< BACK TO GALAXY MAP" (or Esc) plays the same animation backwards.
* If the ship is not at that galaxy it flies there first.
* Locked galaxy: ship flies out, engine sputters, red alarm, "FUEL INSUFFICIENT. Complete the previous Act to refuel your ship.", ship turns round and returns.
* Finishing the last level of an Act: the result screen offers "Fly to next galaxy >": ship flight (flame + trail, curved path, camera shake, warp), arrival glow, then the zoom-in.
* Space or Esc skips any cinematic (the speed ramps up smoothly, no hard cut).
* The FUEL gauge = how much of each Act is cleared. When it is full the next galaxy unlocks with a green "FUEL RECHARGED" effect + chime.

## Files
| file | what |
|---|---|
| `galaxy.hpp` | all the PICTURES: galaxy shapes (spiral / nebula / ring / pinwheel / globular / barred), backdrop (3 parallax star layers, nebulae, shooting stars, warp streaks), planets with rings, padlock + static noise, the spaceship + engine trail |
| `galaxy_flow.hpp` | the GAME FLOW: layout, state machine (map / enter / planets / exit / travel / denied), input, HUD, fuel gauge, tooltips, unlock effect, save/load of the map state |
| `sfml_fx.hpp` | batched sprite renderer (one draw call for thousands of glowing particles) + procedural textures |
| `sfml_audio.hpp` | synthesised music + sound effects (whoosh, warp, engine hum, alarm, chime ...) |
| `sfml_backend.hpp` | (changed) UP/DOWN/M keys, full-window drawing (`BeginFullView`, `ViewBounds`) |
| `main.cpp`, `briefing.hpp` | (small changes) hooks - see `CHANGES_main_cpp.diff` |

Save file: two new lines are appended to `save.txt` (`galaxy <on> <shipAt> <unlockedMask> <sound>` and `best ...` = best score per level). Old saves load fine.

## Adding a new Act / galaxy
1. Add the levels as usual (`levels/a5_l1.json` ... and list them in `levels/index.txt`) with `"act": 5`. The map counts the Acts itself (up to 12) and lays them out on the one screen - nothing else is needed for it to appear, locked until Act 4's last level is cleared.
2. Optional, to give it its own look and text: edit the table in `styleFor()` in `galaxy.hpp`. Row 5 is already prepared (green barred spiral), rows 6-8 too; fill in `name`, `topic` and `blurb` (the three strings) and change colours / shape (`K_SPIRAL, K_NEBULA, K_RING, K_PINWHEEL, K_GLOBULAR, K_BARRED`) as you like. Acts after 8 get a generated colour automatically.
3. Nothing to change for planets: each level of the Act becomes a planet (look is derived from act + level number).

## Tuning
Particle counts (`NSTAR`, `NDUST`, `NMOTE`) and cinematic lengths (`dur` in `startEnter` / `startExit` / `startTravel` / `startDenied`) are constants at the top of `galaxy.hpp` / `galaxy_flow.hpp`.
Developer tools: `./vaultheist --shot gx_map out.png`, `gx_enter_50`, `gx_travel_50`, `gx_denied_45`, `gx_planets2`, `gx_flowtest` (automated click-through self-test), `gx_perf`; `--dump-audio folder` writes every generated sound as .wav; `VH_WIN=1920x1080` tries another window size.

## Known limits
* The Galaxy Map is SFML only. A raylib build (`-DUSE_RAYLIB`) keeps the classic maps.
* Tested with SFML 2.6.1 and SFML 3.0.0 (the version MSYS2 installs now).
