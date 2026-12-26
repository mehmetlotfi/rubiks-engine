# rubiks-engine

[برای دیدن توضیحات به زبان فارسی اینجا را کلیک کنید](README-fa.md)


A Rubik's cube **solving engine** written in C. It has no window and draws nothing: it is a small server that takes a cube over HTTP, finds a short solution, and sends it back as JSON. Any client can integrate with this engine — such as a graphical viewer (for example, you can build a viewer like [rubiks-viewer](https://github.com/mehmetlotfi/rubiks-viewer) that uses this engine), a robot that turns a real cube, a web page, a Python script, or `curl`.

* **Four thinking levels, far apart** — higher level = more time, fewer moves: about 190, 130, 75, and 17.7 moves. Level 1 is the layer-by-layer beginner method, level 4 finds the **provably shortest** solution whenever it can finish in the time you allow, and levels 2 and 3 blend the two.
* **Always minimal for short scrambles at level 4.** A cube that is 2 moves from solved is solved in 2 moves at level 4 (the exhaustive probe is exact up to 9 scramble moves; the full search goes much further).
* **Any way of receiving the answer:** the whole solution at once, *n* moves at a time, or one move at a time; stateful (the engine remembers) or stateless (the client asks again with the cube it has now).
* **Multi-threaded and multi-process:** a pool of HTTP workers and a separate pool of solver threads; many clients at once, a slow search never blocks the others. One solve can use **all cores**: the two-phase search runs on several "views" of the cube at once, and the optimal search spreads its work over threads **and worker processes**.
* **Listens on every network interface** (IPv4 and IPv6), port **5050** by default, and prints the URLs at start-up. Only the API; no graphical interface.
* Plain C11 + POSIX. No libraries beyond libc and pthreads. Builds on Linux, FreeBSD, OpenBSD, NetBSD.

The same text is built into the program: `rubiks-engine --help` (or `-h`) shows this whole manual — usage, algorithms and the complete API — in English.
A Persian version of the document is available in [README-fa.md](README-fa.md).

---

## Getting the Source, Prerequisites, Building, and Usage

### Prerequisites

* A C11 compiler (`gcc` or `clang`)
* POSIX environment (Linux, FreeBSD, OpenBSD, or NetBSD) with `pthreads` and standard `libc`
* `make` and `git`


### Cloning the Repository

```sh
git clone https://github.com/mehmetlotfi/rubiks-engine.git
cd rubiks-engine/
```

### Compiling

```sh
./configure          # checks the requirements (a Makefile is also supplied)
make                 # builds ./rubiks-engine (object files go to build/)
```

| command | what it does |
|---|---|
| `./configure` | checks for a C compiler and make (and that the compiler can build C11 + threads + sockets) and writes the `Makefile` for this machine. If something is missing it prints the **install command for your package manager** (apt, dnf, yum, zypper, pacman, apk, xbps, emerge, pkg on FreeBSD, pkg_add on OpenBSD/NetBSD, pkgin, Termux, brew) and writes **no** Makefile. `--prefix=DIR` and `--debug` are accepted. |
| `make` | builds `./rubiks-engine`. Only files that changed (or that include a changed header) are recompiled. |
| `make clean` | removes `build/` and the binary. |
| `make install` | copies the binary to `$(PREFIX)/bin` (default `/usr/local`). |

The `Makefile` works with GNU make and the BSD makes. The template lives inside `configure`, so running `./configure` again regenerates it for another machine.

### Basic Usage

Start the server (listens on port 5050 on all network interfaces by default):

```sh
./rubiks-engine
```

Common command-line options:

```sh
./rubiks-engine -p 5051                 # listen on a custom port
./rubiks-engine -b 127.0.0.1            # bind to localhost only
./rubiks-engine --no-tables             # start without loading/building pattern databases
./rubiks-engine --help                  # view the built-in manual
./rubiks-engine --version               # print the program version
```

Quick API test from another terminal:

```sh
curl 'http://localhost:5050/v1/solve?scramble=R+U&level=4'
```

The answer (shortened here; the full real answers are in chapter 5):

```json
{"id":"…","status":"done","level":4,"length":2,"solution":"U' R'","moves":["U'","R'"],
 "optimal":true,"lower_bound":2,"algorithm":"ida-star-probe", …}
```

### Pattern databases (level 4)

Level 4 uses three tables (approx. 87 MB in memory, see 4.6). The first start builds them in the background (about **45 seconds** on a slow core) and stores them in `~/.cache/rubiks-engine/` (change with `-c DIR`); afterwards loading takes about a second. Levels 1–3 never need them and are available immediately. `rubiks-engine --build-tables` builds them and exits (handy at install time); `--no-tables` disables them; `--lazy-tables` builds on the first level-4 request.

---

