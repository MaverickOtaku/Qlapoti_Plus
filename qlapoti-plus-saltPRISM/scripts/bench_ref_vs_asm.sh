#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'USAGE'
Usage:
  bash scripts/bench_ref_vs_asm.sh [--iterations=N] [--seed=N] [--levels=lvl1,lvl3,lvl5]

Defaults:
  --iterations=300
  --seed=12345
  --levels=lvl1,lvl3,lvl5

This compares PRISM_BUILD_TYPE=ref against PRISM_BUILD_TYPE=broadwell.
In this repository the broadwell build is the x86_64 ASM-optimized GF path.
USAGE
}

iterations=300
seed=12345
levels_csv="lvl1,lvl3,lvl5"

for arg in "$@"; do
    case "$arg" in
        --iterations=*)
            iterations="${arg#*=}"
            ;;
        --seed=*)
            seed="${arg#*=}"
            ;;
        --levels=*)
            levels_csv="${arg#*=}"
            ;;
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

if ! [[ "$seed" =~ ^[0-9]+$ ]]; then
    echo "--seed must be a non-negative integer" >&2
    exit 2
fi

IFS=',' read -r -a levels <<< "$levels_csv"
for level in "${levels[@]}"; do
    case "$level" in
        lvl1|lvl3|lvl5) ;;
        *)
            echo "Unsupported level: $level (expected lvl1, lvl3, or lvl5)" >&2
            exit 2
            ;;
    esac
done

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
out_dir="$repo_root/bench_results"
mkdir -p "$out_dir"

timestamp="$(date +%Y%m%d_%H%M%S)"
summary_tsv="$out_dir/ref_vs_asm_${timestamp}.tsv"

echo "repo: $repo_root"
echo "iterations: $iterations"
echo "seed: $seed"
echo "levels: ${levels[*]}"
echo "logs: $out_dir"
echo

build_variant() {
    local label="$1"
    local cmake_type="$2"
    local required="${3:-false}"
    local build_dir="$repo_root/build_${label}"

    echo "==> Configuring $label ($cmake_type)"
    # SQISIGN_BUILD_TYPE is also set because the top-level CMakeLists.txt
    # resets PRISM_BUILD_TYPE to ref when SQISIGN_BUILD_TYPE is undefined.
    cmake -S "$repo_root" -B "$build_dir" \
        -DPRISM_BUILD_TYPE="$cmake_type" \
        -DSQISIGN_BUILD_TYPE="$cmake_type" \
        -DCMAKE_BUILD_TYPE=Release

    for level in "${levels[@]}"; do
        echo "==> Building $label benchmark_$level"
        if cmake --build "$build_dir" --target "benchmark_$level" -j "$(nproc)"; then
            touch "$out_dir/.build_${label}_${level}_${timestamp}.ok"
        else
            rm -f "$out_dir/.build_${label}_${level}_${timestamp}.ok"
            echo "WARNING: failed to build $label benchmark_$level" >&2
            if [[ "$required" == "true" ]]; then
                exit 1
            fi
        fi
    done
}

run_benchmark() {
    local label="$1"
    local level="$2"
    local build_dir="$repo_root/build_${label}"
    local exe="$build_dir/apps/benchmark_$level"
    local log="$out_dir/${label}_${level}_${timestamp}.log"

    echo "==> Running $label $level" >&2
    "$exe" --iterations="$iterations" --seed="$seed" | tee "$log" >&2

    awk -F'|' -v label="$label" -v level="$level" '
        /keypair|sign|verify/ {
            metric=$1
            avg=$2
            gsub(/[[:space:]]/, "", metric)
            sub(/^[[:space:]]*average[[:space:]]+/, "", avg)
            sub(/[[:space:]].*$/, "", avg)
            print label "\t" level "\t" metric "\t" avg
        }
    ' "$log"
}

build_variant "ref" "ref" "true"
build_variant "asm" "broadwell" "false"

raw_tsv="$(mktemp)"
trap 'rm -f "$raw_tsv"' EXIT

for level in "${levels[@]}"; do
    if [[ -f "$out_dir/.build_ref_${level}_${timestamp}.ok" ]]; then
        run_benchmark "ref" "$level" >> "$raw_tsv"
    fi

    if [[ -f "$out_dir/.build_asm_${level}_${timestamp}.ok" ]]; then
        run_benchmark "asm" "$level" >> "$raw_tsv"
    else
        printf "asm\t%s\tkeypair\tBUILD_FAILED\n" "$level" >> "$raw_tsv"
        printf "asm\t%s\tsign\tBUILD_FAILED\n" "$level" >> "$raw_tsv"
        printf "asm\t%s\tverify\tBUILD_FAILED\n" "$level" >> "$raw_tsv"
    fi
done

{
    printf "level\tmetric\tref_megacycles\tasm_megacycles\tspeedup_ref_over_asm\tasm_change_percent\n"
    awk '
        {
            value[$2 "\t" $3 "\t" $1] = $4
        }
        END {
            metric_count = split("keypair sign verify", metrics, " ")
            level_count = split("'"${levels[*]}"'", level_order, " ")
            for (l = 1; l <= level_count; l++) {
                level = level_order[l]
                for (m = 1; m <= metric_count; m++) {
                    metric = metrics[m]
                    ref = value[level "\t" metric "\tref"]
                    asm = value[level "\t" metric "\tasm"]
                    if (ref == "" && asm == "") {
                        continue
                    }
                    if (ref == "") {
                        printf "%s\t%s\t%s\t%s\t%s\t%s\n", level, metric, "missing", asm, "n/a", "n/a"
                        continue
                    }
                    if (asm == "" || asm == "BUILD_FAILED") {
                        printf "%s\t%s\t%.3f\t%s\t%s\t%s\n", level, metric, ref, "build_failed", "n/a", "n/a"
                        continue
                    }
                    speedup = ref / asm
                    change = (asm / ref - 1.0) * 100.0
                    printf "%s\t%s\t%.3f\t%.3f\t%.3fx\t%+.1f%%\n", level, metric, ref, asm, speedup, change
                }
            }
        }
    ' "$raw_tsv"
} | tee "$summary_tsv"

echo
echo "Summary saved to: $summary_tsv"
