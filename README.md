# Magic Tiles — EE-203 DSA CEP + Lab Project (C++17 + SFML)

A graphical Magic Tiles–style rhythm game in C++17. Black tiles fall down four
lanes; press the lane key when a tile crosses the blue hit line. Every core
data structure and algorithm is **written from scratch** in
`src/DataStructures.h` (no `std::queue` / `std::stack` / `std::unordered_map` /
`std::map` / `std::sort` in the game logic), and the project also contains the
full CEP benchmark suite, unit tests, automated playtest and report:

- **Report (Word + PDF):** `docs/CEP_Report_EE203.docx` · `docs/CEP_Report_EE203.pdf`
- **Architecture & flow diagrams:** `docs/diagrams/architecture.png`, `docs/diagrams/game_flow.png`
- **Benchmark charts:** `docs/charts/chart_*.png` (9 figures)
- **Raw data:** `docs/benchmarks/benchmark_results.csv` (80 rows) and
  `docs/benchmarks/simulated_players_50000.csv` (50,000 simulated players)
- **Screenshots:** `docs/screenshots/01_menu.png` … `06_gameover.png`
- **Logs:** `docs/logs/playtest_log.txt`, `dsa_tests_log.txt`, `benchmark_log.txt`

## Download (Windows)

**Just want to play?** Download [`MagicTiles-playable-win64.zip`](https://github.com/naeemurrahman-ee/magic-tiles-dsa/releases/latest/download/MagicTiles-playable-win64.zip) (about 3 MB) from the [latest release](https://github.com/naeemurrahman-ee/magic-tiles-dsa/releases/latest), unzip it and run `MagicTiles.exe`. The zip bundles the executable, SFML's `openal32.dll`, the MinGW runtime DLLs (`libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll`), the font and `HOW_TO_PLAY.txt` — no installer, compiler or MSYS2 needed.

## How to play

| Key | Action |
|---|---|
| `D` `F` `J` `K` (or `1`–`4`, or mouse click) | Hit a tile in that lane |
| `U` | Undo the last hit (stack pop) |
| `P` / `Esc` | Pause (in play) |
| `M` | Mute / unmute |
| `R` | Restart (on pause / game-over screens) |
| `Enter` / `Space` | Start game |
| `Backspace` | Delete a character of the player name on the menu |

- Judgement by timing: **PERFECT** 100 pts, **GREAT** 70, **GOOD** 40,
  plus a combo bonus of up to +50.
- A wrong press or a tile falling past the bottom costs one of 3 lives.
- Tiles speed up with every hit. Each lane plays a musical note.
- Type your name on the menu; your best score is saved to
  `leaderboard.txt` and shown on the game-over leaderboard.

## System requirements

| Item | Requirement |
| --- | --- |
| Operating system | Windows 10 or 11, 64-bit (verified on Windows 11 Pro) — or Linux / macOS built from source with CMake and SFML 2.6 |
| Processor | 64-bit x64 CPU (verified on Intel Core i5-8350U @ 1.70 GHz) |
| Memory | 4 GB RAM or more — the game itself uses about 73 MB at the menu |
| Graphics | OpenGL-capable GPU with current drivers (verified on Intel UHD Graphics 620); 480×800 game window |
| Display | At least 480×800; a 1080p or taller display is recommended for the portrait window |
| Audio | An audio output device for the lane notes and music (`M` mutes) |
| Storage | About 16 MB of files (about 25 MB including git history); about 110 MB of build output in the verified MSYS2 build. Allow more space during the first build, when SFML 2.6.1 is downloaded and compiled |
| Internet | Needed once on the first build if SFML 2.6 is not already installed (CMake downloads SFML 2.6.1); not needed to run the game |
| Runtime | No extra install for the Windows build — SFML is linked statically and `openal32.dll` + the font are copied next to the executable |

Verified configuration: Windows 11 Pro 64-bit, Intel Core i5-8350U @ 1.70 GHz, Intel UHD Graphics 620, 1920×1080 display. On this machine the 42 unit assertions pass, the playtest captures the 6 screenshots, and the game uses about 73 MB of RAM at the menu. See [Build & run](#build--run) for the build steps.

## Data structures and algorithms used

| Structure / Algorithm | Where | Why it fits |
|---|---|---|
| **Arrays / 2-D matrix** | Lanes, keys, colours, `PATTERNS` 8×8 lane-index grid, lane flashes | Fixed-size, O(1) index-addressed data |
| **Queue** (linked FIFO) | Upcoming tile lanes (`spawnQueue`) | Tiles spawn in FIFO order; enqueue/dequeue O(1) |
| **Singly linked list** (`TileList`) | Tiles on screen | O(1) tail insert, delete hit/missed tiles by re-linking, one pass per frame |
| **Stack** (linked LIFO) | Hit history (`hitHistory`) | Undo reverses the *most recent* hit first; push/pop O(1) |
| **Hash map** (djb2, chaining, dynamic prime rehash at load > 0.75) | Player name → best score | Average O(1) lookup/update; stays O(1) as the player count grows |
| **Binary search tree** (`ScoreBST`) | Leaderboard | Reverse in-order traversal gives scores sorted best-first |
| **Graph** (adjacency list, BFS + DFS) | Pattern-transition graph (`patternGraph`) | BFS picks the next comfortable pattern (fewest transitions); DFS verifies all 8 patterns are reachable at startup |
| **Insertion Sort + Merge Sort** (adaptive, with BST cross-check) | Leaderboard ranking (`rebuildLeaderboard`) | O(n²) in-place for ≤16 entries, O(n log n) for larger lists |

See **`docs/CEP_Report_EE203.pdf`** for the full CEP report (theory, Big-O
analysis, benchmarks, screenshots, source listings, viva Q&A, AI usage log).
`REPORT.md` is a short lab summary.

## Build & run

You need a C++17 compiler and CMake. SFML is used if already installed;
otherwise CMake downloads and builds SFML 2.6.1 automatically on first build
(internet required once).

**Windows (VS Code + MSYS2 — see `INSTALL_STEPS.md` for the full
step-by-step):**

```bat
cmake --preset vscode-msys2
cmake --build --preset vscode-msys2
cd build
MagicTiles.exe
```

(The preset pins the MSYS2 MINGW64 g++ and Ninja, so VS Code does
not ask you to pick a compiler kit. Note the .exe is directly in
`build\`, not `build\Release\`. The build produces `MagicTiles.exe`,
`dsa_tests.exe` and `dsa_benchmark.exe`.)

**Linux / macOS:**

```bash
cmake -S . -B build
cmake --build build
./build/MagicTiles
```

> Run the game from the project folder (or the build folder) so it finds the
> `assets/` font. The build also copies `assets/` next to the executable.

**Alternative on Linux:** `sudo apt install libsfml-dev`, then the same CMake
commands — the installed SFML will be picked up instead of downloading it.

## Tests, playtest and benchmark

```bat
:: 1) Data-structure unit tests (42 asserts, no SFML needed; also a CMake target)
build\dsa_tests.exe

:: 2) Automated playtest: drives the real game logic and writes the 6 screenshots
cd build
MagicTiles.exe --playtest ..\docs\screenshots
cd ..

:: 3) CEP benchmark: writes benchmark_results.csv + simulated_players_50000.csv
build\dsa_benchmark.exe docs\benchmarks
```

The unit tests can also be compiled standalone:
`g++ -std=c++17 -I src tests/test_dsa.cpp -o test_dsa`.

> `--playtest` temporarily adds "Naeem 2431" to `build\leaderboard.txt` to
> capture the Game Over leaderboard; back up the file first if you want to keep
> your own scores unchanged.

## Benchmark summary (Intel i5-8350U, Windows 11, g++ 16.2.0 `-O3`)

| Experiment | At N = 50,000 | At N = 100 | Extra memory at 50,000 |
|---|---|---|---|
| Insertion Sort (O(n²)) | 4,029 ms | 0.0186 ms | 0 KB |
| Merge Sort (O(n log n)) | 15.12 ms | 0.0297 ms | 1,953 KB |
| ScoreBST build + reverse in-order | 29.22 ms | 0.0535 ms | 6,574 KB |
| Linear Search (1,000 queries) | 63.56 ms | 0.2899 ms | 0 KB |
| Binary Search (1,000 queries) | 0.160 ms | 0.0499 ms | 0 KB |
| HashMap lookup (1,000 queries) | 0.0247 ms | 0.0212 ms | table: 3,435 KB (build) |
| BFS shortest path (grid) | 1.78 ms, path 449 | 0.0024 ms, path 19 | 394 KB |
| DFS tree path (grid) | 1.31 ms, path 24,851 | 0.0077 ms, path 55 | 564 KB |

## Project layout

```
MagicTilesDSA_VSCode/
├── CMakeLists.txt          build file: MagicTiles, dsa_tests, dsa_benchmark
├── CMakePresets.json       vscode-msys2 preset (g++ + Ninja)
├── README.md               this file
├── REPORT.md               short lab report + viva notes
├── INSTALL_STEPS.md        step-by-step Windows setup
├── LICENSE                 MIT license (code and original assets)
├── assets/                 bundled font (DejaVu Sans Bold) + its license file
├── src/
│   ├── DataStructures.h    Queue, Stack, TileList, HashMap (growing),
│   │                       ScoreBST, Graph (BFS/DFS), Insertion/Merge sort
│   └── main.cpp            game window, input, update loop, drawing, audio,
│                           playtest/screenshot harness
├── tests/
│   └── test_dsa.cpp        assertions for every data structure / algorithm
├── benchmarks/
│   └── benchmark.cpp       CEP benchmark + heap tracker (runtime & memory)
└── docs/
    ├── CEP_Report_EE203.docx / .pdf   concise CEP + lab report (20 pages, all figures)
    ├── diagrams/           architecture.png, game_flow.png
    ├── charts/             9 benchmark charts (PNG)
    ├── benchmarks/         benchmark_results.csv, simulated_players_50000.csv
    ├── screenshots/        01_menu.png … 06_gameover.png
    └── logs/               playtest_log.txt, dsa_tests_log.txt, benchmark_log.txt
```

## License

This project (code and original assets) is released under the [MIT License](LICENSE).

The bundled **DejaVu Sans Bold** font (`assets/DejaVuSans-Bold.ttf`) is distributed under the DejaVu Fonts License (based on the Bitstream Vera Fonts License) — see [`assets/DejaVuSans-LICENSE.txt`](assets/DejaVuSans-LICENSE.txt).
