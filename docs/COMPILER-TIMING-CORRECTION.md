# Timing correction and native compiler rerun

The previous compiler study used CPython's timed subprocess wait inside the elapsed-time measurement. On this Linux/Python setup, that wait checked for exit with backoff up to 50 ms. The added delay appeared as two levels of solver performance. This was a measurement error, not evidence for a faster and slower solver mode.

I alternated the timed wait with a blocking wait, on the same pinned Ryzen 7 5800X core, binary, input and output sink. These are medians of eight runs per condition ([raw pairs](../bench/compiler-results/timeout-probe.csv)):

| Workload | Timed wait, elapsed | Blocking wait, elapsed | Timed / blocking child CPU |
|---|---:|---:|---:|
| Kaggle sample | 31.65 ms | 16.32 ms | 16.28 / 16.19 ms |
| Synthetic reserve | 113.82 ms | 64.20 ms | 63.97 / 64.04 ms |
| Forum 1106 | 815.73 ms | 781.06 ms | 780.92 / 780.67 ms |

The generated rows were close to a polling boundary, so not every repeated experiment showed both elapsed-time modes. The main CLI benchmark now uses a blocking wait for timed calls. Use an external watchdog for a hard run limit, for example `timeout -k 5s 20m python3 bench/compare-compilers.py …`. Timeouts remain on **untimed** validation and smoke tests. The earlier stock fastdoku first-solution match used timers inside the programs, and the earlier uniqueness CLI comparison did not use a timed subprocess wait; this correction does not retract those comparisons.

## Corrected comparison: time measured inside the binary

I linked each pinned Challenger object to [the same native harness](../bench/native-compilers.cpp). It parsed the grids before timing and recorded thread CPU time plus monotonic elapsed time inside the process. BOLT was trained and applied to that native executable itself using its unmodified baseline counterpart as control. This is a separate result from the earlier whole-CLI BOLT experiment. The benchmark used five paired laps and three rounds per cell, on nine held-out Tdoku samples and a 313-grid synthetic reserve. All solution checksums matched; the counts matched an independent exact-cover oracle.

| Variant vs. matched control | First-solution CPU time | Uniqueness CPU time |
|---|---:|---:|
| GCC PGO vs. unprofiled GCC split-driver control | 1.96% slower | 2.72% slower |
| Rust PGO vs. baseline | 0.44% faster | 0.11% slower |
| GCC + Rust PGO vs. GCC split-driver control | 1.69% slower | 2.69% slower |
| Cross-language LTO vs. same Clang/LLD build without it | 0.18% faster | 0.85% slower |
| BOLT vs. exactly the unrewritten linked harness | 0.48% faster | 0.07% faster |

These are the ratios of summed per-dataset medians. Rust PGO and BOLT first-solution results changed sign across individual laps. LTO's first-solution gain also changed sign; its uniqueness result was slower in all five laps. None of these compiler treatments replaced the normal build. [Native raw timings](../bench/compiler-results/native.csv) and the [summarizer](../bench/summarize-native-compilers.py) preserve the comparison. The Python parent can no longer make a solver look faster by reaping it earlier.

## Poll-free non-racing paths

The ordinary build now uses a dedicated poll-free Challenger for `--mode challenger`, `--check`, and the two independent `--bulk` workers. Actual races preserve the old polling kernels and their cancellation behavior. The [binary-level test](../tools/test_poll_paths.py) checks that the two Challenger objects expose separate entry points and that only the racing one depends on the poll callback. The solo, uniqueness, and bulk outputs matched the poll-enabled control byte for byte on 313 reserve grids. Both builds' racing paths passed independent validity checks as well.

In the new full executable with corrected elapsed timing, the comparable CLI runs used **0.27% less time** for solo first solutions and **0.48% less time** for uniqueness. The smaller first-solution change was not stable across all laps. The previously reported in-process gains of 0.80%/0.60% measured the kernel without CLI and startup work. Use `--single-core-polls` when building a matching poll-enabled control. The existing PGO/LTO experiments still use polling so their previous controls remain comparable.
