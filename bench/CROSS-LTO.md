# Experimental cross-language LTO for Sudoku Race

This isolated worktree started from the public 27de709 source. `tools/build.py` offers opt-in per-kernel modes to the existing build; the default remains unchanged. The C++/Rust boundary inside each kernel can be optimized without coalescing duplicate kernel symbol names. After LLD produces a native relocatable object, LLVM objcopy localizes all but the original public entry points; GNU binutils then resolve COMDAT groups and enforce that export list again. LLVM objcopy is needed because the installed GNU objcopy 2.42 rejected LLD's raw challenger ELF even though readelf showed a valid relocatable file. The rewritten ELF passed GNU group allocation. The front end, the shared cancellation implementation, and the executable's final link remain unchanged. In particular, this is **not** a claim that the cancellation callback itself is inlined.

- `--kernel-lto control`: Clang 21 and LLD 21, but separate C++ code generation and Rust's existing intra-language fat LTO.
- `--kernel-lto full`: same compiler pair, with Clang `-flto=full` and Rust `-Clto=fat -Clinker-plugin-lto`, full link-time optimization scoped to each partial link.
- `--kernel-lto off`: original GNU C++ / rustc release mode.

The build checks matching LLVM major versions. Clang/LLD 21.1.8 were extracted, not installed, from the signed Noble LLVM 21 archive. The recorded package identities are in [LTO-PROVENANCE.txt](LTO-PROVENANCE.txt). The build script does not download packages or install tools; it can use already installed versions. Rust 1.92 LLVM is 21.1.3. The flags pin the Clang target triple to rustc's native x86-64 Linux GNU target. GCC still handles the front end as in the release baseline.

Command in a disposable build cgroup (after obtaining matching Clang and LLD):

```sh
KERNEL_CLANGXX=clang++-21 KERNEL_LLD=ld.lld-21 KERNEL_OBJCOPY=llvm-objcopy-21 \
python3 tools/build.py --static-tables --static-cover --fine --integrated \
  --kernel-lto full --work .build/kernel-lto --output sudoku-lto
python3 tools/smoke.py ./sudoku-lto
python3 tools/test_uniqueness.py ./sudoku-lto
```

Changing `full` to `control` and using separate output/work paths makes the matched compiler comparison. In a two-direction C++/Rust probe, both ABI calls were visible in the control and both disappeared with full LTO. The [solver remarks](LTO-INLINES.tsv) separately identify which actual cross-language calls were inlined.

A synthetic probe shows mechanism, not a Sudoku speedup. For the solver, check the build logs, symbol allowlist, both end-to-end test suites, and held-out speed results before drawing a conclusion or suggesting a default change.
