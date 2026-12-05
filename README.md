# Sudoku Race

A 9×9 Sudoku solver for Linux x86-64 with AVX2. It finds one solution, checks whether a puzzle is unique, or solves an ordered batch using two physical cores. The default solver can start a second, structurally different search after a calibrated amount of work; the first valid answer wins and the other search stops.

## Build and run

Requires Python 3, Rust, GCC with C++20 support, and GNU binutils. The native build uses the CPU it runs on.

```sh
python3 tools/build.py --static-tables --static-cover --fine --integrated
./sudoku < puzzles.txt
./sudoku --mode challenger < puzzles.txt   # one core
./sudoku --bulk < puzzles.txt              # two cores, ordered output
./sudoku --check < puzzles.txt             # classify by solution count
```

Input is one 81-character grid per line, with `.` or `0` for blanks. Solving prints a valid grid or `UNSAT`. Uniqueness mode prints `0` (no solution), `1` (unique), or `2+` (multiple). It does not print the completions. Malformed lines in uniqueness mode print `INVALID` and set exit status 2. Add `--flush` for interactive use.

```sh
python3 tools/smoke.py ./sudoku
python3 tools/test_uniqueness.py ./sudoku
```

## Performance on one Ryzen 7 5800X

Against fastdoku's pinned build, using its recommended profile-guided optimization workload and all nine Tdoku datasets (3,845,135 inputs):

| Test | Sudoku Race | fastdoku | Datasets won |
|---|---:|---:|---:|
| First solution, timed search | 26.0 s | 37.0 s | 9/9 |
| Uniqueness, matched count-to-two | 51.8 s | 66.0 s | 7/9 |
| Uniqueness, end to end | 52.6 s | 94.4 s | 9/9 |

Times sum the median results per dataset. Both programs agreed on every uniqueness classification. The stock fastdoku check command also verifies a witness on unique puzzles, so the matched count is the fairer engine comparison. These measurements don't establish a ranking on other CPUs.

Read the [full results](docs/BENCHMARK.md), [method](docs/METHOD.md), and [replay guide](bench/README.md). A separate matched first-solution run took 25.97 seconds for the released one-core solver, 30.51 for exact Tdoku PR #14, and 37.05 for fastdoku PGO. [Per-collection results](docs/BENCHMARK.md#first-solution-against-tdoku-pr-14)

The [matched search-rule study](docs/SEARCH-RULES.md) compares the released solver with Tdoku PR #14 and two experimental changes. The fastest variant on the weighted public benchmark lost on fresh puzzles, so it did not replace the default.

The normal build omits polling for the non-racing Challenger, uniqueness checks, and independent bulk workers. The race-enabled solver retains cancellation.

## Optional compiler experiments

[PGO, cross-language LTO, and BOLT](docs/COMPILER-EXPERIMENTS.md) are available as opt-in builds. The [corrected native rerun](docs/COMPILER-TIMING-CORRECTION.md) avoids CPython’s timeout-wait bias. None of the compiler treatments replaced the normal build.

## Licensing and credits

Original project contributions, including agent-authored additions, are available under the [MIT License](LICENSE-MIT), to the extent the project holds rights in them. This does not relicense upstream material.

Includes modified code from [fastdoku](https://github.com/rocketbombs/fastdoku) and [Tdoku](https://github.com/t-dillon/tdoku). See [NOTICE](NOTICE), [LICENSE](LICENSE), [LICENSE-Tdoku](LICENSE-Tdoku), and the upstream notices under `src/`.
