#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'USAGE'
Usage:
  bash scripts/bench_original_vs_full6.sh [--iterations=N] [--rounds=N]
      [--seed=N] [--levels=lvl1,lvl3,lvl5] [--impls=ref,asm]
      [--skip-normeq] [--skip-represent-integer]

Defaults:
  --iterations=300
  --rounds=1
  --seed=12345
  --levels=lvl1,lvl3,lvl5
  --impls=ref

The two variants come from six fixed snapshots under
scripts/qlapoti_opt_bench_sources/:
  original: qlapoti.original.c + integers.original.c + normeq.original.c
  full6:    qlapoti.opt.c      + integers.opt.c      + normeq.opt.c
They are copied into isolated temporary source trees, so this script does not
modify the repository. The Qlapoti norm-equation benchmark and the standalone
represent_integer benchmark for non_diag=0 are enabled by default. Use the
--skip-* flags only for explicit shorter runs.

The optimized normeq snapshot must retain the PRISM-specific non_diag=0,
standard-order Cornacchia swap before order conversion and primitivization.
USAGE
}

iterations=300
rounds=1
seed=12345
levels_csv="lvl1,lvl3,lvl5"
impls_csv="ref"
include_normeq=1
include_represent_integer=1

for arg in "$@"; do
    case "$arg" in
        --iterations=*) iterations="${arg#*=}" ;;
        --rounds=*) rounds="${arg#*=}" ;;
        --seed=*) seed="${arg#*=}" ;;
        --levels=*) levels_csv="${arg#*=}" ;;
        --impls=*) impls_csv="${arg#*=}" ;;
        --skip-normeq) include_normeq=0 ;;
        --skip-represent-integer) include_represent_integer=0 ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            echo "Unknown argument: $arg" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if ! [[ "$iterations" =~ ^[1-9][0-9]*$ ]]; then
    echo "--iterations must be a positive integer" >&2
    exit 2
fi
if ! [[ "$rounds" =~ ^[1-9][0-9]*$ ]]; then
    echo "--rounds must be a positive integer" >&2
    exit 2
fi
if ! [[ "$seed" =~ ^[0-9]+$ ]]; then
    echo "--seed must be a non-negative integer" >&2
    exit 2
fi
printf -v seed_arg -- \
    '--seed={ 0x%08x, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000 }' \
    "$seed"

IFS=',' read -r -a levels <<< "$levels_csv"
for level in "${levels[@]}"; do
    case "$level" in
        lvl1|lvl3|lvl5) ;;
        *)
            echo "Unsupported level: $level" >&2
            exit 2
            ;;
    esac
done

IFS=',' read -r -a impls <<< "$impls_csv"
for impl in "${impls[@]}"; do
    case "$impl" in
        ref|asm) ;;
        *)
            echo "Unsupported implementation: $impl" >&2
            exit 2
            ;;
    esac
done

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
sources_dir="$repo_root/scripts/qlapoti_opt_bench_sources"
initial_qlapoti_source="$sources_dir/qlapoti.original.c"
initial_integers_source="$sources_dir/integers.original.c"
initial_normeq_source="$sources_dir/normeq.original.c"
latest_qlapoti_source="$sources_dir/qlapoti.opt.c"
latest_integers_source="$sources_dir/integers.opt.c"
latest_normeq_source="$sources_dir/normeq.opt.c"
timestamp="$(date +%Y%m%d_%H%M%S)"
out_dir="$repo_root/bench-results/original-vs-full6-${timestamp}"
work_root="/tmp/prism_original_vs_full6_${timestamp}_$$"
raw_tsv="$(mktemp)"
summary_tsv="$out_dir/comparison.tsv"

for source in \
    "$initial_qlapoti_source" \
    "$initial_integers_source" \
    "$initial_normeq_source" \
    "$latest_qlapoti_source" \
    "$latest_integers_source" \
    "$latest_normeq_source"; do
    if [[ ! -f "$source" ]]; then
        echo "Missing benchmark source snapshot: $source" >&2
        exit 2
    fi
done

if ! grep -q "PRISM optimization for non_diag=0 and q=1" "$latest_normeq_source" ||
   ! grep -q "if (found && !non_diag && standard_order)" "$latest_normeq_source" ||
   ! grep -q "ibz_swap(&coeffs\\[1\\], &coeffs\\[0\\])" "$latest_normeq_source"; then
    echo "Optimized normeq snapshot is missing the required PRISM non_diag=0 swap" >&2
    exit 2
fi

mkdir -p "$out_dir" "$work_root"
trap 'rm -f "$raw_tsv"; rm -rf "$work_root"' EXIT