**Contents:** [Getting Started](#getting-the-source-prerequisites-building-and-usage) · [1. Command line](#1-command-line) · [2. Concepts](#2-concepts) · [3. The algorithms, exactly](#3-the-algorithms-exactly) · [4. HTTP API reference](#4-http-api-reference-v1) · [5. Recipes](#5-recipes) · [6. Source layout](#6-source-layout) · [7. Troubleshooting](#7-troubleshooting) · [Supporting the Project](#supporting-the-project)

---

## 1. Command line

```text
rubiks-engine [options]
```

Every option has a short and a long form. All options are optional: the program needs no arguments and starts a server on every interface, port 5050.

| short | long | meaning | default |
|---|---|---|---|
| `-p PORT` | `--port` | TCP port | 5050 |
| `-b ADDR` | `--bind` | address to listen on (`127.0.0.1`, `::1`, a LAN address…) | all interfaces |
| `-l N` | `--default-level` | level used when a request names none (1–4) | 2 |
| `-t N` | `--threads` | HTTP worker threads | 16 |
| `-s N` | `--solvers` | solves running at the same time | number of CPUs |
| `-S N` | `--search-threads` | threads one search may use (two-phase teams and the level-4 search) | number of CPUs |
| `-P N` | `--processes` | worker processes of one level-4 search (`0` automatic: one per 4 threads from 8 threads up; `1` threads only) | 0 |
| `-m SEC` | `--max-time` | largest `time_limit_ms` a client may ask for, in seconds | 600 |
| `-c DIR` | `--cache-dir` | where the pattern databases are stored | `~/.cache/rubiks-engine` |
| `-n` | `--no-tables` | never load the pattern databases (saves approx. 90 MB; level 4 is then unavailable) | |
| `-z` | `--lazy-tables` | load/build them on the first level-4 request instead of at start-up | |
| `-B` | `--build-tables` | build the databases, store them, exit | |
| `-q` | `--quiet` | do not log requests | |
| `-V` | `--version` | print the version | |
| `-h` | `--help` | print this manual (through `less` when it is installed) | |

**Examples**

```sh
rubiks-engine                           # all interfaces, port 5050
rubiks-engine -p 8000                   # all interfaces, port 8000
rubiks-engine -b 127.0.0.1 -p 5050      # this computer only
rubiks-engine -b ::1                    # IPv6 loopback only
rubiks-engine -l 3 -q                   # default level "deep", no request log
rubiks-engine -S 8 -s 2 -m 120          # 8 threads per search, 2 solves at once, max 120 s
rubiks-engine -S 16 -P 4                # 16 threads as 4 worker processes x 4 threads
rubiks-engine -c /var/cache/rubiks      # keep the 87 MB tables elsewhere
rubiks-engine --build-tables            # build the tables now (approx. 45 s), then exit
rubiks-engine -n                        # no tables, no level 4, 90 MB less memory
rubiks-engine --version                 # rubiks-engine 3.3.0
rubiks-engine --help | less             # this manual
```

At start-up the engine prints the URLs it listens on (one per network interface):

```text
rubiks-engine 3.3.0 listening (API v1). Give one of these addresses to a client:
  http://127.0.0.1:5050/
  http://192.168.1.10:5050/
Default level 2, 16 HTTP threads, 8 solvers. Pattern databases: loading in the background.
Press Ctrl+C to stop.
```

`Ctrl+C` (SIGINT) or SIGTERM stops the server safely: searches are cancelled, requests in flight get an answer, threads are joined, all memory is freed.
**Exit status:** 0 normal, 1 bad command line, 2 could not start (for example the port is in use).

---

## 2. Concepts

### 2.1 The cube format

A cube is a string of **54 characters**: six faces × nine stickers, faces in the order **U R F D L B**, each face read row by row as seen from outside:

```text
              U1 U2 U3
              U4 U5 U6                 index   0..8   U
              U7 U8 U9                        9..17   R
     L1 L2 L3 F1 F2 F3 R1 R2 R3 B1 B2 B3     18..26   F
     L4 L5 L6 F4 F5 F6 R4 R5 R6 B4 B5 B6     27..35   D
     L7 L8 L9 F7 F8 F9 R7 R8 R9 B7 B8 B9     36..44   L
              D1 D2 D3                        45..53   B
              D4 D5 D6
              D7 D8 D9
```

The solved cube is `UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB`.

You may use **any six distinct characters** (for example `WWWWWWWWW RRR…` for a white/red/green/yellow/orange/blue cube): the *centre* sticker of each face (index 4, 13, 22, 31, 40, 49) says which colour belongs to which face. Spaces and newlines are ignored, case does not matter. Answers always use the letters `U R F D L B`.

### 2.2 Moves

Standard notation: `U R F D L B` = clockwise quarter turn of that face seen from outside, `'` = counter-clockwise, `2` = half turn (`R`, `R'`, `R2`). `R3` means `R'`. Solutions are counted in the **half-turn metric (HTM)**: a half turn is one move. No cube needs more than 20.

### 2.3 Thinking levels

`level` is 1–4 (or `fast`, `balanced`, `deep`, `optimal`). The four levels are deliberately far apart: each one buys a clearly shorter answer with clearly more effort. Level 1 is a method any beginner can follow, level 4 is the best a computer can do, and levels 2 and 3 are blends of the two.

| level | what runs | default time | typical length¹ | guarantee |
|---|---|---|---|---|
| **1 fast** | the **layer-by-layer** (beginner) method: 7 small steps, no tables, one thread — exactly the algorithm of the program `rubiks-solver` | approx. 0.15 s (at most about 1 s) | approx. 190 moves (120–270) | none: long, but always valid |
| **2 balanced** | the **first part of the level-1 solution**, then **two-phase** finishes the cube; the cut point is chosen so that the length lies **1/3** of the way from level 1 down to the shortest | approx. 0.2 s | approx. 130 moves (100–160) | never longer than level 1 |
| **3 deep** | the same blend, **2/3** of the way | approx. 0.2 s | approx. 75 moves (60–90) | never longer than level 1 |
| **4 optimal** | shallow probe, a time-boxed two-phase search (<= 15 % of the time) for an upper bound, then **parallel IDA\*** with pattern databases on all threads and worker processes | <= 60 s | shortest possible (17.7 on average, never more than 20) | **provably shortest whenever the search finishes** (`"optimal": true`) |

¹ Averages over random cubes, measured on **one** slow CPU core in the development sandbox (level 1: 190 moves in 0.15 s; level 2: 132 in 0.17 s; level 3: 75 in 0.17 s). Levels 1–3 need no tables and are available at once. The shares (1/3 and 2/3), the probe depths and the time budgets are in `defaults.h`. Random cubes have an optimal length of about 17.7 on average.

What "level 4" really promises: The search first obtains a good solution (an *upper bound*, usually 18–19 moves), then proves that nothing shorter exists by exhaustive IDA\* search. How deep this proof reaches depends on your CPU and the time limit. Measured on one slow core: scrambles of up to 12 moves finish in a few milliseconds to 20 ms, 13–14 moves in 0.2–0.4 s, 15 moves in about a minute. A uniformly random cube (optimal 17–18) usually does **not** finish in a minute on one core: it needs minutes on one core, much less on many (the work is split almost perfectly between threads and processes). When the time limit hits, level 4 returns the best solution it has with `"optimal": false` and `"lower_bound": L`, which means *no solution shorter than L exists* (that part is proven). More cores (`-S`, `-P`) and a larger `time_limit_ms` push the reach further. The answer is never worse than a two-phase solution.

### 2.4 Receiving the solution

All the ways to receive the answer (all at once, *n* at a time, one by one, stateful or stateless, background with live progress) are described with examples in 4.10; the endpoints are in 4.8 and 4.11–4.15.

---

## 3. The algorithms, exactly

This chapter says precisely what the engine does, in the order it does it. Every answer is computed by exhaustive, admissible-heuristic tree search over the cube group.

```text
 client ──HTTP──> http_server ──> api (routes) ──> jobs ──> solver pool
                  (worker pool)                              │
                                       solve.c: levels  <────┘
          0. identity -> 1. shallow probe -> 2. layer-by-layer (levels 1–3) + blend (2, 3),
                                                 or two-phase -> 3. IDA* + pattern databases (level 4)
```

### 3.1 Cube model

* **Cubie level.** A cube is 8 corners (each: which corner sits in the slot, twist 0/1/2) and 12 edges (which edge, flip 0/1). The 18 moves `U U2 U' R R2 R' F F2 F' D D2 D' L L2 L' B B2 B'` are permutations of these slots. The 18 move tables were checked against an independent 3-D rotation of the 54 stickers.
* **Facelet level.** The 54-character string of the API is converted to cubies and back. During conversion the cube is **validated**: six distinct centre colours, nine stickers per colour, every corner and edge must be a real piece, no piece may appear twice, and the three invariants of a reachable cube must hold — total corner twist = 0 (mod 3), total edge flip = 0 (mod 2), and corner permutation parity = edge permutation parity. Each violation has its own error code (`bad_length`, `bad_centers`, `bad_counts`, `bad_piece`, `duplicate_piece`, `twisted_corner`, `flipped_edge`, `parity`), so a client can tell a robot-vision mistake from an impossible cube.
* **Metric.** Half-turn metric (HTM): `R2` is **one** move. Every solution reported has been re-applied to the start cube and checked to reach the solved state.

### 3.2 Coordinates, move tables and pruning tables

A search over cubies would be slow, so the cube is projected onto small integers ("coordinates"). Every move then becomes **one array lookup** per coordinate.

| coordinate | meaning | values |
|---|---|---|
| `twist` | orientation of the 8 corners (7 are free) | 3^7 = 2,187 |
| `flip` | orientation of the 12 edges (11 are free) | 2^11 = 2,048 |
| `slice` | which 4 of the 12 edge slots hold the four middle-layer ("UD-slice") edges FR FL BL BR | C(12,4) = 495 |
| `cperm` | permutation of the 8 corners (Lehmer code) | 8! = 40,320 |
| `ep8` | permutation of the 8 edges outside the middle layer (phase 2 only) | 8! = 40,320 |
| `sperm` | permutation of the 4 middle-layer edges inside their layer (phase 2 only) | 4! = 24 |

**Pruning tables** are distance tables over pairs of coordinates, built once at start-up (approx. 0.3 s) by **breadth-first search** from the goal. An entry holds the *exact* number of moves needed to solve just that part of the cube:

| table | size | used in |
|---|---|---|
| (`twist`, `slice`) | 2,187 × 495 = 1,082,565 | phase 1 |
| (`flip`, `slice`) | 2,048 × 495 = 1,013,760 | phase 1 |
| (`cperm`, `sperm`) | 40,320 × 24 = 967,680 | phase 2 |
| (`ep8`, `sperm`) | 40,320 × 24 = 967,680 | phase 2 |

Because each entry is an exact distance in a *simpler* puzzle, it can never be larger than the true distance: the heuristic is **admissible**. The search uses the **maximum** of the tables that apply.

### 3.3 Move ordering rules in every search

A move may not follow another move of the **same face** (`R R2` is `R'`), and of two opposite faces only one order is searched (`U D` but never `D U`, because they commute). This removes all redundant sequences without losing any solution.

### 3.4 Level pipeline (`solve.c`)

For every request the engine runs these stages and stops at the first that proves its result:

0. **Identity.** Already solved -> length 0, `algorithm: "identity"`.
1. **Shallow probe** (levels 2–4; level 1 has none). Exhaustive **IDA\*** (iterative-deepening A\*) from depth 0 upward, limited to a depth and a few milliseconds:

   | level | probe depth | probe time cap |
   |---|---|---|
   | 1 | — | — |
   | 2 | 6 | 40 ms |
   | 3 | 7 | 80 ms |
   | 4 | 9 | 600 ms |

   The heuristic here is the phase-1 distance (distance to the subgroup H, which never exceeds the distance to solved). The first depth at which a solution appears is the shortest possible. At level 4 a cube scrambled with <= 9 moves is returned **provably optimal**, usually in under a millisecond (`algorithm: "ida-star-probe"`). At levels 2 and 3 the probe does not answer: it only tells the blend what "the shortest" is for this cube.
2. **Levels 1–3: the layer-by-layer method** (described below), and for levels 2 and 3 the **blend** of it with two-phase.
3. **Level 4: two-phase algorithm** (Herbert Kociemba's method). Described next.
4. **Optimal search** (level 4 only): IDA\* with pattern databases. Described in 3.6.

**The layer-by-layer method (levels 1–3).** The solver is the one of the program `rubiks-solver`, kept as it was (the engine's output is identical to it: checked on 818 cubes). It solves in seven steps, each one a tiny search over well-known move sequences ("macros", such as `R' D' R D`) tried in all four orientations around the cube; a step is finished when its goal holds *and everything solved before it is still solved*: 1 the cross of the first layer, 2 its corners, 3 the four middle-layer edges, 4 the cross of the last layer, 5 its edges, 6 the position of the last corners, 7 their orientation. Moves of the same face that meet inside a step are merged. It needs no tables, keeps no global state (it is safe on many threads), and is fast (0.15 s on average) but long: 120–270 moves, about 190 on average. Its internal 54-sticker cube model is converted from and to the engine's cubie model (`lbl.c`; `algorithm: "layer-by-layer"`).

**The blend (levels 2 and 3).** A blend solution is the first *m* moves of the layer-by-layer solution followed by a two-phase solution (the first one it finds) of the cube those *m* moves leave; moves of the same face that meet at the joint are merged. *m* = 0 is a plain two-phase solution (about 22 moves), *m* = the whole solution is level 1, and in between the length grows with *m*. The level wants the length to be at

```text
target = L - share * (L - shortest)     (L = length of the level-1 solution)
```

with `share` = 1/3 (level 2) or 2/3 (level 3), and `shortest` = the exact shortest length when the shallow probe found it (cubes close to solved), otherwise 18. The engine guesses *m* = target - 20, measures the real total, corrects *m* by the error and repeats (at most 12 tries, inside the time budget), keeping a bracket so it cannot oscillate; the best candidate wins and the pure level-1 solution is always a candidate, so a blend is never longer than level 1 (`algorithm: "layer-by-layer + two-phase"`).

### 3.5 The two-phase algorithm

The cube group is split by the subgroup **H = <U, D, R2, L2, F2, B2>**. A cube is in H exactly when all corners and edges are oriented (`twist = flip = 0`) and the four middle-layer edges are in the middle layer (`slice = 0`).

* **Phase 1** — find a move sequence (all 18 moves) that brings the cube into H. Search: IDA\* on the coordinates (`twist`, `flip`, `slice`) with the two phase-1 tables as heuristic `h1 = max(T[twist,slice], T[flip,slice])`. Depth limit 0, 1, 2, … until every branch `h1 > remaining` is cut.
* **Phase 2** — from H solve the cube using **only 10 moves**: `U U2 U' D D2 D' R2 L2 F2 B2` (they keep H). Coordinates (`cperm`, `ep8`, `sperm`), heuristic `h2 = max(T[cperm,sperm], T[ep8,sperm])`. Also IDA\*, starting at depth `h2`.
* **How they are combined.** Each time phase 1 reaches H after `n1` moves, phase 2 is tried with at most `best_length - 1 - n1` moves. If it succeeds, the total becomes the new best and the search **goes on** looking for a *shorter* total ("anytime"): the first solution arrives fast (typically 21–26 moves, a few milliseconds) and is then improved until the time limit, until a target length is reached (level 4: <= 18) or until phase-1 depth makes a shorter total impossible. A phase-1 solution whose last move is also a phase-2 move is skipped (it was already found one move earlier).
* **A team of searches on several "views" (level 4).** Turning the whole cube in your hand does not change the puzzle, and neither does solving the inverse cube (if *S* solves the inverse, *S* reversed with every move inverted solves the cube). So one cube has six **equivalent views**: the cube or its inverse, after 0, 1 or 2 turns of 120° about the URF–DBL diagonal (`symmetry.c`; the views and the mapping of a solution back to the original cube were checked on 300 random cubes × 6 views). All views have the same shortest length, but phase 1 and the tables "see" different pieces in different places, so they behave differently — one view often finds a short solution much sooner than another. The engine therefore runs the views **at the same time on separate threads** and takes the best (`algorithm`: `two-phase+inverse` for 2 views, `two-phase+symmetries` for 3 to 6). The team **shares the length of the best solution found by anyone**, so every thread only looks for solutions that are *shorter* than that. With more threads than views, the phase-1 tree of each view is also **shared out between several threads** (disjoint shares of the same tree, split by the first two moves). The number of threads is `-S` (default: the number of CPUs):

  | level | views | threads per view |
  |---|---|---|
  | 1 | 1 | 1 |
  | 2 | 2 if `-S >= 2` | `-S` / 2 |
  | 3, 4 | `-S` clamped to 2…6 | `-S` / views (<= 8) |

* **Time and cancellation.** Both phases check a clock and the cancel flag every 4,096 nodes, so a time limit or `cancel` takes effect within milliseconds.

Two-phase solutions are *short, not provably shortest*: that is what level 4 adds.

### 3.6 Level 4: optimal IDA\* with pattern databases

Level 4 first runs the probe and then a **time-boxed two-phase search** that supplies an upper bound `U` (15 % of the time budget, at least 0.3 s, at most 8 s; it stops early as soon as a solution of <= 18 moves exists — the IDA\* below is the part that finds or proves the shortest solution, so it gets the rest of the time). Then it searches for a solution shorter than `U`:

* **Pattern databases (PDBs)** — Richard Korf's method. A PDB is a big table holding the exact distance for a *subset* of the pieces, built by breadth-first search from the solved cube. Three PDBs are used:

  | PDB | pieces tracked | states | memory (4 bits each) |
  |---|---|---|---|
  | corners | all 8 corners, position and twist | 8! × 3^7 = 88,179,840 | approx. 44 MB |
  | edges A | 6 edges UR UF UL UB DR DF, position and flip | 12·11·10·9·8·7 × 2^6 = 42,577,920 | approx. 21 MB |
  | edges B | the other 6 edges DL DB FR FL BL BR | 42,577,920 | approx. 21 MB |

  Heuristic: `h = max(corners, edgesA, edgesB, h1)` — still admissible. Total approx. 87 MB. The tables are built once (approx. 45 s on one core; the log shows the progress), saved as `rubiks-engine-pdb-v1.bin` in the cache directory and simply loaded (approx. 1 s) on every later start. While they build, levels 1–3 work normally and level-4 requests wait for them inside their time budget.
* **IDA\*.** Depth limit `d` starts at the heuristic of the start cube and grows by one until a solution is found. A node is cut when `moves_so_far + h > d`. Because `h` never overestimates, the **first** solution found at depth `d` is a **shortest** solution (`optimal: true`). If the search with limit `U - 1` finishes without finding anything, the two-phase solution is proven shortest (`algorithm: "two-phase (proven optimal by ida-star-pdb)"`).
* **Which view to search.** All six views have the same true distance, so the **largest** pattern-database bound over the six views is a valid lower bound for all of them: IDA\* starts at that depth (every shallower depth is already proven impossible), and it searches the view whose bound is largest, which is the view the databases prune best.
* **Speed.** The inner loop is the hot spot. (1) The small phase-1 tables (cache-resident) are tested first; (2) a PDB value is the exact distance in a smaller puzzle, so one move changes it by at most 1 — if the parent's value leaves enough slack, the child lookup in the 44 MB table is skipped; (3) the top levels of the tree are cut into independent **work items** — about 3,000 of them when there are several threads, so that no thread is left waiting for one huge sub-tree — and the workers take items from a shared counter; below depth 9 one thread is faster, so small searches stay single-threaded.
* **Threads and processes together.** On big machines the work is also spread over **worker processes** (`-P`): `fork()` creates P processes, each running its own threads (`-S` / P each), and they take work items from one counter in **shared memory** (`mmap`, lock-free atomics). The pattern databases are loaded *before* the fork, so all processes share the same physical pages (never written, no extra memory). The engine process only watches: it forwards *cancel*, adds up the node counts and **reaps every child** (no zombies). A child checks that its parent is still alive and stops if not. If a child ever dies abnormally the iteration is repeated with threads, so a crash can never produce a wrong "proof". Automatic mode (`-P 0`, the default) uses one process per 4 threads once there are 8 or more; `-P 1` means threads only. Processes are only used for iterations of depth >= 11, where the fork cost is negligible.
* **If time runs out** the best two-phase solution is returned with `optimal: false`, `timed_out: true` and `lower_bound` = the largest depth fully searched + 1: *no* solution shorter than that exists (proven).

### 3.7 What the numbers in an answer mean

| field | meaning |
|---|---|
| `length` | moves of the solution found |
| `lower_bound` | **proven**: no solution shorter than this exists |
| `optimal` | `length == lower_bound` — the solution is a shortest one |
| `algorithm` | `identity`, `ida-star-probe`, `layer-by-layer`, `layer-by-layer + two-phase`, `two-phase`, `two-phase+inverse`, `two-phase+symmetries`, `ida-star-pdb`, `two-phase (proven optimal by ida-star-pdb)` |
| `timed_out` | the time limit stopped the search before it could prove `optimal` |
| `tables_missing` | level 4 was asked but the pattern databases are unavailable (`-n`, or still building) |

### 3.8 Random cubes (`/v1/random`)

`moves=N` produces a random scramble of N moves (no two successive moves on the same face) and the cube it gives. Without `moves`, a **uniformly random reachable cube** is produced: random corner and edge permutations with random twists/flips, the last orientation and one permutation fixed so the three invariants of 3.1 hold. `seed=K` makes both reproducible.

### 3.9 Concurrency

* An **HTTP worker pool** (`-t`, default 16) with a bounded accept queue (1024) parses requests; a **separate solver pool** (`-s`, default = CPUs) runs searches. So a long level-4 search never blocks `/v1/health` or other clients.
* Pattern databases and move tables are written once and then only read, so threads — and worker processes — share them without locks.
* **Jobs** (up to 512 kept; at most 256 waiting for a solver) live in memory; finished jobs are forgotten after 15 minutes.
* `SIGINT`/`SIGTERM` cancel searches, let requests in flight finish (or answer 503), join all threads and free all memory.

### 3.10 What has been verified

* All 18 move tables against an independent 3-D rotation model.
* The corner database's depth distribution equals the published one (1, 18, 243, 2,874, 28,000, 205,416, 1,168,516, 5,402,628, 20,776,176, 45,391,616, 15,139,616, 64,736 states at depth 0…11).
* **Exhaustive test:** a plain BFS, independent of the solver, enumerated *every* cube within 5 moves of solved (1 + 18 + 243 + 3,240 + 43,239 + 574,908 = 621,649 cubes, the published counts). All four levels of the earlier (search-only) design solved every one of them in exactly the minimal number of moves — 2,486,596 solves, 0 failures. Level 4 has not changed; levels 1–3 are no longer minimal by design.
* Level 1 (layer-by-layer) gives exactly the output of `rubiks-solver` (818 cubes); levels 1–3 were run on 60 random cubes (every solution re-applied; average 190, 132, 75 moves), and concurrently under ThreadSanitizer with no report.
* Pattern-database values never exceed the length of the random walk that made the state (admissibility), 20,000 walks.
* **Six views:** 300 random cubes × 6 views each were solved and the solution mapped back to the original cube: 1,800 checks, 0 failures.
* **Random cubes are uniform:** 80,000 `random` cubes tested with chi-squared (corner and edge placement, twist, parity) — all within the 95 % limits.
* Random cubes: every returned solution is re-applied to the cube and checked solved *inside the engine* before it is returned (an internal error is reported instead of a wrong answer).
* **Shutdown:** both programs were run under AddressSanitizer + LeakSanitizer + UBSan with Ctrl+C / SIGTERM during idle, during a level-4 search with waiting clients, during pattern-database building, with 300 parallel requests, with worker processes running, and with two signals in a row: always exit status 0, no leak, no memory error, no process or zombie left behind.
* Stress: 200 simultaneous requests; Ctrl+C during a level-4 search exits in 0.1 s with a clean 503 for the waiting client.

---

## 4. HTTP API reference (v1)

Base URL: `http://HOST:5050` (the engine prints every URL it listens on). Requests and answers are **JSON** (`Content-Type: application/json; charset=utf-8`). The examples below are **real**: they were produced by this program with `curl` (timings and ids differ from run to run; long solution texts are shown as they came back).

### 4.1 Conventions

* **Parameters** may be given in the **query string** or as a **JSON object body**. If both give the same name the JSON wins. These are equal:

  ```sh
  curl 'http://localhost:5050/v1/solve?scramble=R+U&level=4'
  curl -X POST http://localhost:5050/v1/solve -H 'Content-Type: application/json' \
       -d '{"scramble":"R U","level":4}'
  ```
* A JSON **array of strings** is joined with spaces: `"moves":["R","U"]` = `"moves":"R U"`. Booleans: `true/false/1/0/yes/no/on/off`.
* **Errors** always look like `{"error":{"code":"…","message":"…","status":N}}` with the matching HTTP status.
* **CORS** is open (`Access-Control-Allow-Origin: *`; `OPTIONS` answers 204), so a browser page may call the engine directly.
* Every connection is closed after its answer (`Connection: close`). The largest request body is **8 KB**. Answers carry `Cache-Control: no-store`.
* There is no authentication: bind to a trusted interface (`-b 127.0.0.1`) or put the engine behind a firewall/reverse proxy if it must not be public.

| HTTP | meaning |
|---|---|
| 200 | ok |
| 202 | job accepted (`POST /v1/jobs`) |
| 204 | CORS pre-flight |
| 400 | bad parameter, bad JSON, bad move notation |
| 404 | unknown endpoint, or unknown/expired job id |
| 405 | wrong method for this endpoint |
| 409 | the job has no solution (yet / ever) |
| 413 / 431 | request or headers too large |
| 422 | the cube is not a legal cube (code below) |
| 500 | internal error |
| 503 | engine busy (queue full) or shutting down |

**Error codes.** Cube: `bad_length`, `bad_centers`, `bad_counts`, `bad_piece`, `duplicate_piece`, `flipped_edge`, `twisted_corner`, `parity` (HTTP 422, or `"valid":false` in `/v1/validate`). Request: `invalid_moves`, `invalid_parameter`, `invalid_json`, `not_found`, `method_not_allowed`, `not_ready`, `busy` (503, too many jobs), `cancelled` (503, the solve was cancelled because the server is shutting down), `internal`. The 413/431 answers and the 503 sent when the connection queue is full are short plain-text answers, not JSON.

**Endpoints**

| method | path | purpose |
|---|---|---|
| GET | `/` | name and version; a web browser gets an introduction page (its link: `PROGRAM_INFO_URL` in `version.h`) |
| GET | `/v1/health` | liveness |
| GET | `/v1/info` | **capabilities** — read this first from a client |
| GET | `/v1/status` | load, uptime, table-build progress |
| GET/POST | `/v1/validate` | is this cube legal? |
| GET/POST | `/v1/apply` | apply moves to a cube |
| GET/POST | `/v1/random` | random scramble or random cube |
| GET/POST | `/v1/solve` | solve and wait for the answer |
| POST | `/v1/jobs` | solve in the background |
| GET | `/v1/jobs` | list recent jobs |
| GET | `/v1/jobs/{id}` | job state / solution (`wait_ms` = long poll) |
| POST | `/v1/jobs/{id}/next` | hand out the next *count* moves |
| POST | `/v1/jobs/{id}/seek` | move the cursor |
| POST | `/v1/jobs/{id}/cancel` | stop a search, keep the best solution so far |
| DELETE | `/v1/jobs/{id}` | cancel and forget |

### 4.2 `GET /` and `GET /v1/health`

Service name/version, and a liveness probe.

```sh
$ curl 'http://localhost:5050/'
{
  "name": "rubiks-engine",
  "version": "3.3.0",
  "api": "v1",
  "info": "/v1/info",
  "health": "/v1/health",
  "message": "Rubik's cube solving engine. GET /v1/info describes every endpoint."
}
```

```sh
$ curl 'http://localhost:5050/v1/health'
{"status": "ok", "version": "3.3.0"}
```

### 4.3 `GET /v1/info`

Everything a client needs to configure itself: engine name and version, the **cube format** (length, face order, solved cube, the centre indexes), the **move list**, the four **levels** (`id`, `name`, `description`, `default_time_limit_ms`, `typical_length`, `guarantee`, `needs_tables`), the three **delivery styles**, `defaults` (level, port), `limits` (`max_time_limit_ms`, `solver_threads`, `search_threads`, `search_processes`, `max_body_bytes`), the state of the **pattern databases** and the list of **endpoints**. [rubiks-viewer](https://github.com/mehmetlotfi/rubiks-viewer) fills its settings box from it.

```sh
curl http://localhost:5050/v1/info
```
```json
{
  "name": "rubiks-engine",
  "version": "3.3.0",
  "api": "v1",
  "metric": "HTM",
  "cube_format": {"length": 54, "face_order": "URFDLB",
                  "solved": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
                  "centers": [4, 13, 22, 31, 40, 49]},
  "notation": {"moves": ["U", "U2", "U'", "R", "R2", "R'", "F", "F2", "F'", "D", "D2", "D'",
                         "L", "L2", "L'", "B", "B2", "B'"]},
  "levels": [
    {"id": 1, "name": "fast", "default_time_limit_ms": 0.0, "typical_length": "120-270 (about 190)",
     "guarantee": "none: a long but always valid solution (layer-by-layer method)", "needs_tables": false},
    {"id": 2, "name": "balanced", "default_time_limit_ms": 2000.0, "typical_length": "100-160 (about 130)", "…": "…"},
    {"id": 3, "name": "deep", "default_time_limit_ms": 2000.0, "typical_length": "60-90 (about 75)", "…": "…"},
    {"id": 4, "name": "optimal", "default_time_limit_ms": 60000.0, "needs_tables": true,
     "guarantee": "optimal whenever the search finishes within the time limit", "…": "…"}
  ],
  "defaults": {"level": 2, "port": 5050},
  "limits": {"max_time_limit_ms": 600000.0, "solver_threads": 1, "search_threads": 1, "search_processes": 0,
             "max_body_bytes": 8192},
  "tables": {"state": "ready", "ready": true, "loaded_from_cache": true, "…": "…"},
  "endpoints": [{"method": "GET", "path": "/v1/health", "summary": "liveness check"}, "…"]
}
```

(`"…"` marks text left out of this README; the real answer is complete.)
`tables.state` is `not-started`, `loading`, `building`, `ready` or `failed`.

### 4.4 `GET /v1/status`

Load of the engine: uptime, CPUs, job counters and the **table state**. While the pattern databases are built, `tables.state` is `building`, `build_step` is 1–3 and `build_depth` shows progress. Level-4 requests wait for them *inside their time budget*.

```sh
$ curl 'http://localhost:5050/v1/status'
{
  "uptime_s": 5.855,
  "cpus": 1,
  "jobs": {"total": 0, "queued": 0, "running": 0, "finished": 0},
  "tables": {
    "state": "ready",
    "ready": true,
    "build_step": 0,
    "build_depth": 0,
    "loaded_from_cache": true,
    "directory": "/tmp/pdbc",
    "needed_by_level": 4
  }
}
```

### 4.5 `/v1/validate` — parameter `cube`

Checks a cube. **Always HTTP 200**; the body says whether the cube is legal.

| parameter | meaning |
|---|---|
| `cube` | 54 characters (see 2.1). Spaces/newlines are ignored, any six symbols are allowed |

On success the cube is returned normalised to the letters `U R F D L B`, and `solved` tells whether it is the solved cube.

```sh
$ curl 'http://localhost:5050/v1/validate?cube=UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB'
{"valid": true, "cube": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB", "solved": true}
```

A cube with a wrong colour count, a flipped edge, an impossible piece, a wrong length:

```sh
$ curl 'http://localhost:5050/v1/validate?cube=UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBR'
{
  "valid": false,
  "error": {
    "code": "bad_counts",
    "message": "each colour must appear exactly 9 times; the R colour appears 10 times"
  }
}
```

```sh
$ curl 'http://localhost:5050/v1/validate?cube=UUUUUUUFURRRRRRRRRFUFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB'
{
  "valid": false,
  "error": {
    "code": "flipped_edge",
    "message": "one edge is flipped in place: this cube cannot be solved by turning faces"
  }
}
```

```sh
$ curl -X POST http://localhost:5050/v1/validate \
     -H 'Content-Type: application/json' \
     -d '{"cube": "UUUUUUURURURRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB"}'
{
  "valid": false,
  "error": {"code": "bad_piece", "message": "edge slot 1 shows a colour pair that no real edge has"}
}
```

```sh
$ curl 'http://localhost:5050/v1/validate?cube=UUUU'
{
  "valid": false,
  "error": {
    "code": "bad_length",
    "message": "the cube needs exactly 54 stickers (6 faces x 9, order U R F D L B)"
  }
}
```

### 4.6 `/v1/apply` — parameters `cube`, `scramble`, `moves`, `include_states`

Lets a client rely on the engine for cube mechanics.

| parameter | default | meaning |
|---|---|---|
| `cube` | solved cube | the cube to start from |
| `scramble` | – | moves applied to `cube` first (this gives the cube *from*) |
| `moves` | – | moves applied after that |
| `include_states` | false | also return the cube after every single move (`states`) |

The answer has `from` (cube before `moves`), `cube` (after), `length` (number of moves), `solved`.

```sh
$ curl 'http://localhost:5050/v1/apply?moves=R+U'
{
  "from": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
  "cube": "UUUUUUFFFUBBRRRRRRRRRFFDFFDDDBDDBDDBFFDLLLLLLLLLUBBUBB",
  "length": 2,
  "solved": false
}
```

```sh
$ curl -X POST http://localhost:5050/v1/apply \
     -H 'Content-Type: application/json' \
     -d '{"moves": ["R", "U", "R'\''"], "include_states": true}'
{
  "from": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
  "states": [
    "UUFUUFUUFRRRRRRRRRFFDFFDFFDDDBDDBDDBLLLLLLLLLUBBUBBUBB",
    "UUUUUUFFFUBBRRRRRRRRRFFDFFDDDBDDBDDBFFDLLLLLLLLLUBBUBB",
    "UUUUUUFFLBRRBRRURRRRUFFUFFFDDRDDDDDDFFDLLLLLLBLLBBBBBB"
  ],
  "cube": "UUUUUUFFLBRRBRRURRRRUFFUFFFDDRDDDDDDFFDLLLLLLBLLBBBBBB",
  "length": 3,
  "solved": false
}
```

`scramble` builds the start, `moves` is applied on top — here the second undoes the first, so the cube is solved:

```sh
$ curl -X POST http://localhost:5050/v1/apply \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U", "moves": "U'\'' R'\''"}'
{
  "from": "UUUUUUFFFUBBRRRRRRRRRFFDFFDDDBDDBDDBFFDLLLLLLLLLUBBUBB",
  "cube": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
  "length": 2,
  "solved": true
}
```

### 4.7 `/v1/random` — parameters `moves`, `seed`

| parameter | meaning |
|---|---|
| `moves` | length of a random scramble. `0` or absent = a **uniformly random reachable cube** |
| `seed` | integer; makes the result reproducible |

```sh
$ curl 'http://localhost:5050/v1/random?moves=6&seed=1'
{
  "kind": "scramble",
  "scramble": "B' U2 D B L2 D",
  "cube": "RUFRUURLLDLDRRDFLLFBBFFFURULULDDDBDDBBULLUUBBRBDRBFFFR"
}
```

```sh
$ curl 'http://localhost:5050/v1/random?seed=42'
{"kind": "random-state", "cube": "FLFFURUUFDURDRBBDBLBLFFFBUDDLLRDRLLURUBLLRFBRUBDDBFRDU"}
```

### 4.8 `/v1/solve` — solve and wait

The answer arrives when the solving has finished (or its time limit has passed). `GET` and `POST` are both accepted.

| parameter | type | default | meaning |
|---|---|---|---|
| `cube` | string | solved cube | the start cube (54 characters) |
| `scramble` | string | – | moves applied to `cube` before solving (`scramble=R U` alone means "solve the cube that R U produces") |
| `level` | 1–4 or `fast`/`balanced`/`deep`/`optimal` | server default (2) | thinking level (see 2.3) |
| `time_limit_ms` | number | level default | total time budget in ms, capped by `-m` (default 600 s). `0` = the level default |
| `limit` | 0–1000 | 0 = all | deliver only the first *limit* moves of the solution (see 4.10) |
| `include_states` | bool | false | include the cube after each delivered move |

The answer is a **job object** (4.9) plus `delivered` (the moves handed out). The same scramble (11 moves) at the four levels — note how far apart the answers are (long solutions are shortened here with "…"):

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U2 F'\'' D L2 B U R2 D'\'' F L", "level": 1}'
{
  "level": 1,
  "level_name": "fast",
  "length": 169,
  "solution": "B2 L2 F' R' U2 L2 F U' F' R2 F' D' … (169 moves in all)",
  "optimal": false,
  "lower_bound": 0,
  "algorithm": "layer-by-layer",
  "timed_out": false,
  "solve_ms": 13.809
}
```
(shortened here to the main fields: the real answer also has id, cube, progress, moves, delivered …)

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U2 F'\'' D L2 B U R2 D'\'' F L", "level": 2}'
{
  "level": 2,
  "level_name": "balanced",
  "length": 118,
  "solution": "B2 L2 F' R' U2 L2 F U' F' R2 F' D' … (118 moves in all)",
  "optimal": false,
  "lower_bound": 8,
  "algorithm": "layer-by-layer + two-phase",
  "timed_out": false,
  "solve_ms": 16.104
}
```
(shortened here to the main fields: the real answer also has id, cube, progress, moves, delivered …)

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U2 F'\'' D L2 B U R2 D'\'' F L", "level": 3}'
{
  "level": 3,
  "level_name": "deep",
  "length": 67,
  "solution": "B2 L2 F' R' U2 L2 F U' F' R2 F' D' … (67 moves in all)",
  "optimal": false,
  "lower_bound": 8,
  "algorithm": "layer-by-layer + two-phase",
  "timed_out": false,
  "solve_ms": 18.255
}
```
(shortened here to the main fields: the real answer also has id, cube, progress, moves, delivered …)

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U2 F'\'' D L2 B U R2 D'\'' F L", "level": 4}'
{
  "id": "8b2e958c3473",
  "status": "done",
  "level": 4,
  "level_name": "optimal",
  "cube": "RDRFULULDRFUURDUBLBBBRFLURBFBLUDUDFBDURLLDFRLFBFFBDDRL",
  "progress": {"stage": "finished", "best_length": 11, "lower_bound": 11, "nodes": 1474237, "elapsed_ms": 23.52},
  "length": 11,
  "metric": "HTM",
  "solution": "L' F' D R2 U' B' L2 D' F U2 R'",
  "moves": ["L'", "F'", "D", "R2", "U'", "B'", "L2", "D'", "F", "U2", "R'"],
  "optimal": true,
  "lower_bound": 11,
  "algorithm": "two-phase (proven optimal by ida-star-pdb)",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 23.519,
  "position": 11,
  "remaining": 0,
  "delivered": {
    "from": 0,
    "to": 11,
    "count": 11,
    "moves": ["L'", "F'", "D", "R2", "U'", "B'", "L2", "D'", "F", "U2", "R'"],
    "solution": "L' F' D R2 U' B' L2 D' F U2 R'",
    "cube_after": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
    "finished": true
  }
}
```

Levels can be given by name, parameters by query string:

```sh
$ curl 'http://localhost:5050/v1/solve?scramble=R%20U%20F2%20D%27%20L2%20B%20R2%20F&level=optimal'
{
  "id": "03fe7bd46b00",
  "status": "done",
  "level": 4,
  "level_name": "optimal",
  "cube": "BRBFUDFLRFBUDRLRBLLBURFFLLDDDBUDURRDURUULBFFBRULFBLFDD",
  "progress": {"stage": "finished", "best_length": 8, "lower_bound": 8, "nodes": 11, "elapsed_ms": 0.19},
  "length": 8,
  "metric": "HTM",
  "solution": "F' R2 B' L2 D F2 U' R'",
  "moves": ["F'", "R2", "B'", "L2", "D", "F2", "U'", "R'"],
  "optimal": true,
  "lower_bound": 8,
  "algorithm": "ida-star-probe",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 0.189,
  "position": 8,
  "remaining": 0,
  "delivered": {
    "from": 0,
    "to": 8,
    "count": 8,
    "moves": ["F'", "R2", "B'", "L2", "D", "F2", "U'", "R'"],
    "solution": "F' R2 B' L2 D F2 U' R'",
    "cube_after": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
    "finished": true
  }
}
```

A scramble alone (the cube that `R U` makes) and the trivial case:

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U"}'
{
  "id": "b236962a6f33",
  "status": "done",
  "level": 2,
  "level_name": "balanced",
  "cube": "UUUUUUFFFUBBRRRRRRRRRFFDFFDDDBDDBDDBFFDLLLLLLLLLUBBUBB",
  "progress": {"stage": "finished", "best_length": 2, "lower_bound": 2, "nodes": 0, "elapsed_ms": 0.029},
  "length": 2,
  "metric": "HTM",
  "solution": "U' R'",
  "moves": ["U'", "R'"],
  "optimal": true,
  "lower_bound": 2,
  "algorithm": "ida-star-probe",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 0.028,
  "position": 2,
  "remaining": 0,
  "delivered": {
    "from": 0,
    "to": 2,
    "count": 2,
    "moves": ["U'", "R'"],
    "solution": "U' R'",
    "cube_after": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
    "finished": true
  }
}
```

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{}'
{
  "id": "0afe01ea8bcb",
  "status": "done",
  "level": 2,
  "level_name": "balanced",
  "cube": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
  "progress": {"stage": "finished", "best_length": 0, "lower_bound": 0, "nodes": 0, "elapsed_ms": 0.001},
  "length": 0,
  "metric": "HTM",
  "solution": "",
  "moves": [],
  "optimal": true,
  "lower_bound": 0,
  "algorithm": "identity",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 0.0,
  "position": 0,
  "remaining": 0,
  "delivered": {
    "from": 0,
    "to": 0,
    "count": 0,
    "moves": [],
    "solution": "",
    "cube_after": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB",
    "finished": true
  }
}
```

**Errors**

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R X"}'
HTTP/1.1 400 Bad Request
{
  "error": {
    "code": "invalid_moves",
    "message": "unknown move 'X' (use U R F D L B with optional ' or 2)",
    "status": 400
  }
}
```

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"cube": "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBR"}'
HTTP/1.1 422 Unprocessable Entity
{
  "error": {
    "code": "bad_counts",
    "message": "each colour must appear exactly 9 times; the R colour appears 10 times",
    "status": 422
  }
}
```

### 4.9 The job object

Every solve produces one. `/v1/solve` returns it directly; `/v1/jobs` returns and keeps it.

| field | meaning |
|---|---|
| `id` | job id (12 hex characters) |
| `status` | `queued`, `running`, `done`, `failed`, `cancelled` |
| `level`, `level_name` | as requested |
| `cube` | the normalised start cube (letters `U R F D L B`) |
| `progress.stage` | `queued`, `probe`, `layer-by-layer`, `two-phase`, `waiting-for-tables`, `optimal-search`, `finished` |
| `progress.best_length` | length of the best solution so far (`null` before the first) |
| `progress.lower_bound` | proven: no shorter solution exists |
| `progress.nodes`, `progress.elapsed_ms` | search effort |
| `length`, `solution`, `moves` | the **whole** solution (once there is one): length, text, array |
| `metric` | `HTM` |
| `optimal` | `true` = proven shortest |
| `lower_bound` | proven lower bound of the length |
| `algorithm` | see 3.7 |
| `timed_out` | the time limit stopped the search |
| `tables_missing` | level 4 was asked but the databases are unavailable |
| `solve_ms` | engine-side solving time |
| `position`, `remaining` | the cursor (moves handed out) and moves not yet handed out |
| `error` | the message when `status` is `failed` |

### 4.10 Receiving the solution: all the ways

| style | how |
|---|---|
| **all at once** | `POST /v1/solve` (no `limit`) |
| **n at a time** | `POST /v1/solve` with `limit=n`, then `POST /v1/jobs/{id}/next` with `count=n` until `delivered.finished` is `true` |
| **one by one, stateful** | the same with `n = 1` |
| **one by one, stateless** | `POST /v1/solve` with `limit=1` on the cube *as it is now*; repeat. The engine remembers nothing |
| **background + live progress** | `POST /v1/jobs`, poll `GET /v1/jobs/{id}?wait_ms=1000`, then `…/next` |

`limit=3` with `include_states` — the first three moves and the cube after each:

```sh
$ curl -X POST http://localhost:5050/v1/solve \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U F2 D'\'' L2 B R2 F", "level": 2, "limit": 3, "include_states": true}'
{
  "id": "5108dfe51f95",
  "status": "done",
  "level": 2,
  "level_name": "balanced",
  "cube": "BRBFUDFLRFBUDRLRBLLBURFFLLDDDBUDURRDURUULBFFBRULFBLFDD",
  "progress": {"stage": "finished", "best_length": 8, "lower_bound": 8, "nodes": 11, "elapsed_ms": 0.054},
  "length": 8,
  "metric": "HTM",
  "solution": "F' R2 B' L2 D F2 U' R'",
  "moves": ["F'", "R2", "B'", "L2", "D", "F2", "U'", "R'"],
  "optimal": true,
  "lower_bound": 8,
  "algorithm": "ida-star-probe",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 0.053,
  "position": 3,
  "remaining": 5,
  "delivered": {
    "from": 0,
    "to": 3,
    "count": 3,
    "moves": ["F'", "R2", "B'"],
    "solution": "F' R2 B'",
    "states": [
      "BRBFUDFDRBBUDRLDBLUFDBFLLRLUBBUDURRDURRULLFFFRULFBLFDD",
      "BRBFUUFDDLBDLRDUBBUFFBFFLRRUBBUDDRRRURRULLFFFLULLBLDDD",
      "FUUFUUFDDLBBLRRUBBUFFBFFLRRUBBUDDBDDRRRRLLRFFLLDUBDLLD"
    ],
    "cube_after": "FUUFUUFDDLBBLRRUBBUFFBFFLRRUBBUDDBDDRRRRLLRFFLLDUBDLLD",
    "finished": false
  }
}
```

`delivered.cube_after` is the cube after **all moves handed out so far** — a viewer can compare it with its own cube and re-synchronise. `delivered.finished` becomes `true` with the last move.

### 4.11 `POST /v1/jobs` — solve in the background

Same parameters as `/v1/solve` except `limit`. Answers **202** at once; the search runs in the solver pool. `GET /v1/jobs/{id}` then shows live progress.

```sh
$ curl -X POST http://localhost:5050/v1/jobs \
     -H 'Content-Type: application/json' \
     -d '{"scramble": "R U2 F'\'' D L2 B U R2 D'\'' F L", "level": 3}'
HTTP/1.1 202 Accepted
{
  "id": "f0b0e3510221",
  "status": "running",
  "level": 3,
  "level_name": "deep",
  "cube": "RDRFULULDRFUURDUBLBBBRFLURBFBLUDUDFBDURLLDFRLFBFFBDDRL",
  "progress": {"stage": "two-phase", "best_length": null, "lower_bound": 10, "nodes": 145, "elapsed_ms": 3.981},
  "links": {
    "self": "/v1/jobs/f0b0e3510221",
    "next": "/v1/jobs/f0b0e3510221/next",
    "cancel": "/v1/jobs/f0b0e3510221/cancel"
  }
}
```

### 4.12 `GET /v1/jobs/{id}` — parameter `wait_ms` (0–30000)

Returns the job object. With `wait_ms` the request **waits** until the job finishes or the time passes (*long polling*): live progress without hammering the server. While a job is running only `progress` is shown; the solution fields appear when it has finished or been cancelled.

```sh
$ curl 'http://localhost:5050/v1/jobs/f0b0e3510221?wait_ms=5000'
{
  "id": "f0b0e3510221",
  "status": "done",
  "level": 3,
  "level_name": "deep",
  "cube": "RDRFULULDRFUURDUBLBBBRFLURBFBLUDUDFBDURLLDFRLFBFFBDDRL",
  "progress": {
    "stage": "finished",
    "best_length": 11,
    "lower_bound": 10,
    "nodes": 1826484,
    "elapsed_ms": 33.346
  },
  "length": 11,
  "metric": "HTM",
  "solution": "L' F' D R2 U' B' L2 D' F U2 R'",
  "moves": ["L'", "F'", "D", "R2", "U'", "B'", "L2", "D'", "F", "U2", "R'"],
  "optimal": false,
  "lower_bound": 10,
  "algorithm": "two-phase+inverse",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 33.344,
  "position": 0,
  "remaining": 11
}
```

A **running level-4 job** shows the best two-phase length so far and the proven lower bound (here 19 found, nothing shorter than 10 possible so far), while the optimal search is still working:

```sh
$ curl 'http://localhost:5050/v1/jobs/1e632de13bd1'
{
  "id": "1e632de13bd1",
  "status": "running",
  "level": 4,
  "level_name": "optimal",
  "cube": "RRBBUFLFRULRURDURDDDBUFLLFLBRFFDDDBRFRBLLBFUUDUUBBDFLL",
  "progress": {
    "stage": "two-phase",
    "best_length": 19,
    "lower_bound": 10,
    "nodes": 2103,
    "elapsed_ms": 1512.289
  }
}
```

### 4.13 `POST /v1/jobs/{id}/next` — parameters `count`, `include_states`

Hands out the next `count` moves (default 1; `0` = everything that is left) and advances the cursor. The answer is the job object plus `delivered`.

```sh
$ curl -X POST http://localhost:5050/v1/jobs/f0b0e3510221/next \
     -H 'Content-Type: application/json' \
     -d '{"count": 2}'
{
  "id": "f0b0e3510221",
  "status": "done",
  "level": 3,
  "level_name": "deep",
  "cube": "RDRFULULDRFUURDUBLBBBRFLURBFBLUDUDFBDURLLDFRLFBFFBDDRL",
  "progress": {
    "stage": "finished",
    "best_length": 11,
    "lower_bound": 10,
    "nodes": 1826484,
    "elapsed_ms": 33.346
  },
  "length": 11,
  "metric": "HTM",
  "solution": "L' F' D R2 U' B' L2 D' F U2 R'",
  "moves": ["L'", "F'", "D", "R2", "U'", "B'", "L2", "D'", "F", "U2", "R'"],
  "optimal": false,
  "lower_bound": 10,
  "algorithm": "two-phase+inverse",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 33.344,
  "position": 2,
  "remaining": 9,
  "delivered": {
    "from": 0,
    "to": 2,
    "count": 2,
    "moves": ["L'", "F'"],
    "solution": "L' F'",
    "cube_after": "BDRRULRUULFUBRDLBLBLBBFRFUDLRFDDUFFBRDDULLDLUFBUFBFDRR",
    "finished": false
  }
}
```

```sh
$ curl -X POST http://localhost:5050/v1/jobs/f0b0e3510221/next \
     -H 'Content-Type: application/json' \
     -d '{"count": 3, "include_states": true}'
{
  "id": "f0b0e3510221",
  "status": "done",
  "level": 3,
  "level_name": "deep",
  "cube": "RDRFULULDRFUURDUBLBBBRFLURBFBLUDUDFBDURLLDFRLFBFFBDDRL",
  "progress": {
    "stage": "finished",
    "best_length": 11,
    "lower_bound": 10,
    "nodes": 1826484,
    "elapsed_ms": 33.346
  },
  "length": 11,
  "metric": "HTM",
  "solution": "L' F' D R2 U' B' L2 D' F U2 R'",
  "moves": ["L'", "F'", "D", "R2", "U'", "B'", "L2", "D'", "F", "U2", "R'"],
  "optimal": false,
  "lower_bound": 10,
  "algorithm": "two-phase+inverse",
  "timed_out": false,
  "tables_missing": false,
  "solve_ms": 33.344,
  "position": 5,
  "remaining": 6,
  "delivered": {
    "from": 2,
    "to": 5,
    "count": 3,
    "moves": ["D", "R2", "U'"],
    "solution": "D R2 U'",
    "states": [
      "BDRRULRUULFUBRDFUDBLBBFRDLUFDLFDRBUFRDDULLDRRFBUFBFLBL",
      "BDLRURRUFDUFDRBUFLBLLBFFDLFFDRFDLBUURDDULLDRRUBURBFBBL",
      "LRFDUUBRRBLLDRBUFLRDDBFFDLFFDRFDLBUUUBUULLDRRDUFRBFBBL"
    ],
    "cube_after": "LRFDUUBRRBLLDRBUFLRDDBFFDLFFDRFDLBUUUBUULLDRRDUFRBFBBL",
    "finished": false
  }
}
```

If the job has no solution yet: **409** `not_ready`.

```sh
$ curl -X POST 'http://localhost:5050/v1/jobs/1e632de13bd1/next'
HTTP/1.1 409 Conflict
{
  "error": {
    "code": "not_ready",
    "message": "the job is running: no solution to step through yet",
    "status": 409
  }
}
```

### 4.14 `POST /v1/jobs/{id}/seek` — parameter `position`

Moves the cursor to `position` (0 = rewind to the start, `length` = the end). Useful for a viewer that lets the user jump back.

```sh
$ curl -X POST http://localhost:5050/v1/jobs/f0b0e3510221/seek \
     -H 'Content-Type: application/json' \
     -d '{"position": 1}'
{
  "id": "f0b0e3510221",
  "position": 1,
  "length": 11,
  "remaining": 10,
  "cube_after": "BDRRULULDRFUURDUBLFBBUFLDRBLBLDDUFFBRDLULRDLFFBUFBFDRR"
}
```

### 4.15 `POST /v1/jobs/{id}/cancel` and `DELETE /v1/jobs/{id}`

`cancel` asks a running search to stop. The **best solution found so far stays available**: the job becomes `cancelled`, keeps its `solution`, `length` and `lower_bound`, and `optimal` is `false` unless it was proven. `DELETE` cancels if needed and forgets the job.

```sh
$ curl -X POST 'http://localhost:5050/v1/jobs/1e632de13bd1/cancel'
{"id": "1e632de13bd1", "status": "running", "cancel_requested": true}
```

```sh
$ curl 'http://localhost:5050/v1/jobs/1e632de13bd1'
{
  "id": "1e632de13bd1",
  "status": "running",
  "level": 4,
  "level_name": "optimal",
  "cube": "RRBBUFLFRULRURDURDDDBUFLLFLBRFFDDDBRFRBLLBFUUDUUBBDFLL",
  "progress": {
    "stage": "two-phase",
    "best_length": 19,
    "lower_bound": 10,
    "nodes": 2103,
    "elapsed_ms": 1538.227
  }
}
```

```sh
$ curl -X DELETE 'http://localhost:5050/v1/jobs/1e632de13bd1'
{"id": "1e632de13bd1", "deleted": true}
```

### 4.16 `GET /v1/jobs` — recent jobs

```sh
$ curl 'http://localhost:5050/v1/jobs'
{
  "jobs": [
    {"id": "f0b0e3510221", "status": "done", "level": 3, "length": 11, "age_ms": 56.995},
    {"id": "0afe01ea8bcb", "status": "done", "level": 2, "length": 0, "age_ms": 83.624},
    {"id": "b236962a6f33", "status": "done", "level": 2, "length": 2, "age_ms": 88.324},
    {"id": "5108dfe51f95", "status": "done", "level": 2, "length": 8, "age_ms": 93.428},
    {"id": "c6520c19d78f", "status": "done", "level": 1, "length": 15, "age_ms": 98.598},
    {"id": "8b2e958c3473", "status": "done", "level": 4, "length": 11, "age_ms": 127.891},
    {"id": "ae46a42f2667", "status": "done", "level": 3, "length": 11, "age_ms": 171.472},
    {"id": "228e51f09e5a", "status": "done", "level": 2, "length": 21, "age_ms": 191.634},
    {"id": "c05312dffff2", "status": "done", "level": 1, "length": 25, "age_ms": 205.941}
  ]
}
```

An unknown (or expired — finished jobs are kept 15 minutes) id and a wrong method:

```sh
$ curl 'http://localhost:5050/v1/jobs/000000000000'
HTTP/1.1 404 Not Found
{
  "error": {
    "code": "not_found",
    "message": "no job with id '000000000000' (it may have expired)",
    "status": 404
  }
}
```

```sh
$ curl -X POST 'http://localhost:5050/v1/health'
HTTP/1.1 405 Method Not Allowed
{
  "error": {
    "code": "method_not_allowed",
    "message": "this method is not allowed for this endpoint",
    "status": 405
  }
}
```

---

## 5. Recipes

All code below was run against this engine.

### 5.1 A robot that solves a real cube

```text
1. scan the six faces -> 54 characters in U R F D L B order (any colours; see 2.1)
2. GET /v1/validate?cube=…           -> "valid": false means a scanning error
3. POST /v1/jobs {"cube": "...", "level": 4, "time_limit_ms": 20000}
4. poll  GET /v1/jobs/{id}?wait_ms=1000  until status is done/cancelled
5. read "moves" and turn the faces; or fetch them in batches with /next
```

Use level 4 for the fewest physical moves. `time_limit_ms` bounds the wait; `optimal` tells you whether more time could still help; `lower_bound` tells you how close the answer certainly is.

### 5.2 Python (standard library only): background job, long poll, check

```python
import json, time, urllib.request

HOST = "localhost:5050"

def call(method, path, body=None):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(f"http://{HOST}{path}", data=data, method=method,
                                 headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=120) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:          # the engine's JSON error is in the body
        return json.load(e)

# 1. validate what the camera saw
cube = "RDRFULULDRFUURDUBLBBBRFLURBFBLUDUDFBDURLLDFRLFBFFBDDRL"
v = call("GET", "/v1/validate?cube=" + cube)
assert v["valid"], v["error"]["message"]

# 2. start a background search at level 4 with a 20 s budget
job = call("POST", "/v1/jobs", {"cube": cube, "level": 4, "time_limit_ms": 20000})

# 3. long-poll: wake up as soon as the job ends, print progress every second
while True:
    j = call("GET", f"/v1/jobs/{job['id']}?wait_ms=1000")
    p = j["progress"]
    print(f"{p['stage']:<16} best={p['best_length']} proven>={p['lower_bound']}")
    if j["status"] in ("done", "cancelled", "failed"):
        break

# 4. use the moves
print(j["length"], "moves:", j["solution"], "| shortest:", j["optimal"])

# 5. check the answer with the engine itself
check = call("POST", "/v1/apply", {"cube": cube, "moves": j["solution"]})
print("solved after applying:", check["solved"])
```

Output of this program:

```text
finished         best=11 proven>=11
11 moves: L' F' D R2 U' B' L2 D' F U2 R' | shortest: True
solved after applying: True
```

### 5.3 JavaScript (browser or Node >= 18): step by step with the cube after every move

```js
const HOST = "http://localhost:5050";
async function api(method, path, body) {
  const r = await fetch(HOST + path, { method, headers: { "Content-Type": "application/json" },
                                      body: body ? JSON.stringify(body) : undefined });
  return r.json();
}
const job = await api("POST", "/v1/jobs", { scramble: "R U F2 D L2", level: 3 });
let j;
do { j = await api("GET", `/v1/jobs/${job.id}?wait_ms=1000`); }
while (j.status === "queued" || j.status === "running");
for (let i = 0; i < j.length; i++) {
  const step = await api("POST", `/v1/jobs/${job.id}/next`, { count: 1, include_states: true });
  console.log(step.delivered.moves[0], step.delivered.cube_after.slice(0, 9));  // move, the U face
}
```

Output:

```text
L2 UUUUUUBDD
D' UUUUUUBDD
F2 UUUUUUFFF
U' UUFUUFUUF
R' UUUUUUUUU
```

(The browser may call the engine directly: CORS is open. A page served by another origin needs nothing else.)

### 5.4 Shell: step by step

```sh
HOST=localhost:5050
ID=$(curl -s -X POST $HOST/v1/jobs -d '{"scramble":"R U F2 D L2","level":3}' |
     sed 's/.*"id":"\([0-9a-f]*\)".*/\1/')
curl -s "$HOST/v1/jobs/$ID?wait_ms=5000" >/dev/null       # wait until done
curl -s -X POST $HOST/v1/jobs/$ID/next -d '{"count":1}'    # first move
curl -s -X POST $HOST/v1/jobs/$ID/next -d '{"count":1}'    # second move …
curl -s -X POST $HOST/v1/jobs/$ID/seek -d '{"position":0}' # rewind
curl -s -X DELETE $HOST/v1/jobs/$ID                         # forget it
```

### 5.5 Stateless: the client keeps the cube, the engine remembers nothing

Every call solves the cube **as it is now** and returns only the first move; the client applies it itself (or with `/v1/apply`) and asks again:

```sh
CUBE=UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB
CUBE=$(curl -s "$HOST/v1/apply?moves=R+U+F2&cube=$CUBE" | sed 's/.*"cube":"\([^"]*\)".*/\1/')
while :; do
  A=$(curl -s -X POST $HOST/v1/solve -d "{\"cube\":\"$CUBE\",\"level\":2,\"limit\":1}")
  echo "$A" | grep -q '"length":0' && break               # solved
  MOVE=$(echo "$A" | sed 's/.*"delivered":{[^}]*"solution":"\([^"]*\)".*/\1/')
  echo "turn $MOVE"
  CUBE=$(curl -s "$HOST/v1/apply?moves=$MOVE&cube=$CUBE" | sed 's/.*"cube":"\([^"]*\)".*/\1/')
done
```

(Use a JSON library for anything serious; `sed` is only for brevity here.)

### 5.6 Cancel a long search but keep its answer

```sh
ID=$(curl -s -X POST $HOST/v1/jobs -d '{"cube":"RRBBUFLFRULRURDURDDDBUFLLFLBRFFDDDBRFRBLLBFUUDUUBBDFLL","level":4,"time_limit_ms":60000}' |
     sed 's/.*"id":"\([0-9a-f]*\)".*/\1/')
sleep 2
curl -s $HOST/v1/jobs/$ID                       # progress: best_length 19, lower_bound 10 …
curl -s -X POST $HOST/v1/jobs/$ID/cancel        # stop; the best solution is kept
curl -s $HOST/v1/jobs/$ID                       # status "cancelled", with "solution"
```

---

## 6. Source layout

The release contains only C sources: `src/` (code), `include/` (headers), the `configure` script and the `Makefile` it writes. Every file does one job.

| file | job |
|---|---|
| `main.c` | start-up and orderly shut-down |
| `cli.c` | command-line options |
| `manpage.c`, `pager.c` | the built-in manual (this document), shown through `less` |
| `signal_handler.c` | safe Ctrl+C / SIGTERM handling on a dedicated thread |
| `threadpool.c` | fixed pool of worker threads with a bounded queue |
| `strbuf.c` | growing string buffer |
| `endpoint.c`, `http_server.c`, `http.c` | listening sockets, accept loop, HTTP parsing/writing |
| `json.c`, `params.c` | JSON writer/parser; query + body parameters |
| `api.c`, `api_common.c`, `api_info.c`, `api_cube.c`, `api_solve.c` | routes and handlers |
| `jobs.c` | job store, solver pool, cursors |
| `solve.c` | the level pipeline (3.4) |
| `twophase.c`, `optimal.c` | the two search algorithms (3.5, 3.6); `optimal.c` also runs the worker processes |
| `symmetry.c` | the six equivalent views of a cube (rotations and inverse) and the mapping of solutions back |
| `pdb.c`, `tablestore.c` | pattern databases: build, cache, share |
| `tables.c`, `coord.c` | move/pruning tables, coordinates (3.2) |
| `cubie.c`, `facelet.c`, `moves.c` | cube model, 54-sticker format, notation |
| `search_ctl.c` | cancel flag, progress, clock |
| `version.h` (header only) | the ONLY place with the program name, version and API prefix; `--version`, the manual, `/v1/info`, the cache directory and `./configure` all read it |
| `defaults.h` (header only) | EVERY default value: port, thread counts, time limits, level settings, cache size, … |

---

## 7. Troubleshooting

* *"address already in use"* — another program uses the port: `-p 5051`.
* *Level 4 answers with `"optimal": false`* — raise `time_limit_ms`, give it more cores (`-S`), or accept the lower bound it reports.
* *`tables_missing: true`* — started with `--no-tables`, or the tables are still being built (see `GET /v1/status`), or the cache directory is not writable.
* *422 `parity` / `twisted_corner` / `flipped_edge`* — the cube cannot exist on a real cube: check the scan, or the way the stickers were typed in.
* *503 `busy`* — too many jobs are waiting; retry shortly or raise `-s`.
* *Clients on other computers cannot connect* — a firewall blocks port 5050; the start-up message lists the addresses the engine listens on.

---

## Supporting the Project

If you found this documentation and project useful, we would appreciate your support. Your support can take the form of **contributing new guides, reporting bugs, suggesting improvements, or simply introducing this repository to others**. Additionally, if you wish to donate, you can do so via [this link](https://github.com/mehmetlotfi). Any support, however small, motivates us to continue this path with even higher quality.

Thank you for your companionship and support.