#!/usr/bin/env bash
# Compare two norm-equation solver variants against matching inputs.
set -euo pipefail
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ITERS=300
WARMUP=100
ROUNDS=3
LEVELS=lvl1,lvl3,lvl5
JOBS=4
SKIP_BUILD=0
for arg in "$@"; do
  case "$arg" in
    --iterations=*) ITERS=${arg#*=} ;;
    --warmup=*) WARMUP=${arg#*=} ;;
    --rounds=*) ROUNDS=${arg#*=} ;;
    --levels=*) LEVELS=${arg#*=} ;;
    --jobs=*) JOBS=${arg#*=} ;;
    --skip-build) SKIP_BUILD=1 ;;
    --help|-h)
      echo 'Usage: bash bench_compare.sh [--iterations=300] [--warmup=100] [--rounds=3] [--levels=lvl1,lvl3,lvl5] [--jobs=4] [--skip-build]'
      exit 0 ;;
    *) echo "Unknown argument: $arg" >&2; exit 2 ;;
  esac
done
for value in "$ITERS" "$WARMUP" "$ROUNDS" "$JOBS"; do
  [[ "$value" =~ ^[1-9][0-9]*$ ]] || { echo 'Iterations, warmup, rounds and jobs must be positive integers' >&2; exit 2; }
done
LEVELS=${LEVELS//lvl/}
IFS=',' read -r -a lvls <<<"$LEVELS"
(( ${#lvls[@]} >= 1 )) || { echo 'At least one level is required' >&2; exit 2; }
for lev in "${lvls[@]}"; do
  [[ "$lev" == 1 || "$lev" == 3 || "$lev" == 5 ]] || { echo "Invalid level: $lev" >&2; exit 2; }
done

if (( !SKIP_BUILD )); then
  generator=()
  if command -v ninja >/dev/null 2>&1; then generator=(-G Ninja); fi
  cmake -S "$ROOT" -B "$ROOT/build" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release
  targets=()
  for lev in "${lvls[@]}"; do
    targets+=("normeq_original_lvl${lev}" "normeq_optimized_lvl${lev}")
  done
  cmake --build "$ROOT/build" --target "${targets[@]}" -j "$JOBS"
fi
mkdir -p "$ROOT/results"
filename="$ROOT/results/paired_$(date +%Y%m%d_%H%M%S)_$$.csv"
printf 'level,round,seed,unit,original_ticks,optimized_ticks,speedup,time_reduction_pct,input_digest,output_digest\n' > "$filename"

field() { awk -F= -v key="$2" '$1==key {print $2}' <<< "$1"; }
for lev in "${lvls[@]}"; do
  for ((r=1;r<=ROUNDS;r++)); do
    seed=$(( 123450000 + lev * 10000 + r ))
    if ((r%2)); then order=(original optimized); else order=(optimized original); fi
    origlog=''; optlog=''
    for variant in "${order[@]}"; do
      bin="$ROOT/build/normeq_${variant}_lvl${lev}"
      [[ -x "$bin" ]] || { echo "Missing executable $bin" >&2; exit 1; }
      echo "level=$lev round=$r variant=$variant n=$ITERS" >&2
      output=$("$bin" "--iterations=$ITERS" "--warmup=$WARMUP" "--seed=$seed")
      [[ "$(field "$output" status)" == 'PASS' ]] || { echo "$output" >&2; exit 1; }
      if [[ "$variant" == original ]]; then origlog=$output; else optlog=$output; fi
    done
    input_orig=$(field "$origlog" input_digest)
    input_opt=$(field "$optlog" input_digest)
    output_orig=$(field "$origlog" output_digest)
    output_opt=$(field "$optlog" output_digest)
    unit=$(field "$origlog" tick_unit)
    [[ "$input_orig" == "$input_opt" ]] || { echo 'Different input sequences' >&2;exit 1; }
    [[ "$output_orig" == "$output_opt" ]] || { echo 'Different output sequences' >&2;exit 1; }
    [[ "$unit" == "$(field "$optlog" tick_unit)" ]] || { echo 'Inconsistent timing units' >&2;exit 1; }
    b=$(field "$origlog" avg_ticks)
    o=$(field "$optlog" avg_ticks)
    [[ "$b" =~ ^[1-9][0-9]*$ && "$o" =~ ^[1-9][0-9]*$ ]] || { echo 'Invalid timing values' >&2;exit 1; }
    awk -v lev="$lev" -v r="$r" -v seed="$seed" -v u="$unit" -v b="$b" -v o="$o" -v ih="$input_orig" -v oh="$output_orig" 'BEGIN {printf "%s,%s,%s,%s,%s,%s,%.6f,%.3f,%s,%s\n",lev,r,seed,u,b,o,b/o,100*(1-o/b),ih,oh}' >> "$filename"
  done
done
echo "CSV: $filename"
cat "$filename"
