# Sudoku: results on Ryzen 7 5800X

Same logical CPU, nine complete Tdoku corpora, three paired laps. Tests used fastdoku at commit `93250e411ae862cded2a21f8ebd397882485458b`, built using its recommended PGO workload translated from PowerShell to Linux. See [method](METHOD.md) and the [raw logs](../bench/).

| Corpus | Inputs | First solution: ours / fastdoku (µs) | Count to two: ours / fastdoku (µs) | CLI: ours / fastdoku (µs) | 0 / 1 / 2+ |
|---|---:|---:|---:|---:|---:|
| puzzles0_kaggle | 100,000 | 0.173 / 0.488 | 0.116 / 0.436 | 0.374 / 1.318 | 0 / 100,000 / 0 |
| puzzles1_unbiased | 1,000,000 | 0.993 / 1.287 | 1.596 / 1.466 | 1.815 / 2.921 | 0 / 1,000,000 / 0 |
| puzzles2_17_clue | 49,158 | 0.966 / 1.342 | 1.133 / 1.391 | 1.295 / 2.780 | 0 / 49,158 / 0 |
| puzzles3_magictour_top1465 | 1,465 | 3.944 / 4.635 | 6.594 / 6.658 | 7.904 / 11.116 | 0 / 1,465 / 0 |
| puzzles4_forum_hardest_1905 | 2,135,371 | 11.305 / 16.186 | 22.785 / 29.306 | 22.991 / 41.227 | 0 / 2,135,371 / 0 |
| puzzles5_forum_hardest_1905_11+ | 48,766 | 14.546 / 19.089 | 29.201 / 35.291 | 29.268 / 49.275 | 0 / 48,766 / 0 |
| puzzles6_forum_hardest_1106 | 375 | 19.403 / 28.721 | 43.657 / 55.689 | 49.256 / 81.003 | 0 / 375 / 0 |
| puzzles7_serg_benchmark | 10,000 | 1.042 / 1.171 | 1.899 / 1.285 | 2.176 / 2.644 | 0 / 0 / 10,000 |
| puzzles8_gen_puzzles | 500,000 | 0.110 / 0.155 | 0.122 / 0.156 | 0.301 / 1.447 | 486,451 / 763 / 12,786 |

first-solution: 9/9 corpus median wins; 27/27 paired wins; sum of corpus median times 25.987s vs 37.003s (1.424×).
count-only: 7/9 corpus median wins; 21/27 paired wins; sum of corpus median times 51.847s vs 65.999s (1.273×).
end-to-end check: 9/9 corpus median wins; 27/27 paired wins; sum of corpus median times 52.640s vs 94.424s (1.794×).
Coverage: 3,845,135 inputs per full pass; 11,535,405 row-by-row uniqueness pairs; 4,471 exact-cover sample cases and 299 independent Python reserve boards.

The results are specific to the machine and builds tested. The end-to-end check commands differ in output and in witness verification. The count-only results compare the same amount of work and are the better guide to engine speed.

## First solution against Tdoku PR #14

In a separate matched session on the same Ryzen 7 5800X, the released single-core kernel led all nine collection medians. Each cell is microseconds per input, including unsatisfiable inputs. The last row sums the corpus medians weighted by their row counts.

| Collection | Inputs | Sudoku Race, released solo | Tdoku PR #14 | fastdoku PGO |
|---|---:|---:|---:|---:|
| puzzles0_kaggle | 100,000 | 0.173 | 0.911 | 0.495 |
| puzzles1_unbiased | 1,000,000 | 1.010 | 2.371 | 1.310 |
| puzzles2_17_clue | 49,158 | 0.974 | 2.490 | 1.364 |
| puzzles3_magictour_top1465 | 1,465 | 3.988 | 4.301 | 4.630 |
| puzzles4_forum_hardest_1905 | 2,135,371 | 11.290 | 12.631 | 16.198 |
| puzzles5_forum_hardest_1905_11+ | 48,766 | 14.518 | 16.091 | 19.066 |
| puzzles6_forum_hardest_1106 | 375 | 19.641 | 23.830 | 29.037 |
| puzzles7_serg_benchmark | 10,000 | 1.037 | 2.124 | 1.196 |
| puzzles8_gen_puzzles | 500,000 | 0.113 | 0.264 | 0.159 |
| **Weighted total (seconds)** | **3,845,135** | **25.97** | **30.51** | **37.05** |

The main Forum 1905 collection supplies 2,135,371 of the inputs. The 11+ collection overlaps it. These are warm, preloaded first-solution timings on one physical core. Startup, parsing, uniqueness checks and the default two-core race are outside the clock. Three laps rotated arm order. Each lap used one warmup and the fastest of three full passes. Every Sudoku Race and Tdoku output was checked before timing. On multiple-solution inputs, different valid completions were accepted. The stock fastdoku benchmark checked its output checksum against a separately verified stream.

Tdoku used the unmodified PR head at configuration 0, built with Clang 21.1.8, AVX2 and native optimization. Sudoku Race used the released poll-free Challenger kernel at 355b4396. The fastdoku checkout and PGO recipe match the comparison above. The public replay runs the three reported arms. The historical session also interleaved two Tdoku controls. [Exact PR source](https://github.com/t-dillon/tdoku/tree/e1098a55460bde68a1989ff27ea6c85d5572c5df) · [Replay instructions](../bench/tdoku-pr14/README.md)

## Release decision

Sudoku Race ships its calibrated race as the general default. Pass `--mode challenger` to run the released single-core kernel in the table. A subsequent first-solution child-order trial regressed on fresh multiple-solution and mixed puzzles and failed the general-input release gate.
