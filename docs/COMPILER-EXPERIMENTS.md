# Compiler optimization experiments

> Historical measurements. See [the timing correction and native rerun](COMPILER-TIMING-CORRECTION.md). Some elapsed timings below were quantized by CPython timeout polling; use the native rerun for small performance differences.
**Keep the existing default.** These are opt-in recipes, not default speedups. All binaries passed the same correctness checks; none showed a reproducible improvement overall on the held-out timing runs.

## Results on the Ryzen 7 5800X

Positive changes are slower. Each comparison uses its matched control. Times shown are the sums of per-dataset median process timings, normalized to one pass through each sample.

| Change | Uniqueness (control → variant) | First solution (control → variant) |
|---|---:|---:|
| GCC PGO | 345.13 → 352.44 ms (+2.12%) | 189.15 → 189.74 ms (+0.31%) |
| Rust PGO | 345.15 → 345.14 ms (flat) | 189.16 → 189.14 ms (flat) |
| GCC + Rust PGO | 345.13 → 352.49 ms (+2.13%) | 189.15 → 189.73 ms (+0.31%) |
| Cross-language LTO | 345.12 → 345.13 ms (flat) | 189.13 → 189.13 ms (flat) |
| BOLT layout | 345.12 → 347.57 ms (+0.71%) | 189.14 → 189.15 ms (flat) |

The GCC comparisons use an unprofiled C++ split-driver control so object naming/link layout does not confound feedback. LTO compares the same Clang/LLD build with and without cross-language optimization. LLVM confirmed that Rust inlined C++ `solve_linear_chart`, `solve_anchor_pair`, and `read_root_values`; larger grid helpers did not inline. BOLT compares an instrumented layout pass (ext-tsp and hfsort+) against the same unrewritten, relocation-enabled binary. PGO and LTO were not combined. BOLT was applied to the baseline, not stacked onto PGO.

There were 59,516 unique training grids, 23,980 unique validation grids, and 36,141 unique held-out public grids plus 313 older synthetic reserve grids independent of this training mix. Exact duplicate grids cannot cross the splits; related layouts may. Validation used five interleaved laps and holdout used nine. The tests used one pinned logical CPU and included parsing/printing; they are not bare kernel timing, cold interactive latency, or two-core throughput. Measuring these builds on one machine is not evidence for other chips or profile mixes. The full commands also passed the 524-answer solver suite and 299 independently counted test boards. Before timing, all arms returned identical first-solution and capped-count output for the comparison sets, and the counts were checked against an independent Algorithm X oracle.

See the [per-dataset timings](../bench/compiler-results/holdout.md), [validation samples](../bench/compiler-results/validation.csv), [holdout samples](../bench/compiler-results/holdout.csv), and [input manifest](../bench/compiler-results/input-manifest.json).

## Profiling and assembly

This PC denied unprivileged hardware and software perf events. I kept the kernel policy unchanged and used Callgrind as a software instruction-count diagnostic. On a 3,501-grid training-only sample, the Rust triad band-elimination functions accounted for **38.4%** of first-solution and **66.0%** of uniqueness instruction references. These are not hardware cycles. Disassembly showed vector saves around the shared cancellation callback and recursion; those saves alone do not demonstrate avoidable work. No handwritten assembly was added. A worthwhile next experiment would profile the hot loop with hardware counters on an authorized machine and test a cheaper cancellation-poll path before hand-coding instructions.

## Try it without changing the default

- [PGO instructions](../bench/PGO.md)
- [Cross-language LTO instructions](../bench/CROSS-LTO.md)
- [BOLT and Callgrind instructions](../bench/BOLT-METHOD.md)

For a replay, obtain the nine normalized files listed in [corpora.json](../bench/corpora.json), using the corpus preparation in the [benchmark guide](../bench/README.md). Compile the independent oracle and make separate training and test files:

```sh
g++ -std=c++17 -O3 -march=native bench/verify_uniqueness.cpp oracle.cpp -o /path/to/count-oracle
python3 bench/split-compiler-corpora.py /path/to/normalized /path/to/count-oracle /path/to/replay
# Build the variants using only /path/to/replay/data/training-mix.txt for profiling.
python3 bench/compare-compilers.py --work /path/to/replay --input holdout \
  --cpu 2 --laps 9 --repeat-min 35000 --log /path/to/replay/holdout.jsonl \
  baseline=/path/to/stock variant=/path/to/variant
python3 bench/report-compilers.py /path/to/replay/holdout.jsonl baseline
```

Use a memory-limited session and keep other benchmark/build jobs off the timed core. Leave out `--reserve` for this replay because the older synthetic reserve is not distributed. The public sample split, checks, and timing schedule are reproducible independently of that reserve.
