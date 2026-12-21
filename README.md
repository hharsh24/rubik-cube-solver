# Rubik's Cube Solver

[![CI](https://github.com/hharsh24/rubik-cube-solver/actions/workflows/ci.yml/badge.svg)](https://github.com/hharsh24/rubik-cube-solver/actions/workflows/ci.yml)
[![Live demo](https://img.shields.io/badge/live%20demo-open-brightgreen)](https://hharsh24.github.io/rubik-cube-solver/)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue)
![License](https://img.shields.io/badge/license-MIT-lightgrey)

A Rubik's Cube solver written from scratch in **C++17**. It uses **Kociemba's two-phase algorithm**
(IDA\* search guided by pattern-database heuristics) and solves any of the
43,252,003,274,489,856,000 reachable cubes in **about 20 moves, in well under a second**.

It ships as a command-line tool **and** as a web app: the same C++ is compiled to WebAssembly, so you can
scramble, paint your own cube, solve it and step through the answer right in the browser.

### ▶ [Try it live: hharsh24.github.io/rubik-cube-solver](https://hharsh24.github.io/rubik-cube-solver/)

[![The web demo mid-solution: a 3D cube, the flat net, and the 19-move solution split into phase 1 and phase 2](docs/demo.jpg)](https://hharsh24.github.io/rubik-cube-solver/)

---

## What it does

- **Solves any legal cube** from a scramble (`R U R' U' F2 …`) or from the 54 stickers you read off a real cube.
- **Rejects impossible cubes** with a clear reason (one twisted corner, two swapped pieces, wrong colour counts …) instead of searching forever.
- **Tunable speed vs. quality:** first solution in ~6 ms (avg. 23 moves), or keep polishing for a shorter one (avg. 20 moves in 200 ms).
- **Web demo** with a draggable 3D cube, step-by-step playback, and a "paint a real cube" mode.
- **Heavily tested:** ~128,000 assertions covering the group theory, every coordinate and move table, the heuristics, and the solver itself, run on Linux, Windows and macOS in CI.

## Quick start

You need a C++17 compiler and CMake 3.16+.

```bash
git clone https://github.com/hharsh24/rubik-cube-solver.git
cd rubik-cube-solver
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure     # run the tests
```

The executable is `build/rubik` (`build\rubik.exe` with MinGW/Ninja, `build\Release\rubik.exe` with Visual Studio).

**Using CLion:** `File → Open…` and choose the project folder. CLion detects `CMakeLists.txt` on its own.
Pick the `rubik_cli` target to run the solver (add arguments under *Run → Edit Configurations → Program arguments*, e.g. `solve "R U R' U'"`) or `rubik_tests` to run the test suite.
Use a **Release** CMake profile for realistic speed; Debug works but is several times slower.

## Using the command line

```text
rubik solve <cube> [--timeout MS] [--target N] [--plain]
rubik random [--seed N]
rubik show <cube>
rubik bench [N] [--timeout MS] [--target N] [--seed N]
```

`<cube>` is either a scramble such as `"R U R' U'"` or 54 stickers in the order U R F D L B
(each face read row by row as seen from outside, white on top and green in front).

```console
$ rubik solve "R U R' U R U2 R'"
          F  U  U
          U  U  U
          R  U  B
 U  B  B  U  F  L  U  L  L  F  R  R
 L  L  L  F  F  F  R  R  R  B  B  B
 L  L  L  F  F  F  R  R  R  B  B  B
          D  D  D
          D  D  D
          D  D  D

Solution (7 moves, phase 1: 7, phase 2: 0, 0.19 ms):
  R U2 R' U' R U' R'
```

```console
$ rubik solve "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB"
Already solved.

$ rubik solve "R X2"
error: unknown move 'X2' (use U R F D L B with optional 2 or ')
```

Colours are printed with ANSI backgrounds; pass `--plain` to turn them off.

## Performance

Measured on 200 uniformly random cubes (native build, single thread, a normal laptop; your numbers will differ).
`--timeout` is how long the solver keeps looking for a shorter solution *after* it has found its first one.

| Setting | Average length | Longest | Average time |
|---|---|---|---|
| `--timeout 0` (first solution only) | 23.0 moves | 25 | 6.5 ms |
| `--timeout 50` | 20.6 moves | 25 | 50 ms |
| `--timeout 200` (default) | 20.1 moves | 22 | 200 ms |
| `--timeout 1000` | 19.9 moves | 22 | 387 ms (the search often finishes early) |

One-time start-up: building the lookup tables takes ≈ 0.4 s and ≈ 10 MB of RAM.
For reference, the true worst case for *any* cube is 20 moves ("God's number"), so this solver is typically within a move or two of optimal but does **not** guarantee optimality (it finds the superflip, a famously hard position, in 21).

## How it works (the short version)

1. **State.** The cube is just two permutations and two orientation vectors: which of the 8 corners / 12 edges sits where, and how each is twisted or flipped. Moves are elements of the same group, so applying a move is a multiplication.
2. **Coordinates.** Small integers describe parts of the state, e.g. *corner twist* (0..2186), *edge flip* (0..2047), *where the 4 middle-layer edges are* (0..494), and Lehmer-coded permutations (up to 8! = 40320).
3. **Move tables.** For every coordinate and every move, the resulting coordinate is precomputed, so a move in the search is one array lookup.
4. **Pruning tables (pattern databases).** A breadth-first search from the solved state records the exact distance for pairs of coordinates. This is an *admissible heuristic* for IDA\*.
5. **Two phases.** *Phase 1* finds moves that bring the cube into the subgroup ⟨U, D, R2, L2, F2, B2⟩ (all orientations correct, middle-layer edges in the middle layer). *Phase 2* solves the cube using only those moves. Both are IDA\* searches; the solver keeps looking for shorter total solutions until a time budget runs out.

The full write-up, with the maths (group theory, counting, parity, the combinatorial number system) and the design decisions, is in **[docs/ALGORITHM.md](docs/ALGORITHM.md)**.

## Project structure

```
include/rubik/   public headers
  cubie.hpp        cube group element, moves, facelet conversion, legality checks
  coord.hpp        coordinates, move tables, pruning tables
  solver.hpp       the two-phase search
  c_api.h          tiny C interface used by the browser build
src/             implementation + main.cpp (command-line tool)
tests/           dependency-free test runner (CTest)
web/             the browser front end (HTML / CSS / JS, no framework)
docs/            algorithm write-up
.github/         CI: build + test on 3 OSes; build WebAssembly + deploy to GitHub Pages
```

## Building the WebAssembly version yourself

CI does this on every push to `main` (see [`.github/workflows/pages.yml`](.github/workflows/pages.yml)). To do it locally with the
[Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) activated:

```bash
mkdir -p dist
em++ -O3 -std=c++17 -fexceptions -Iinclude src/cubie.cpp src/coord.cpp src/solver.cpp src/c_api.cpp \
  -sMODULARIZE=1 -sEXPORT_NAME=createRubik -sENVIRONMENT=web,node \
  -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 \
  -sEXPORTED_FUNCTIONS=_rubik_init,_rubik_solve,_rubik_apply,_rubik_random \
  -sEXPORTED_RUNTIME_METHODS=cwrap -o dist/rubik.js
cp web/index.html web/style.css web/app.js dist/
node web/smoke-test.cjs dist/rubik.js        # optional sanity check
python -m http.server -d dist 8000           # then open http://localhost:8000
```

## Concepts this project exercises

Group theory & permutations · parity and invariants · combinatorics (factorial number system, combinatorial number system) ·
BFS · IDA\* · admissible heuristics & pattern databases · space/time trade-offs (precomputation vs. memory) ·
search-space pruning · fast exponentiation · C++17 · CMake · unit testing · CI/CD · WebAssembly.

## Credits and honesty note

The two-phase algorithm is Herbert Kociemba's; the cube-notation and coordinate conventions follow his published descriptions
so that results can be cross-checked against other solvers. This repository is an independent implementation written for learning, with all code in `src/` and `include/` written from scratch.

## License

[MIT](LICENSE)