copy_variant() {
    local variant="$1"
    local qlapoti_source="$2"
    local integers_source="$3"
    local normeq_source="$4"
    local destination="$work_root/$variant"

    mkdir -p "$destination"
    rsync -a \
        --exclude '.git' \
        --exclude 'build*' \
        --exclude 'bench-results' \
        --exclude 'bench_results' \
        --exclude 'tmp' \
        --exclude 'qlapoti-plus-anonymous-paper-artifact-20260803' \
        --exclude 'qlapoti-plus-anonymous-paper-artifact-20260803.zip' \
        "$repo_root/" "$destination/"
    cp "$qlapoti_source" "$destination/src/quaternion/ref/generic/qlapoti.c"
    cp "$integers_source" "$destination/src/quaternion/ref/generic/integers.c"
    cp "$normeq_source" "$destination/src/quaternion/ref/generic/normeq.c"
}

cmake_type() {
    if [[ "$1" == "asm" ]]; then
        echo "broadwell"
    else
        echo "ref"
    fi
}

build_variant() {
    local variant="$1"
    local impl="$2"
    local source_dir="$work_root/$variant"
    local build_dir="$source_dir/build_$impl"
    local type
    type="$(cmake_type "$impl")"

    echo "==> Configuring $variant/$impl ($type)"
    cmake -S "$source_dir" -B "$build_dir" \
        -DPRISM_BUILD_TYPE="$type" \
        -DSQISIGN_BUILD_TYPE="$type" \
        -DCMAKE_BUILD_TYPE=Release

    for level in "${levels[@]}"; do
        echo "==> Building $variant/$impl benchmark_$level"
        cmake --build "$build_dir" --target "benchmark_$level" -j "$(nproc)"
        if (( include_normeq )); then
            cmake --build "$build_dir" \
                --target "prism_id2iso_benchmark_qlapoti_normeq_$level" \
                -j "$(nproc)"
        fi
        if (( include_represent_integer )); then
            cmake --build "$build_dir" \
                --target "prism_id2iso_benchmark_represent_integer_$level" \
                -j "$(nproc)"
        fi
    done

    if [[ "$impl" == "ref" ]]; then
        echo "==> Testing $variant quaternion implementation"
        cmake --build "$build_dir" --target prism_test_quaternion -j "$(nproc)"
        "$build_dir/src/quaternion/ref/generic/test/prism_test_quaternion"
    fi
}

run_normeq_variant() {
    local variant="$1"
    local impl="$2"
    local level="$3"
    local round="$4"
    local executable="$work_root/$variant/build_$impl/src/id2iso/ref/$level/test/prism_id2iso_benchmark_qlapoti_normeq_$level"
    local log="$out_dir/${variant}_${impl}_${level}_normeq_r${round}_${timestamp}.log"

    echo "==> Running $variant/$impl/$level/qlapoti round $round" >&2
    "$executable" --iterations="$iterations" "$seed_arg" | tee "$log" >&2

    awk -v variant="$variant" -v impl="$impl" -v level="$level" '
        /QLapoti took [0-9]+ cycles on average/ {
            printf "%s\t%s\t%s\tqlapoti\t%.6f\n", variant, impl, level, $3 / 1000000.0
        }
    ' "$log"
}

run_represent_integer_variant() {
    local variant="$1"
    local impl="$2"
    local level="$3"
    local round="$4"
    local mode="$5"
    local executable="$work_root/$variant/build_$impl/src/id2iso/ref/$level/test/prism_id2iso_benchmark_represent_integer_$level"
    local log="$out_dir/${variant}_${impl}_${level}_represent_${mode}_r${round}_${timestamp}.log"
    local mode_arg=()

    if [[ "$mode" == "diag" ]]; then
        mode_arg+=(--disable-non-diag)
    fi

    echo "==> Running $variant/$impl/$level/represent_$mode round $round" >&2
    "$executable" \
        --iterations="$iterations" \
        --orders=1 \
        --tests \
        "${mode_arg[@]}" \
        "$seed_arg" | tee "$log" >&2

    awk -v variant="$variant" -v impl="$impl" -v level="$level" -v mode="$mode" '
        /For order with q=1: [0-9]+ cycles on average/ {
            printf "%s\t%s\t%s\trepresent_%s\t%.6f\n", variant, impl, level, mode, $5 / 1000000.0
        }
    ' "$log"
}

