# Offline code layout study

The tested control is the same native solver, with its symbol table preserved and its final link retaining code relocations (`-Wl,--emit-relocs`). The ordinary build and control had byte-identical `.text` at the same virtual address. The post-link tool needs those records to move functions safely. The normal release can continue to strip symbols.

This run uses LLVM BOLT 19.1.1 instrumentation rather than `perf`: the host denied even unprivileged, same-process user-mode cycle and software-clock events. We did not change that policy or run privileged profiling. The profile combines one complete first-solution pass (`--mode challenger`) and one complete capped solution-count pass (`--check`) on a training-only puzzle list. The instrumented and rewritten binaries must match the original outputs byte for byte on training; evaluate on separate, fixed puzzles. The optimization arm uses ext-tsp basic-block layout and hfsort+ whole-function reordering. It does not switch off cancellation or change search policy. The matching control is the exact unoptimized input to BOLT, not the instrumented binary.

Run in a disposable, resource-capped folder, with BOLT and its matching instrumentation runtime available. From the repository root, build the matched unrewritten input with:

```sh
python3 tools/build.py --static-tables --static-cover --fine --integrated \
  --bolt-ready --output sudoku-relocs
```

Then from `bench/`:

```sh
CPU=2 BOLT_BIN_DIR=/path/to/llvm/bin \
  bash bolt-train.sh /path/to/unstripped-relocatable-sudoku /path/to/train.txt /path/to/new-scratch
```

There are separate output files for the raw instrumented profiles, merged edge counts, optimization logs and the original/rewritten executable. BOLT logs internal estimates (for example, estimated branch transitions); they are not measurements of throughput. Use native pinned paired timings for claims. On the pinned Ubuntu build `hfsort+` remains available but deprecated in favor of `cdsort`; result reproduction should retain the measured layout option.

The software profile uses Valgrind Callgrind's dynamic instruction references, not real cycles or hardware cache counters. Aggregating separate compiler clones of the same Rust function can help identify promising source paths. Static disassembly is a qualitative diagnostic and does not alone establish how often a spill executes or whether removing it would reduce wall time.

## Validation and diagnostic results

Both instrumented passes and the rewritten executable gave byte-identical answers to the control on all 59,516 training grids in both modes. The separately rewritten executable also passed the standard 524-answer solver smoke suite and 299 independent capped uniqueness checks. One configured control→rewrite pair is retained; none was selected on held-out timing. The BOLT 19.1.1 log recognized relocation mode and a non-empty execution profile for 119 of 1,343 functions, with 95 basic-block layouts modified. It warned of limited split-function support and 21 unanalyzed relocations; two functions with profile could not be optimized. Correctness checks are therefore important, and the existence of an optimized binary is not itself a speed result.

Callgrind profiled every 17th training row (3,501 puzzles), yielding 150,554,904 instruction references in first-solution mode and 264,447,418 in uniqueness mode, including process startup and I/O. These are fractions of dynamic instruction references (exclusive time is not measured):

| Function or source family | First solution | Uniqueness |
|---|---:|---:|
| Rust triad band elimination (two clones combined) | 38.37% | 65.97% |
| Rust strength-scalar full update | 19.88% | not in top 95% |
| C++ compact constraint filter | 5.29% | 9.80% |
| C ABI cancellation poll (body only) | 2.36% | 3.12% |

Use a disk copy of the unstripped control and `objdump -dC` to inspect the hotspots. A hot Rust band-elimination clone saves a live XMM register to the stack, issues `vzeroupper`, and calls the C++ cancellation poll through a register. The function also preserves vector state around recursive calls. These are concrete candidates for studying call boundaries and live state, but not proof that the compiler can omit the operations safely. Recursive calls and SysV's caller-saved vector registers can legitimately require those stores. No handwritten assembly was added. These percentages do not quantify pipeline stalls, branch mispredicts, cache misses, or the speed benefit of changing either call.
