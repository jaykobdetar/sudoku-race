| Set | Mode | baseline | gcc-split-control | gcc-pgo | rust-pgo | both-pgo | bolt-control | bolt | clang-control | cross-lto |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| holdout-puzzles0_kaggle | first | 0.827 µs | 0.827 µs | 0.827 µs | 0.827 µs | 0.827 µs | 0.827 µs | 0.827 µs | 0.827 µs | 0.827 µs |
| holdout-puzzles0_kaggle | check | 0.404 µs | 0.404 µs | 0.404 µs | 0.404 µs | 0.404 µs | 0.404 µs | 0.404 µs | 0.404 µs | 0.404 µs |
| holdout-puzzles1_unbiased | first | 1.627 µs | 1.626 µs | 1.626 µs | 1.625 µs | 1.626 µs | 1.625 µs | 1.626 µs | 1.625 µs | 1.626 µs |
| holdout-puzzles1_unbiased | check | 2.907 µs | 2.906 µs | 2.906 µs | 2.907 µs | 2.907 µs | 2.907 µs | 2.907 µs | 2.906 µs | 2.907 µs |
| holdout-puzzles2_17_clue | first | 1.669 µs | 1.669 µs | 1.669 µs | 1.669 µs | 1.669 µs | 1.670 µs | 1.669 µs | 1.669 µs | 1.669 µs |
| holdout-puzzles2_17_clue | check | 1.671 µs | 1.669 µs | 1.669 µs | 1.670 µs | 1.669 µs | 1.670 µs | 1.669 µs | 1.670 µs | 1.669 µs |
| holdout-puzzles3_magictour_top1465 | first | 4.634 µs | 4.634 µs | 4.634 µs | 4.633 µs | 4.633 µs | 4.633 µs | 4.633 µs | 4.633 µs | 4.632 µs |
| holdout-puzzles3_magictour_top1465 | check | 7.466 µs | 7.465 µs | 7.466 µs | 7.466 µs | 7.465 µs | 7.466 µs | 7.466 µs | 7.466 µs | 7.470 µs |
| holdout-puzzles4_forum_hardest_1905 | first | 12.375 µs | 12.375 µs | 12.375 µs | 12.374 µs | 12.371 µs | 12.375 µs | 12.375 µs | 12.375 µs | 12.374 µs |
| holdout-puzzles4_forum_hardest_1905 | check | 24.357 µs | 24.358 µs | 24.360 µs | 24.359 µs | 24.370 µs | 24.354 µs | 24.358 µs | 24.354 µs | 24.361 µs |
| holdout-puzzles5_forum_hardest_1905_11+ | first | 15.963 µs | 15.963 µs | 15.963 µs | 15.963 µs | 15.964 µs | 15.961 µs | 15.962 µs | 15.960 µs | 15.961 µs |
| holdout-puzzles5_forum_hardest_1905_11+ | check | 30.264 µs | 30.259 µs | 31.563 µs | 30.260 µs | 31.562 µs | 30.263 µs | 30.262 µs | 30.262 µs | 30.260 µs |
| holdout-puzzles6_forum_hardest_1106 | first | 21.858 µs | 21.855 µs | 23.286 µs | 21.854 µs | 23.284 µs | 21.856 µs | 21.854 µs | 21.855 µs | 21.855 µs |
| holdout-puzzles6_forum_hardest_1106 | check | 44.742 µs | 44.742 µs | 46.170 µs | 44.740 µs | 46.172 µs | 44.742 µs | 46.168 µs | 44.742 µs | 44.742 µs |
| holdout-puzzles7_serg_benchmark | first | 1.808 µs | 1.807 µs | 1.807 µs | 1.807 µs | 1.808 µs | 1.807 µs | 1.808 µs | 1.807 µs | 1.807 µs |
| holdout-puzzles7_serg_benchmark | check | 3.232 µs | 3.231 µs | 3.231 µs | 3.234 µs | 3.231 µs | 3.231 µs | 3.231 µs | 3.231 µs | 3.232 µs |
| holdout-puzzles8_gen_puzzles | first | 0.405 µs | 0.405 µs | 0.405 µs | 0.405 µs | 0.405 µs | 0.405 µs | 0.405 µs | 0.405 µs | 0.405 µs |
| holdout-puzzles8_gen_puzzles | check | 0.405 µs | 0.407 µs | 0.406 µs | 0.405 µs | 0.405 µs | 0.406 µs | 0.828 µs | 0.406 µs | 0.405 µs |
| synthetic-reserve | first | 1.813 µs | 1.813 µs | 3.250 µs | 1.813 µs | 3.248 µs | 1.814 µs | 1.816 µs | 1.814 µs | 1.813 µs |
| synthetic-reserve | check | 3.240 µs | 3.242 µs | 3.241 µs | 3.240 µs | 3.241 µs | 3.242 µs | 3.242 µs | 3.242 µs | 3.242 µs |
first baseline: 189.16 ms, +0.00% time savings, gcc-split-control: 189.15 ms, +0.01% time savings, gcc-pgo: 189.74 ms, -0.31% time savings, rust-pgo: 189.14 ms, +0.01% time savings, both-pgo: 189.73 ms, -0.30% time savings, bolt-control: 189.14 ms, +0.01% time savings, bolt: 189.15 ms, +0.00% time savings, clang-control: 189.13 ms, +0.02% time savings, cross-lto: 189.13 ms, +0.01% time savings
check baseline: 345.15 ms, +0.00% time savings, gcc-split-control: 345.13 ms, +0.01% time savings, gcc-pgo: 352.44 ms, -2.11% time savings, rust-pgo: 345.14 ms, +0.01% time savings, both-pgo: 352.49 ms, -2.13% time savings, bolt-control: 345.12 ms, +0.01% time savings, bolt: 347.57 ms, -0.70% time savings, clang-control: 345.12 ms, +0.01% time savings, cross-lto: 345.13 ms, +0.01% time savings
