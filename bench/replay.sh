#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root/bench"
data=$(realpath "${1:?usage: replay.sh NORMALIZED_DATA FASTDOKU_SRC}")
fastsrc=$(realpath "${2:?pinned fastdoku source required}")
work="$PWD/scratch"
cpu="${CPU:-2}"
prof_tool="${LLVM_PROFDATA:-llvm-profdata}"
rounds=3
mkdir -p "$work/tmp"
export TMPDIR="$work/tmp" CARGO_BUILD_JOBS=1
mapfile -t files < <(find "$data" -maxdepth 1 -name 'puzzles[0-8]_*.txt' | sort)
test "${#files[@]}" -eq 9
head=$(git -C "$fastsrc" rev-parse HEAD)
test "$head" = 93250e411ae862cded2a21f8ebd397882485458b
test -z "$(git -C "$fastsrc" status --porcelain --untracked-files=no)"
# Build the exact two source configurations used in the measurement.
args=(--static-tables --static-cover --fine --integrated)
python3 "$root/tools/build.py" "${args[@]}" --single-core-polls --work "$work/solver-objects" --output "$work/sudoku"
mkdir -p "$work/predecessor"
cp -r "$root/src" "$root/tools" "$root/variants" "$work/predecessor/"
# Use the build script from the published first benchmark, not newer optional flags.
git -C "$root" show 27de70966a6fb193c862887bd79ae79b5d760f6d:tools/build.py > "$work/predecessor/tools/build.py"
(cd "$work/predecessor" && git apply --check "$root/bench/first-solver-baseline.patch" && git apply "$root/bench/first-solver-baseline.patch")
python3 "$work/predecessor/tools/build.py" "${args[@]}" --work "$work/first-objects" --objects-only
g++ -std=c++17 -O3 -march=native -Wl,--gc-sections -Wl,-z,noexecstack match.cpp "$root/src/cancellation.cpp" "$work"/first-objects/challenger-*.isolated.o -pthread -ldl -lm -o "$work/first"
g++ -std=c++17 -O3 -march=native -Wl,--gc-sections -Wl,-z,noexecstack count-match.cpp "$root/src/cancellation.cpp" "$work"/solver-objects/challenger-*.isolated.o -pthread -ldl -lm -o "$work/count"
g++ -std=c++17 -O3 -march=native verify_uniqueness.cpp "$root/oracle.cpp" -o "$work/exact-cover"
test ! -e "$work/profiles/merged.profdata" || { echo 'Remove or rename bench/scratch before replaying again.' >&2; exit 1; }
mkdir -p "$work/profiles"
export CARGO_TARGET_DIR="$work/fast-build" RUSTFLAGS="-Ctarget-cpu=native -Cprofile-generate=$work/profiles"
(cd "$fastsrc" && cargo build --release --locked --offline)
fast="$CARGO_TARGET_DIR/release/fastdoku"
export LLVM_PROFILE_FILE="$work/profiles/%p-%m.profraw"
train(){ taskset -c "$cpu" "$fast" bench "$data/$1.txt" "${@:2}"; }
train puzzles0_kaggle --rounds 2 --limit 20000 --engine triad
train puzzles1_unbiased --rounds 2 --limit 20000 --engine triad
train puzzles3_magictour_top1465 --rounds 3 --limit 2000 --engine triad
train puzzles6_forum_hardest_1106 --rounds 2 --limit 400 --engine triad
train puzzles0_kaggle --rounds 1 --limit 20000
train puzzles1_unbiased --rounds 1 --limit 20000
train puzzles2_17_clue --rounds 1 --limit 20000 --engine jcz
train puzzles7_serg_benchmark --rounds 1 --limit 10000 --engine jcz
"$prof_tool" merge -o "$work/profiles/merged.profdata" "$work"/profiles/*.profraw
export RUSTFLAGS="-Ctarget-cpu=native -Cprofile-use=$work/profiles/merged.profdata"
(cd "$fastsrc" && cargo build --release --locked --offline)
# Time the stock command and the public check commands before instrumenting the count path.
: > "$work/native-timings.txt"
for pass in 1 2 3; do
  for n in "${!files[@]}"; do
    f=${files[$(((n+pass-1)%9))]}
    us(){ printf 'pass=%s ours %s ' "$pass" "${f##*/}"; taskset -c "$cpu" "$work/first" "$f" "$rounds"; }
    them(){ printf 'pass=%s fastdoku ' "$pass"; taskset -c "$cpu" "$fast" bench "$f" --rounds "$rounds" --threads 1 --engine auto; }
    if (( (n+pass)%2 )); then { us; them; }; else { them; us; }; fi >> "$work/native-timings.txt"
  done
done
python3 check-compare.py "$data" "$work" "$fast" "$cpu"
mkdir -p "$work/count-src/src"
cp -a "$fastsrc"/{.cargo,Cargo.toml,Cargo.lock,build.rs} "$work/count-src/"
cp -a "$fastsrc/src/." "$work/count-src/src/"
python3 - "$work/count-src/src/main.rs" <<'PY'
from pathlib import Path
import sys
f=Path(sys.argv[1])
s=f.read_bytes()
k=b'fn main() {'
assert s.count(k)==1
f.write_bytes(s.replace(k,k+b'''
    let request: Vec<String> = std::env::args().collect();
    if request.len()==4 && request[1]=="bench-count-only" {
        return bench_count_only(&request[2],request[3].parse().unwrap());
    }
''')+b'\n'+Path('count-hook.rs').read_bytes())
PY
export CARGO_TARGET_DIR="$work/count-build"
(cd "$work/count-src" && cargo build --release --locked --offline)
for pass in 1 2 3; do
  for n in "${!files[@]}"; do
    f=${files[$(((n+pass-1)%9))]}
    us(){ printf 'pass=%s ours %s ' "$pass" "${f##*/}"; taskset -c "$cpu" "$work/count" "$f" "$rounds"; }
    them(){ printf 'pass=%s fastdoku %s ' "$pass" "${f##*/}"; taskset -c "$cpu" "$CARGO_TARGET_DIR/release/fastdoku" bench-count-only "$f" "$rounds"; }
    if (( (n+pass)%2 )); then { us; them; }; else { them; us; }; fi
  done
done > "$work/native-count-timings.txt"
python3 summarize-followup.py "$work"
