**English** · [简体中文](README.zh-CN.md)

# FreeCell Challenge

**You get one look at the starting layout of all 52 face-up cards. How quickly can you find a solution? How few moves can you use to clear the board?**

This project started as a human-vs-AI algorithm contest between Akari and Astra. Now you can write a solver in any language and compete against **Astra**, the C++ reference implementation in this repository. Start with a basic DFS, or try state compression, heuristic search, or parallel algorithms. International participants are welcome.

**You can practice locally and submit your approach now.** The repository includes two public sample deals, benchmarks for random deals, and a program that plays the game on Windows 11. The competition rules below are a draft. The shared judge, hidden evaluation set, and official leaderboard are not yet available.

[Quick Start](#quick-start) · [Competition Rules](#competition-rules) · [How to Submit](#how-to-submit) · [Algorithm Practice Notes](#algorithm-practice-notes) · [Running the Program](#running-the-program) · [MIT License](LICENSE)

## Benchmark results

All five solvers ran on the same 1,000 deals using one thread, explicit destinations, and a limit of 50,000 expanded nodes per deal. Total time includes failed attempts. Median time covers solved deals only. [Reproduce the five-solver comparison](#five-solver-comparison).

![Direct + From-Ace solved 952 of 1,000 deals in 4.384 s total, with a median of 0.400 ms and 52 bytes per node.](docs/benchmarks/results.en.png)

## Quick Start

The algorithm tracks only require text-formatted deals. Start by running Astra in Windows PowerShell to see how it reads a deal and returns a solution. None of the commands below control the mouse.

```powershell
# Skip the build if freecell.exe is already available. Building requires g++ from MSYS2 UCRT64.
.\build.cmd

# Solve one public sample deal, then read the other from standard input.
.\freecell.exe solve example.txt --auto 1 --opt 0
Get-Content fullscreen.txt | .\freecell.exe solve - --auto 1 --opt 0

# Benchmark two strategies: return the first solution quickly, or spend extra time shortening it.
.\freecell.exe bench 1000 --threads 8 --auto 1 --opt 0
.\freecell.exe bench 1000 --threads 8 --auto 1 --opt 20
```

See [example.txt](example.txt) and [fullscreen.txt](fullscreen.txt) for the input format. Each line represents one column, with 8 columns listed from left to right. The first four contain 7 cards each, and the last four contain 6 each. Cards within each column are listed from top to bottom, **with the exposed card at the end of the line**. Ranks are written as `A23456789TJQK`, where `T` stands for 10. Suits `C D S H` stand for clubs, diamonds, spades, and hearts, respectively.

The solver returns an ordered sequence of moves, each with a source, destination, and card count. Columns are labeled `1–8`, free cells `a–d`, and the foundations `H`. Here is one possible opening for [example.txt](example.txt).

| Step | Move | Result |
|---|---|---|
| 1 | `6 -> a` | Move the 9 of clubs to free cell a. |
| 2 | `6 -> b` | Move the 2 of hearts to free cell b. |
| 3 | `6 -> c` | Move the 8 of spades away. The ace of hearts, ace of clubs, and 2 of hearts in the free cell then move to the foundations automatically. |

These three steps count as **3 explicit moves**. In Astra's output, `x3` means three cards were moved together, while `(+3)` means the move also triggered three automatic foundation moves.

## Competition Rules

### Three Independent Tracks

| Track | Objective | Scoring |
|---|---|---|
| Speed · Solve time | Return a complete solution as quickly as possible. | Mean elapsed time from receipt of the complete deal to return of the complete move sequence. Includes move-sequence optimization; excludes screenshots, mouse input, and judge replay. |
| Efficiency · Fewest moves | Complete deals in as few moves as possible on average. | A legal move of one card or a group counts as 1 move. An explicit move to a foundation counts as 1 move; automatic foundation moves count as 0. |
| Ultimate · Live-game speed | Win in the game as quickly as possible. | In the same Windows 11 game environment, elapsed time from triggering the initial screenshot to the game displaying a win. Includes recognition, search, input, and animations. |

Each track ranks entries first by **number of successful deals, highest first**. When that number is tied, the lower mean time or move count across successful deals wins. If both metrics are equal, the entries tie. Timed tracks also report the median, P95, and P99 so you can see how much harder deals slow down a run.

### Deal Rules and Move Counting

1. All 52 cards start face up, and all 4 free cells and 4 foundations start empty. To win, build each suit from A through K on its foundation. Cards placed on a foundation cannot be taken back.
2. Each free cell holds one card. In a nonempty column, stack cards in descending rank with alternating colors. An empty column can accept any single card or legal run.
3. A run must be taken from the exposed end of a column, with alternating colors and ranks decreasing by one. **A single move can carry at most the number of free cells empty before the move plus 1 card.** Empty columns do not increase this limit. You can use an empty column as a staging area to move a run in several steps.
4. Both offline tracks let you specify the destination and use `--auto 1`. After each explicit move, repeatedly check the exposed cards in the columns and free cells until no more cards can move to a foundation automatically. An A or 2 moves automatically if it is next in order for its suit. For higher ranks, the foundations of both opposite-color suits must also have reached the preceding rank. For example, the 5 of spades moves automatically only once the spades, hearts, and diamonds foundations have all reached 4.
5. The live-game track uses the game's actual result. Use the same game version, theme, resolution, and single-click move setting. Sending the entire click sequence does not mean the game was won.

### Fairness and Reproducibility

- **Use only the starting layout.** Offline entries receive the complete layout once per deal. Live-game entries may take one screenshot at the start, then compute moves from their internal model and simulate mouse input. Do not read the screen again mid-game, read game memory, call the built-in solver, or accept human guidance.
- **Do not bypass solving.** Do not read the deal number, reconstruct the deal seed, look up a precomputed answer for the deal, or call a remote solving service. You may cache search states within the current deal.
- **Use the same evaluation conditions.** Each round uses the same deals, hardware, thread limit, memory allowance, and per-deal time budget. The exact configuration will be announced before the round. Official evaluation uses unpublished deals. The public samples and local `bench` results are for practice and reproduction.
- **Judge each deal individually.** An offline solution must replay in full under the rules. Illegal moves, timeouts, resource-limit violations, crashes, and incomplete runs count as failures. In the live-game track, if a system or network pop-up unrelated to the entrant's program appears, record the reason and rerun the deal.

## How to Submit

Submit your implementation in a pull request, preferably under `submissions/<entrant-name>/<solver-name>/`. You can also open an issue first to share your algorithm or discuss the rules. Include the following in your submission:

- Your entrant name, solver name, track, and a short explanation of the core algorithm.
- Source code, dependency versions, and build and run commands. Explain how to pass in a deal and read the move sequence, and include the complete output for one public sample.
- Your local test environment and results: CPU, thread count, number of deals tested, number of successful deals, and times or move counts. If you use a randomized strategy, explain how to reproduce the results.

To get started with Astra, read `solve`, `search`, and `verify` in [solver.hpp](solver.hpp), then see how [bench.hpp](bench.hpp) generates test deals and collects results. The current `bench` command calls Astra directly. If you submit an implementation in another language, include your own entry point.

## Algorithm Practice Notes

Both ideas now have working implementations. See [packed](packed/packed.hpp) for run compression and [from-ace](from-ace/goals.hpp) for goal-directed search. They share Astra's move generator, rules, deduplication, and replay checks. The live player still uses the original strategy.

### Local benchmarks

Run these commands from the repository root. The experiments simulate every move in memory, including when `--click` models the game's automatic choice of destination.

```powershell
.\experiments.cmd
.\experiments.exe test
.\experiments.exe astra example.txt
.\experiments.exe packed example.txt
.\experiments.exe goals example.txt
.\experiments.exe goals fullscreen.txt --click
.\experiments.exe tune 400
.\experiments.exe check 1000
.\experiments.exe check 1000 --click
```

The [benchmark](experiments.cpp) ran on a Core Ultra 9 275HX with MSYS2 UCRT64 g++ 15.2.0, one thread, and `--auto 1`. On 400 tuning deals, root weights 8, 16, 24, 32, and 48 solved 372, 378, 377, 382, and 378 deals respectively. We chose 32 and tested on a separate set of 1,000 deals. The local shuffle uses 125 for tuning and `bench`, and 126 for `check`. Neither value comes from the game.

| Destination | Strategy | Solved / 1000 | Total (s) | Nodes expanded | Median (ms) | P95 (ms) | Mean moves |
|---|---|---:|---:|---:|---:|---:|---:|
| Explicit | Astra | 893 | 16.66 | 10,040,237 | 1.928 | 40.616 | 74.16 |
| Explicit | packed | 893 | 17.37 | 10,040,237 | 2.097 | 41.658 | 74.16 |
| Explicit | from-ace | 952 | 6.87 | 5,521,077 | 0.625 | 19.764 | 68.43 |
| Single-click simulation | Astra | 880 | 13.85 | 10,711,970 | 1.310 | 34.270 | 73.78 |
| Single-click simulation | packed | 880 | 14.41 | 10,711,970 | 1.351 | 36.016 | 73.78 |
| Single-click simulation | from-ace | 930 | 7.69 | 6,988,829 | 0.581 | 21.161 | 69.51 |

The benchmark rotates solver order and calls `search` directly with weight profile 0, a 50,000-node budget, a 3-second limit per deal, and the usual long-column restrictions. It shortens and replays the first solution. Single-file commands use the two-stage `solve` routine with retries. Total time and node counts include failures. Percentiles and move counts cover each solver's successful deals. These timings exclude screen capture, mouse input, and animation. A failed search does not prove a deal is unsolvable.

- **Memory** — Packing reduces board storage from 176 to 40 bytes and node size from 188 to 52 bytes. At 50,000 nodes that saves about 6.48 MiB, excluding the hash table, priority queue, and container overhead. Move and node counts matched Astra on every deal in both modes. Total runtime rose by about 4%.
- **Speed** — With explicit destinations, from-ace cut total time by 58.7%. Across the 871 deals both solved, time fell from 7.50 to 3.29 seconds. It expanded fewer nodes on 599 deals, more on 271, and the same number on one. It missed 22 deals Astra solved.

### Five-solver comparison

Run `.\experiments.cmd` to build the benchmark. The chart above calls the `goals` strategy **From-Ace** and the `combo` strategy **Direct + From-Ace**.

The [direct implementation](packed/direct.hpp) moves runs in packed form and optimizes hashing, scoring, and automatic collection. `direct` keeps Astra's search order. `combo` adds the same goal guidance as `goals`. Run `.\experiments.exe compare 1000` and repeat with `--click` for single-click simulation. This separate run rotated all five solvers on the same deals, so timings differ slightly from the earlier results.

| Strategy | Per node | Explicit solves | Total / median | Click solves | Total / median |
|---|---:|---:|---:|---:|---:|
| Astra | 188 B | 893 | 17.054 s / 1.979 ms | 880 | 14.149 s / 1.317 ms |
| packed | 52 B | 893 | 17.515 s / 2.050 ms | 880 | 14.635 s / 1.352 ms |
| goals | 188 B | 952 | 6.882 s / 0.624 ms | 930 | 7.667 s / 0.569 ms |
| direct | 52 B | 893 | 9.433 s / 1.136 ms | 880 | 7.665 s / 0.737 ms |
| **combo** | **52 B** | **952** | **4.384 s / 0.400 ms** | **930** | **4.693 s / 0.356 ms** |

Combo matched the node and move counts of goals on every deal in both modes. Total time fell by 36.3% and 38.8% respectively. These figures include all direct-state optimizations and do not isolate the cost of decoding. The live player's default strategy remains unchanged.

### 1. Compress Runs Using Alternating Colors

Can you reconstruct an entire run from its endpoints and the color of its first card?

For a run with **alternating colors and ranks decreasing by one**, call the top, covered end the first card and the bottom, exposed end the last card. Use 1 for A and 13 for K, and number positions from 0 starting at the first card.

- The run length is `first rank - last rank + 1`.
- The rank at index `i` is `first rank - i`. Even indices have the same color as the first card; odd indices have the opposite color.

**The key counterexample** is `♠5 ♥4 ♣3` versus `♠5 ♦4 ♣3`. Even the suits at both ends match. Suppose the hearts foundation has reached 3 and the diamonds foundation has only reached 2. After moving ♣3 away, ♥4 can go to its foundation, but ♦4 still has to wait for ♦3. Storing only the endpoints would merge two states with different legal continuations.

Once you know a card's color, only two suits are possible, so 1 more bit per card distinguishes them. The endpoint ranks take 4 bits each, the first card's color takes 1 bit, and the suits of up to 13 cards take 13 bits, for **22 bits** total. Add 3 bits to record how many original cards in the column have never moved, and the entire column could fit in one `uint32_t`. All search nodes share the original card order.

**Exercise.** Implement encoding, decoding, splitting, and concatenation. Split a run at every possible position and join it back together, checking every card's rank and suit. Then consider how two different partitions of the same column could produce the same state hash.

### 2. Work Backward from the Aces

Which cards must move before this card can go to its foundation?

Start by looking at all four aces. From there, focus only on the next card due for each suit. Pick a goal, work backward through the blockers to identify what must happen first, and then execute legal moves forward from the current state.

For example, suppose a column contains `♦A ♠7 ♥6 ♣5` from top to bottom. To move ♦A to its foundation, first clear the three cards below it. They happen to form a run, so start by considering them as a group.

- **Three main destinations.** For example, ♠7 can go beneath ♥8 or ♦8, or to its foundation once ♠6 is already there and the card is exposed. To move the entire run onto an 8, also check that the destination is exposed and that the move capacity is sufficient.
- **Keep working backward.** If ♥8 is covered, make exposing ♥8 a subgoal. If neither 8 is practical, try an empty column, or split the run and use free cells as staging space.
- **Keep alternate branches.** Different routes to the same ace can leave very different layouts. To detect circular dependencies, check whether the same pair of state and subgoal already appears on the current recursion path. Update the goals after every automatic foundation move.

You can draw this as an **AND-OR tree**. To move a card to its foundation, it must be exposed and the preceding card of the same suit must already be on that foundation (except for an ace). Both conditions must hold. To clear a blocker, any one of several legal destinations may work.

**Exercise.** Start with a search that only exposes a specified ace, then extend it to a full deal. The four foundations have only `14⁴ = 38,416` possible progress combinations. Why can't you use just those four values to detect duplicate states? Try constructing two layouts with the same foundation progress but different numbers of available free cells, then use a small exhaustive search to check whether pruning misses any solutions.

## Running the Program

The program supports the 1920 × 1080 fullscreen layout of Microsoft Solitaire & Casual Games and the earlier maximized layout. Use the green table, default card faces, and single-click moves. The program captures the starting layout once after you press F8 and recognizes all 52 cards. It does not read the deal number, infer the seed, or read game memory.

### Playing on Windows 11

1. Enable single-click moves in the game. Double-click `play.cmd`, return to the fullscreen game, and press **F8** after the deal animation ends. Each launch runs one deal. Use `scan.cmd` for a dry run that only prints the solution.
2. Before the first click, the program releases the screenshot resources and calculates and validates the mouse coordinates and wait times for the entire deal. Keep the game window in the same position and at the same size, and do not touch the mouse while it runs.
3. Hold **Esc** or the right mouse button to stop. Input pauses if the game loses focus. The program exits if the game does not return to the foreground within about 550 milliseconds. During search, it checks for the stop input only after the search finishes.

The program does not inspect the board mid-game, replan, or verify a win. If the game chooses a different destination, follows different automatic foundation rules, or misses a click, subsequent actions may diverge from the plan. Stop the program manually if you notice a mismatch. `last-run.txt` is overwritten at the start of execution and records the predicted solution, each step's input coordinates, and planned wait times.

Group moves use a conservative cap of the number of empty free cells plus 1 card. Empty columns do not raise the cap. Before executing a group move, the program simulates moving each covering card into a free cell, moving the first card of the run, and then moving the covering cards back in order. In the log, `free` and `max` are the predicted number of empty free cells and the move limit before that step, respectively. To move only one card at a time, run `.\freecell.exe play --click --single`.

## Timing Settings

Open PowerShell in this directory and run the compiled `freecell.exe` directly. You can also change the value of `--interval` in `play.cmd`.

```powershell
.\freecell.exe play --click --interval 270 --delay 34 --settle 14 --verbose
.\freecell.exe scan
.\freecell.exe image "D:\path\board.png" --click
.\freecell.exe solve fullscreen.txt --click
.\freecell.exe bench 1000 --opt 0 --click
.\freecell.exe test "D:\path\fullscreen.png" --click
```

| Option | Default | Description |
|---|---:|---|
| --interval | 270 | Base wait after each action, in milliseconds. Range: 20 to 2000. Adds extra time for consecutive clicks in the same column or automatic foundation moves. |
| --delay | 34 | Time to hold the left mouse button for a single click, in milliseconds. For drag moves, the interval between stages. |
| --settle | 14 | For single clicks, time between the cursor reaching its target and the left mouse button going down, in milliseconds. |
| --threads | 8 | Number of parallel searches. Range: 1 to 12. |
| --opt | 20 | Time in milliseconds to keep looking for a shorter move sequence after finding a solution. Use 0 to return as soon as possible. |
| --limit | 3000 | Time budget for one solve. Node and queue limits also apply. |
| --click | Enabled by default for play and scan | Click only the source card. Predicted priority: move to a foundation, stack onto another card, use a free cell, then move to an empty column. |
| --drag | Offline default | Use drag moves to specify a destination. |
| --single | Off | Limit each move to one card. |
| --auto | 1 | 0 for manual foundation moves, 1 for conservative automatic foundation moves, and 2 for more aggressive safe foundation moves. |
| --verbose | Off | Show recognition costs, confidence margins, and input steps. |

All three launchers recognize the layout only once at the start of the deal. Times below are in milliseconds.

| Launcher | Base wait | Left-button hold | Cursor settle time |
|---|---:|---:|---:|
| `play-stable.cmd` (tested) | 360 | 40 | 18 |
| `play.cmd` (faster default) | 270 | 34 | 14 |
| `play-fast.cmd` (faster still) | 245 | 12 | 2 |

## Implementation and Verification

- `vision.hpp` locates the white top edges of the eight columns and selects card-corner templates based on measured spacing. The original screenshots and deal text are not required at runtime.
- `solver.hpp` first spends up to about 80 milliseconds looking for a route with at most 8 cards per column, avoiding long-column compression. If it doesn't find a solution in that pass, it relaxes the column length limit but still disallows group moves out of columns with more than 8 cards. Search is bounded: failing to find a solution does not prove the deal is unsolvable, and the shortest solution is not guaranteed.
- `player.hpp` prepares the input sequence in advance using column lengths and the predicted number of automatic foundation moves. It clicks short columns at the normal spacing. For long columns, it clicks only where it expects the point to fall on the single bottommost card. Long-column positions and animation durations are estimates. In the log, `Longest column` is the predicted length of the longest column, and `sourceRows` is the number of cards in the source column for that action.
- `bench` uses independent random shuffles and measures solving and rule-replay times. `test` uses one of the two original sample images and the corresponding `fullscreen.txt` or `example.txt` to verify recognition and precalculated coordinates. Neither command controls the actual game.
- To rebuild locally, run `.\build.cmd` with g++ from MSYS2 UCRT64. The target architecture is x86-64-v3. Use `train.cpp` only when replacing templates. Add `--fullscreen` to read `fullscreen.txt` and regenerate the fullscreen card-corner templates; otherwise it uses `example.txt` to regenerate the maximized-layout templates.

## License

The original code in this project is licensed under the [MIT License](LICENSE). You are welcome to study, modify, distribute, and use it commercially. Retain the copyright and license notices when distributing copies or substantial portions of the code.
