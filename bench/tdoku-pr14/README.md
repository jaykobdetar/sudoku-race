# Reproduce the Tdoku PR comparison

Use Python 3.11+, GNU C++, Clang 21.1.8 and a Linux x86-64 machine with AVX2. Get the nine normalized corpora and the recommended PGO fastdoku build using the [existing replay guide](../README.md). The fastdoku source revision is `93250e411ae862cded2a21f8ebd397882485458b`. Check out exact Tdoku PR head `e1098a55460bde68a1989ff27ea6c85d5572c5df` in a clean directory. The PR parent was `af426180dc53aef89b82868e7b3fdfcf42165654`.

Run from the Sudoku Race repository root. Set `PR`, `DATA`, and `FAST` to the PR checkout, normalized input directory and stock PGO fastdoku executable. Select a quiet CPU on your machine. These commands build the normal solver, the unmodified PR shared library and the native meter. The documented historical build used AVX2 without GFNI.

```bash
test "$(git -C "$PR" rev-parse HEAD)" = e1098a55460bde68a1989ff27ea6c85d5572c5df
test -z "$(git -C "$PR" status --porcelain --untracked-files=no)"
w=bench/scratch/tdoku-pr14
mkdir -p "$w"
python3 tools/build.py --static-tables --static-cover --fine --integrated \
  --work "$w/objects" --output "$w/sudoku"
clang++ -std=c++14 -O3 -march=native -fPIC -fno-exceptions -fno-rtti -shared \
  "$PR/src/solver_dpll_triad_simd.cc" "$PR/src/util.cc" -o "$w/libtdoku.so"
g++ -std=c++17 -O3 -march=native -Wl,--gc-sections -Wl,-z,noexecstack \
  bench/tdoku-pr14/meter.cpp "$w"/objects/solo-challenger-*.isolated.o \
  -pthread -ldl -lm -o "$w/meter"
python3 bench/tdoku-pr14/replay.py "$DATA" "$w/meter" "$w/libtdoku.so" \
  "$w/sudoku" "$FAST" "$w/run" --cpu 2
```

The replay hashes each corpus, obtains count labels from the executable, and compares their digests with the reference. It rotates the three reported arms over three laps. It verifies legal witnesses and unique-grid fingerprints before timing and verifies the stock fastdoku checksum. Each timed observation uses a complete warmup followed by the fastest of three complete passes on the selected CPU. For each arm and corpus, take the median `ns` from the three laps. Multiply by `grids` and sum to obtain the reported weighted time. Local results are written to a new `timings.jsonl` in the output directory.
