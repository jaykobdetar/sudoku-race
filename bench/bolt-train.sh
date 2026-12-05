#!/bin/bash
set -euo pipefail
control=$(realpath "${1:?control executable with symbols and --emit-relocs}")
training=$(realpath "${2:?training corpus (not validation or holdout)}")
output=$(realpath -m "${3:?new scratch folder}")
tools=$(realpath "${BOLT_BIN_DIR:?absolute path to the version-matched BOLT executable directory}")
cpuid="${CPU:-2}"
test ! -e "$output" || { printf '%s already exists\n' "$output" >&2; exit 2; }
mkdir -p "$output"
readelf -SW "$control" | grep ' \.rela.text ' > /dev/null
readelf -SW "$control" | grep ' \.symtab ' > /dev/null
export LC_ALL=C
"$tools/llvm-bolt" "$control" -o "$output/instrument" \
    --instrument --instrumentation-file="$output/profile.fdata" \
    --instrumentation-file-append-pid --instrumentation-binpath="$output/instrument" \
    --runtime-instrumentation-lib=libbolt_rt_instr.a \
    --sequential-disassembly > "$output/instrument.log" 2>&1
for name in solve check; do
   if [[ $name == solve ]]; then args=(--mode challenger); else args=(--check); fi
   taskset -c "$cpuid" "$control" "${args[@]}" < "$training" > "$output/$name.control"
   taskset -c "$cpuid" "$output/instrument" "${args[@]}" < "$training" > "$output/$name.instrument"
   cmp "$output/$name.control" "$output/$name.instrument"
done
profiles=("$output"/profile.fdata.*.fdata)
[[ "${#profiles[@]}" -eq 2 && -s "${profiles[0]}" && -s "${profiles[1]}" ]]
"$tools/merge-fdata" "${profiles[@]}" > "$output/merged.fdata"
test -s "$output/merged.fdata"
# Code-layout-only arm, with no optional function splitting or data reordering.
"$tools/llvm-bolt" "$control" -o "$output/optimized" \
    --data "$output/merged.fdata" --reorder-blocks=ext-tsp \
    --reorder-functions=hfsort+ --dyno-stats --sequential-disassembly \
    > "$output/optimize.log" 2>&1
for name in solve check; do
   if [[ $name == solve ]]; then args=(--mode challenger); else args=(--check); fi
   taskset -c "$cpuid" "$output/optimized" "${args[@]}" < "$training" > "$output/$name.optimized"
   cmp "$output/$name.control" "$output/$name.optimized"
done
sha256sum "$control" "$output/optimized" "$training"
