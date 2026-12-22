# Vault Heist · The Living Vault

Break into a vault by following a tree traversal, repairing an AVL imbalance or rebuilding a max heap. This C++17 and SFML game turns four data structure topics into a 20-mission campaign. ARIA, a holographic guide, offers hints as you play.

![ARIA introducing a tree traversal puzzle](docs/screenshots/ariaintro0_60.jpg)

[Download source and assets](https://github.com/tahamrahim0-gif/Vault-Heist-ARIA/archive/refs/heads/main.zip) · [Project report](docs/Project-Report.docx) · [Level guide](LEVELS_GUIDE.md) · [Galaxy map guide](GALAXY_GUIDE.md)

## Screenshots

| Main menu | Galaxy map |
| --- | --- |
| ![Vault Heist main menu](docs/screenshots/menu.jpg) | ![Selecting a campaign galaxy](docs/screenshots/gx_map.jpg) |
| **AVL rotations** | **Max heap** |
| ![Choosing a rotation to repair an AVL tree](docs/screenshots/level11.jpg) | ![Heap puzzle in the fourth act](docs/screenshots/level16.jpg) |

Captured on Linux with the compiled game's built-in screenshot scenarios. These scenarios open specific game states directly.

## Play

Choose **Campaign** and enter the first galaxy. Each act contains five missions. Select a planet to open its briefing. Press **H** for an ARIA hint or **F** to fit the tree on screen. Sandbox and Endless modes are also available.

## Build and run

Use a C++17 compiler and **SFML 2.6.1**. Extract the entire project and keep all eight files in `packs/` together. The build scripts extract the original 254 assets into `assets/` automatically.

**Windows** — Install MinGW-w64 and a matching SFML 2.6.1 SDK. Put the SDK in a folder named `SFML` beside `run.bat` or set `SFML_DIR` to the SDK folder. Double-click `run.bat`. The launcher uses Windows tar and builds from source.

**Linux** — Install g++, Make, tar and the SFML 2.x development libraries. Run these commands in the project directory.

```sh
make
./vaultheist
```

Use `make NOAUDIO=1` for a fresh silent build. Run the game from the repository root so it can find the level files. Progress and leaderboard files stay local.

## Tests and benchmarks

Run `make test` to check the model without a graphics library. [All 103 checks passed](test_report.txt) on Linux. Run `make benchmark` to regenerate the [benchmark results](bench_results.txt).

## Files

| File | What it is |
|---|---|
| `DS.hpp` | **All data structures** (no GUI), each marked with BEGIN/END comments: `IntArray`/`NodeArray`/`StrArray`/`EventArray` dynamic arrays, `EventLog`, `TreeNode`/`AVLNode`, `BinaryTree`, `BST`, `AVLTree`, `MaxHeap`, `SnapshotStack` |
| `vault.hpp` | Model helpers (no GUI): `Rng`, `Validator`; includes `DS.hpp` |
| `aria.hpp` | **ARIA**, the tactical hologram assistant (portrait, speech bubble, tip queue, Assist option, alarm / idle watchers) |
| `gfx.hpp`, `levels.hpp`, `main.cpp` | Presentation + game: layout, renderer, animation controller, 20 campaign levels, sandbox, endless mode, save/load |
| `notebook.hpp`, `briefing.hpp` | **Notebook briefing**: pencil toolkit + procedural desk/paper textures, and the level briefing screen drawn as a hand-written engineer's notebook |
| `assets/hand.ttf`, `assets/mono.ttf` | Handwriting font (Patrick Hand, SIL OFL) and monospace font (DejaVu Sans Mono) used by the notebook. Optional: without them the UI font is used |
| `sfml_backend.hpp` | The ~40 drawing/input calls the game needs, implemented on SFML |
| `levels/*.json`, `levels/index.txt` | Level data files (see `LEVELS_GUIDE.md`) |
| `tests.cpp` | Unit tests for the model (spec 9.1), 103 checks |
| `bench.cpp` | Benchmarks (spec section 10), no GUI, event recording off |
| `assets/font.ttf` | UI font (DejaVu Sans, free licence). Optional: the game also tries Windows/macOS system fonts |

## Game controls

| Input | Action |
|---|---|
| Left click | Select a room / answer a question / press a button |
| Drag a room token onto a slot | Reconstruction levels (Act 1, level 2) |
| Mouse wheel | Zoom (about the cursor) |
| Right or middle drag, or drag the background | Pan |
| `F` | Fit the tree to the screen |
| `Space` | Play / pause the animation |
| `Left` / `Right` | Step the animation back / forward one event (scrubber bar also works) |
| `Z` | Undo |
| `H` | Hint, spoken by ARIA in her speech bubble when Assist is on (caps the level at 2 stars). Press again for a deeper hint |
| `A` | Turn ARIA Assist on / off (also the chip under her, or Settings) |
| Digits, `Backspace`, `Enter` | Type an answer (heights, diameter, counts) |
| `Tab` | Slide the right-hand Mission / Traversal panel and Event Log out or back in (or click the tab on its edge) |
| `Esc` | Back to menu |

Heap levels: click two cells (in the array **or** the tree) to swap them. A swap is only valid between a parent and one of its
children. Buttons: Extract Max, Build Max Heap, Heapify, Heap Sort (the automatic ones are disabled on the hard levels).

## Rules in short

* Entering a room, or comparing against its key, costs 1 alarm step. Alarm capacity = `ceil(1.5 x optimal) + 2`; a full meter fails the level.
* Penalties: wrong traversal click +1 alarm; wrong rotation +2 alarm and -50 points; hint caps stars at 2; wrong comparison / invalid swap in Act 4 +1 alarm.
* Score = `1000 - 10 x alarm - penalties + bonuses`, floored at 0. Stars: 3 = at most optimal, no penalties; 2 = at most 1.25 x optimal and at most 1 penalty; 1 = finished; 0 = alarm full.
* Optimal steps are computed by the model, never typed by hand.
* Main menu: Campaign (4 acts, 20 levels), Endless (survival, AVL kept valid under a stream of inserts/deletes), Sandbox (every operation on Binary / BST / AVL / Max Heap), Leaderboard, Settings.

## Architecture

```
Input -> Level logic -> Model operation (vault.hpp) -> EventLog -> Animation controller -> Renderer
```
The model knows nothing about the GUI. Every operation returns a list of events (VISIT, COMPARE, INSERT, UNLINK, SWAP_VALUE, ROTATE,
UPDATE_HEIGHT/SIZE, BALANCE_ALERT, HIGHLIGHT_SUBTREE, HEAP_BUILD, HEAP_SWAP, HEAPIFY_START/DONE, EXTRACT_MAX, MARK_SORTED,
HEAP_SIZE_CHANGE, HEAP_SORT_COMPLETE, DONE) that the GUI plays back. Each event stores the data needed to undo it.
Undo uses snapshots (serialisation before each action); replay re-runs the stored event log.

Conventions: height counts **nodes** (leaf = 1, empty = 0); diameter counts **edges**; BST rejects duplicates.
Save format: trees as preorder with `#` for null (`50 30 # # 70 60 # # #`), heaps as `<size> <active> v0 v1 ...`;
AVL height/size are recomputed on load and the validator runs before a loaded game starts.

## Menu video background
The main menu plays `assets/menu/f0001.jpg ... f0240.jpg` (frames of menu.mp4, 24 fps, played forward then backward) behind the menu.
To use another video: `ffmpeg -i menu.mp4 -vf "fps=24,scale=1280:-2" -q:v 4 assets/menu/f%04d.jpg` (delete the old frames first).
If `assets/menu` is missing, the menu falls back to the animated circuit backdrop.

## Dev mode
Main menu -> **Dev mode** -> type the password `!1234` -> Enter. Every act and level is unlocked and the **Dev screen** lists all 20 levels (click one to open its briefing). A red `DEV MODE` badge shows on every screen. Nothing is written to `save.txt`; use *Turn dev mode off* on the Dev screen (or restart) to lock again. The password is the constant `DEV_PASSWORD` at the top of `main.cpp`.


## Galaxy Map (new)
The campaign now starts on a cinematic Galaxy Map: each Act is a galaxy, you travel by spaceship, planets are the levels. Details, controls and how to add an Act: see **GALAXY_GUIDE.md**. Switch it off in Settings to get the classic maps back. Build now links `-lsfml-audio` (falls back to a silent build if it is missing).


## ARIA - Assist and hints
ARIA (the tactical hologram from Orbit Defender) lives bottom-left of every campaign level and talks in a speech bubble. Switch her with **Assist** (chip under her, key `A`, or Settings -> ARIA ASSIST).

**Assist ON** (default)
* First time you play a level type she tells the whole how-to, one step per bubble (taken from the level's `goal`, `steps` and `tip`); later levels get just the mission line. The very first level also teaches zoom, pan, fit, undo and the alarm / Par / stars.
* She reads the game's feedback out loud: penalties (she looks angry, orange bubble), confirmations (she looks happy, pink bubble).
* Free warnings: alarm at 50 % and 80 %, past Par (3 stars gone), past 1.25 x Par (2 stars gone), and a nudge after 30 s without progress.
* **Hint (button or `H`)** is shown in her gold bubble and still caps the level at 2 stars. Each press goes deeper: 1st = the level's hint, 2nd = the key idea, then the how-to steps one by one starting at the current phase. Heap levels still highlight the swap on the board.
* Click her portrait to skip a message (the bubble itself is click-through, so rooms under it stay clickable). Settings -> *Replay ARIA's how-to* tells the level-type walkthroughs again.

**Assist OFF**: the game behaves exactly as before (feedback line + hint in the message bar).

The text comes from the level JSON, so new levels get ARIA's walkthrough and deeper hints for free by filling in `goal`, `steps`, `tip` and `hint`. The choice is saved in `save.txt` (`assist`, `ariaseen`).
