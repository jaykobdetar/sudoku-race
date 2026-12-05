# Optional profile-guided build

The ordinary build and its defaults are unchanged. To test a separately trained binary on an AVX2 Linux x86-64 machine, install neither packages nor downloaded profiles through this script: it uses GCC, Rust and a matching `llvm-profdata` already present on the machine. Check `rustc -vV` for Rust's LLVM version.

Supply a nonempty training corpus in solver input format. Ideally include a mix of simple, hard, unsatisfiable and multiple-solution boards, and do not benchmark on those same boards. The instrumented build exercises both first-solution and count-to-two paths, the alternative solvers, and the default race and bulk modes. The bulk training pass exercises the parent; forked workers that call `_exit` do not flush their profiles. Separate single-kernel passes ensure the kernels receive training counts. It needs at least two allowed physical cores; `--bulk` specifically uses separate cores. Take a memory limit appropriate to your machine; compiles are sequential.

```sh
python3 tools/pgo.py train.txt \
  --llvm-profdata /path/to/matching/llvm-profdata \
  --work /path/to/new-pgo-scratch --output ./sudoku-pgo
python3 tools/smoke.py ./sudoku-pgo
python3 tools/test_uniqueness.py ./sudoku-pgo
./sudoku-pgo --check < puzzles.txt
```

The trainer uses GCC instrumentation with atomic counters and Rust LLVM instrumentation. The instrumented executable explicitly links Rust's profiler runtime because the final link uses C++. GCC feedback is read from the raw profile directory; Rust profiles are merged with `llvm-profdata`. The feedback build fails on missing GCC files or changed compiler control flow. LLVM may warn about cold functions that were not covered; retain the diagnostic output and verify the result against the ordinary build. Do not reuse profiles after changing compiler versions, relevant code or options. The low-level `tools/build.py --pgo use --pgo-language gcc|rust|both` selects a per-language comparison from an already trained profile directory. Keep the same build work path for profile generation and use, and use new scratch for a new training corpus.

Measure on held-out inputs with the same CPU affinity, input order, build flags and correctness checks. A PGO run changes code layout and branch weights, not the solving algorithm.

For an unprofiled comparison that also matches GCC PGO's split C++ driver
link layout, add `--split-driver` to the ordinary integrated build command.
GCC-PGO uses this layout so each translation unit writes to the same stable
profile path in generation and use. Rust-only PGO keeps the ordinary layout.

A matching profiler wrapper or Rust component must make the profiler's
libraries available. If using an independently extracted `llvm-profdata`
linked against the Rust distribution's LLVM library, that can mean adding
`$(rustc --print sysroot)/lib` to `LD_LIBRARY_PATH` for the command.