run_variant() {
    local variant="$1"
    local impl="$2"
    local level="$3"
    local round="$4"
    local executable="$work_root/$variant/build_$impl/apps/benchmark_$level"
    local log="$out_dir/${variant}_${impl}_${level}_r${round}_${timestamp}.log"

    echo "==> Running $variant/$impl/$level round $round" >&2
    "$executable" --iterations="$iterations" "$seed_arg" | tee "$log" >&2

    awk -F'|' -v variant="$variant" -v impl="$impl" -v level="$level" '
        /keypair|sign|verify/ {
            metric=$1
            avg=$2
            gsub(/[[:space:]]/, "", metric)
            sub(/^[[:space:]]*average[[:space:]]+/, "", avg)
            sub(/[[:space:]].*$/, "", avg)
            print variant "\t" impl "\t" level "\t" metric "\t" avg
        }
    ' "$log"
}

echo "repo: $repo_root"
echo "iterations: $iterations"
echo "rounds: $rounds"
echo "seed: $seed"
echo "levels: ${levels[*]}"
echo "implementations: ${impls[*]}"
echo "results: $out_dir"
echo "source snapshots:"
sha256sum \
    "$initial_qlapoti_source" \
    "$initial_integers_source" \
    "$initial_normeq_source" \
    "$latest_qlapoti_source" \
    "$latest_integers_source" \
    "$latest_normeq_source"
echo

copy_variant \
    "original" "$initial_qlapoti_source" "$initial_integers_source" "$initial_normeq_source"
copy_variant \
    "full6" "$latest_qlapoti_source" "$latest_integers_source" "$latest_normeq_source"

for impl in "${impls[@]}"; do
    build_variant "original" "$impl"
    build_variant "full6" "$impl"
done

for impl in "${impls[@]}"; do
    for level in "${levels[@]}"; do
        for ((round = 1; round <= rounds; round++)); do
            if (( round % 2 == 1 )); then
                run_variant "original" "$impl" "$level" "$round" >> "$raw_tsv"
                run_variant "full6" "$impl" "$level" "$round" >> "$raw_tsv"
                if (( include_normeq )); then
                    run_normeq_variant "original" "$impl" "$level" "$round" >> "$raw_tsv"
                    run_normeq_variant "full6" "$impl" "$level" "$round" >> "$raw_tsv"
                fi
                if (( include_represent_integer )); then
                    run_represent_integer_variant "original" "$impl" "$level" "$round" "diag" >> "$raw_tsv"
                    run_represent_integer_variant "full6" "$impl" "$level" "$round" "diag" >> "$raw_tsv"
                fi
            else
                run_variant "full6" "$impl" "$level" "$round" >> "$raw_tsv"
                run_variant "original" "$impl" "$level" "$round" >> "$raw_tsv"
                if (( include_normeq )); then
                    run_normeq_variant "full6" "$impl" "$level" "$round" >> "$raw_tsv"
                    run_normeq_variant "original" "$impl" "$level" "$round" >> "$raw_tsv"
                fi
                if (( include_represent_integer )); then
                    run_represent_integer_variant "full6" "$impl" "$level" "$round" "diag" >> "$raw_tsv"
                    run_represent_integer_variant "original" "$impl" "$level" "$round" "diag" >> "$raw_tsv"
                fi
            fi
        done
    done
done

{
    printf "impl\tlevel\tmetric\toriginal_megacycles\toptimized_megacycles\tfactor\n"
    awk '
        {
            key = $2 "\t" $3 "\t" $4 "\t" $1
            total[key] += $5
            count[key]++
        }
        END {
            impl_count = split("'"${impls[*]}"'", impl_order, " ")
            level_count = split("'"${levels[*]}"'", level_order, " ")
            metric_count = split("keypair sign verify'"$([[ "$include_normeq" == 1 ]] && printf " qlapoti")$([[ "$include_represent_integer" == 1 ]] && printf " represent_diag")"'", metrics, " ")
            for (i = 1; i <= impl_count; i++) {
                impl = impl_order[i]
                for (l = 1; l <= level_count; l++) {
                    level = level_order[l]
                    for (m = 1; m <= metric_count; m++) {
                        metric = metrics[m]
                        initial_key = impl "\t" level "\t" metric "\toriginal"
                        latest_key = impl "\t" level "\t" metric "\tfull6"
                        if (!count[initial_key] || !count[latest_key]) {
                            continue
                        }
                        initial = total[initial_key] / count[initial_key]
                        latest = total[latest_key] / count[latest_key]
                        printf "%s\t%s\t%s\t%.3f\t%.3f\t%.3fx\n",
                            impl, level, metric, initial, latest,
                            initial / latest
                    }
                }
            }
        }
    ' "$raw_tsv"
} | tee "$summary_tsv"

echo
echo "Summary saved to: $summary_tsv"
