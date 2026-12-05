# Search-rule comparison on Ryzen 7 5800X

**The default stays unchanged.** H2 + PR was fastest on the nine public collections combined, but it was consistently slower on the fresh mixed set. H2 alone improved that fresh mix, but it regressed on the separate bred stress set and on some public collections. These are single-core, first-solution experiments against the released solo Challenger, not measurements of the two-core race or of uniqueness mode.

## Time per puzzle

Lower is better. Entries are medians of the best of three in-process rounds in each of three rotated laps on a single pinned core. Inputs were preloaded, and each arm warmed up before timing. Every returned witness was checked against the givens and Sudoku rules; each arm also matched the independently established satisfiability labels and ordered fingerprints for unique solutions.

- **Released:** poll-free solo Challenger from `355b4396`.
- **H0:** same front end and fixed JCZ-to-Triad routing across the four experimental arms, with neither tested search change.
- **H2:** H0 + the all-digit cross-band consistency filter at the start of Triad search (no recursive filter).
- **H0 + PR / H2 + PR:** add the branch-volume ranking rule from [Tdoku PR #14](https://github.com/t-dillon/tdoku/pull/14), by Tony Congqian Wang (commit `e1098a5`). The port preserves the PR’s ranking and tie order; this host used AVX2 without GFNI. Tdoku’s code is BSD-2-Clause.
- **Tdoku PR:** exact upstream PR build, Clang 21.1.8 with `-O3 -march=native`.

| Public collection (µs/puzzle) | Rows | Released | H0 | H2 | H0 + PR | H2 + PR | Tdoku PR |
|---|---:|---:|---:|---:|---:|---:|---:|
| Kaggle | 100,000 | 0.172 | 0.165 | 0.170 | 0.165 | 0.165 | 0.901 |
| Unbiased | 1,000,000 | 0.984 | 0.949 | 0.956 | 0.961 | 0.973 | 2.327 |
| 17 clue | 49,158 | 0.961 | 0.961 | 0.970 | 0.954 | 0.959 | 2.442 |
| MagicTour 1465 | 1,465 | 3.932 | 4.026 | 4.064 | 3.811 | 3.926 | 4.283 |
| Forum 1905 | 2,135,371 | 11.290 | 15.733 | 9.747 | 12.094 | 8.670 | 12.509 |
| Forum 1905 (11+) | 48,766 | 14.548 | 18.646 | 12.484 | 15.552 | 11.874 | 16.059 |
| Forum 1106 | 375 | 19.401 | 28.302 | 16.940 | 22.715 | 16.305 | 23.439 |
| Serg | 10,000 | 1.022 | 1.006 | 1.001 | 1.005 | 1.003 | 2.114 |
| Generated | 500,000 | 0.110 | 0.098 | 0.101 | 0.122 | 0.121 | 0.256 |
| **Weighted total (s)** | | 25.94 | 35.59 | 22.52 | 27.69 | 20.21 | 30.20 |
| Without either 1905 set (s) | | 1.127 | 1.088 | 1.094 | 1.110 | 1.119 | 2.701 |
| Geometric mean, equal weight per collection (relative to released) | | 1.000 | 1.089 | 0.942 | 1.031 | 0.934 | 1.842 |

The main Forum 1905 set is about 93% of released solve time here. The 11+ set overlaps it; both are omitted in the sensitivity row. In a separate run of the same first-solution protocol, released / exact Tdoku PR / fastdoku with its recommended PGO build and stock bench / stock Tdoku took **25.97 / 30.51 / 37.05 / 40.63 seconds**, respectively. The stock builds were not interleaved with the factorial run above.

| Other inputs (µs/puzzle) | Distinct rows | Released | H2 | H2 + PR | H2 savings, three laps | H2 + PR savings, three laps |
|---|---:|---:|---:|---:|---:|---:|
| Fresh hard | 1,200 | 0.856 | 0.822 | 0.846 | +4.4% / +4.0% / +2.1% | +3.6% / +1.2% / +13.2% |
| Fresh low clue | 1,200 | 0.963 | 0.931 | 0.944 | +0.1% / +3.8% / -2.9% | -1.3% / +3.9% / -24.1% |
| Fresh ordinary | 1,500 | 0.445 | 0.442 | 0.439 | +0.2% / +0.8% / +0.8% | +0.3% / +0.6% / +1.3% |
| Fresh multiple | 900 | 3.985 | 3.206 | 4.909 | +18.6% / +18.7% / +19.7% | -25.5% / -22.6% / -22.6% |
| Fresh unsatisfiable | 900 | 0.243 | 0.248 | 0.249 | -3.5% / -1.4% / -1.0% | -2.3% / -0.7% / -2.3% |
| Fresh mixed | 5,700 | 1.232 | 1.077 | 1.343 | +9.4% / +4.9% / +14.4% | -12.5% / -12.6% / -7.9% |
| Bred stress | 172 | 6.217 | 6.749 | 3.537 | -9.5% / -7.2% / -9.9% | +42.3% / +43.3% / +44.6% |

The 5,700-puzzle mixed set replays the five fresh families in shuffled order; it is not additional data. The 172 bred puzzles were a separate, previously generated stress set. Positive savings mean less time. Effects smaller than 1% or that change sign are not established.

## Why the hard cases got faster

The cross-band filter rules out some ways a digit could be placed before Triad starts guessing. The PR instead changes which possibility Triad branches on. Both reduce search, but some of the gains overlap. The counts below are branch sites from a separate instrumented pass, not measured times or child-node counts.

| Collection (branch sites/puzzle) | H0 | H2 | H0 + PR | H2 + PR |
|---|---:|---:|---:|---:|
| Kaggle | 0.000 | 0.000 | 0.000 | 0.000 |
| Unbiased | 1.287 | 1.278 | 1.265 | 1.259 |
| 17 clue | 0.606 | 0.596 | 0.544 | 0.535 |
| MagicTour 1465 | 6.413 | 5.953 | 4.387 | 4.185 |
| Forum 1905 | 29.959 | 16.297 | 16.041 | 10.503 |
| Forum 1905 (11+) | 34.090 | 20.400 | 19.882 | 14.137 |
| Forum 1106 | 58.179 | 31.789 | 30.472 | 21.312 |
| Serg | 5.796 | 5.796 | 5.796 | 5.796 |
| Generated | 0.269 | 0.269 | 0.221 | 0.221 |
| Fresh mixed | 3.240 | 3.235 | 2.508 | 2.506 |
| Bred stress | 29.727 | 14.808 | 5.064 | 4.570 |

On Forum 1905, the root filter reduced branch sites from 29.96 to 16.30, and combining both changes cut them to 10.50. However, the branch rule also reduced sites on the fresh mixed set while *increasing* solve time. On the bred stress set the PR rule delivered nearly all of the improvement by itself. Neither experiment justifies changing the released default. This does not establish a ranking on other CPUs or workloads.
