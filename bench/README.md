# Reproduce the Ryzen benchmark

`native-timings.txt`, `native-count-timings.txt`, and `uniqueness-results.jsonl` are the measured results, not estimates. From the repository root, run `python3 bench/summarize-followup.py` to reconstruct the tables and verify the cross-checks.

To rerun on Linux x86-64, clone this repository with history (the replay reads the original builder from commit `27de70966a6fb193c862887bd79ae79b5d760f6d`) and obtain clean source checkouts of [fastdoku at 93250e4](https://github.com/rocketbombs/fastdoku/tree/93250e411ae862cded2a21f8ebd397882485458b) and [Tdoku at af42618](https://github.com/t-dillon/tdoku/tree/af426180dc53aef89b82868e7b3fdfcf42165654). No corpus or compiler products are included. Normalize each of the nine Sudoku members in Tdoku's `data.zip`: remove empty lines and lines beginning with `#`, retain only rows of 81 characters from `0123456789.`, replace `0` with `.`, and write LF endings. Save each file as its member basename plus `.txt`, and compare your SHA-256 digests with [corpora.json](corpora.json).

Pin to a quiet physical core. On the tested host the logical CPU number was 2. This protocol ran Rust 1.92.0 with matching LLVM 21 tools. Use the same compiler pair to repeat profile generation.

```sh
CPU=2 LLVM_PROFDATA=/path/to/llvm-profdata \
  bash bench/replay.sh /path/to/normalized-data /path/to/fastdoku
```

The replay creates `bench/scratch/` and can take an hour. Run it under a memory limit (the original used 512 MiB with swap disabled). It saves the logs separately from the original evidence. If another core is chosen, keep it the same for both solvers. The replay builds the historical first-solution configuration in a scratch copy using the supplied patch, uses the Linux translation of the upstream PGO recipe, and checks exact uniqueness classifications between both commands.
