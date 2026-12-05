#!/bin/bash
set -euo pipefail
control=$(realpath "${1:?unstripped control}")
training=$(realpath "${2:?training data}")
output=$(realpath -m "${3:?new output directory}")
runtime=$(realpath "${VALGRIND_ROOT:?directory with unpacked Valgrind usr/}")
cpu=${CPU:-2}
test ! -e "$output"
mkdir -p "$output"
export VALGRIND_LIB="$runtime/usr/libexec/valgrind" LC_ALL=C
awk 'NR%17==1' "$training" > "$output/sample.txt"
for mode in solve check; do
    if [[ $mode == solve ]]; then args=(--mode challenger); else args=(--check); fi
    timeout 30s taskset -c "$cpu" "$runtime/usr/bin/valgrind.bin" --tool=callgrind \
      --dump-instr=yes --compress-pos=no --branch-sim=no \
      --callgrind-out-file="$output/$mode.callgrind" "$control" "${args[@]}" \
      < "$output/sample.txt" > /dev/null 2> "$output/$mode.log"
    "$runtime/usr/bin/callgrind_annotate" --threshold=95 "$output/$mode.callgrind" > "$output/$mode.annotated.txt"
done
