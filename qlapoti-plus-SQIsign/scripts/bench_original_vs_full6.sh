#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SOURCES_DIR="$ROOT/scripts/qlapoti_opt_bench_sources"

ITERATIONS=300
LEVELS="lvl1 lvl3 lvl5"
SQISIGN_BUILD_TYPE="ref"
BAD_PRIME="on"
RUN_NORMEQ=1
RUN_API_BENCH=1
VARIANTS="original full6 full6_pairing"
SEED_ARG="--seed={ 0x12345678, 0x9abcdef0, 0x0badcafe, 0xfeedface, 0x13579bdf, 0x2468ace0, 0x10203040, 0x50607080, 0x31415926, 0x27182818, 0xdeadbeef, 0xc001d00d }"
RESULTS_DIR=""

QLAPOTI_SRC="$ROOT/src/quaternion/ref/generic/qlapoti.c"
INTEGERS_SRC="$ROOT/src/quaternion/ref/generic/integers.c"
ID2ISO_H="$ROOT/src/id2iso/ref/include/id2iso.h"

ORIG_QLAPOTI="$SOURCES_DIR/qlapoti.original.c"
ORIG_INTEGERS="$SOURCES_DIR/integers.original.c"
CURRENT_QLAPOTI=""
CURRENT_INTEGERS=""
CURRENT_ID2ISO=""

usage() {
    cat <<EOF
Usage: $0 [options]

Compare the saved SQIsign/Qlapoti baseline against the optimized version.

Options:
  --iterations N          Benchmark repetitions, default: $ITERATIONS
  --levels LIST           Levels to run, default: "$LEVELS" (also accepts lvl1,lvl3,lvl5)
  --build-type TYPE       SQISIGN_BUILD_TYPE, default: $SQISIGN_BUILD_TYPE
  --bad-prime on|off      Enable QUAT_prods_of_bad_primes[0], default: $BAD_PRIME
  --seed ARG              Seed argument passed to benchmark/normeq
  --results-dir DIR       Output directory
  --skip-normeq           Do not run qlapoti_normeq benchmarks
  --skip-api              Do not run API keypair/sign/verify benchmarks
  -h, --help              Show this help

The benchmark always compares exactly three variants:
  original       the saved baseline sources, including the common endtype fix
  full6          Qlapoti+ with dynamic fixed-curve pairing computation
  full6_pairing  Qlapoti+ plus fixed E0 basis-pairing precomputation

The historical "full6" label is retained for the optimized bundle, which contains:
  1. multi-solution Qlapoti representative handling
  2. a q = 1 sum-of-two-squares quick solvability test
  3. fast Qlapoti normalization
  4. Qlapoti fast inversion / reduced inversion path
  5. a 2^c basis-scalar fast path
  6. a signing basis-matrix multiplication fast path
  7. early rejection of negative residual norm targets before modular,
     primality, and Cornacchia work
  8. direct M4 arithmetic and sign-only rounded-division correction
  9. one differential xADD for P+Q in fixed-basis Weil-pairing setup
The experimental word-sized small-prime division is excluded because it did
not provide a stable speedup in the full benchmark.

Simplified CVP is disabled in both optimized builds. The bad-prime prefilter
is enabled by default; pass --bad-prime off only for an explicit ablation.
EOF
}

die() {
    echo "error: $*" >&2
    exit 1
}

require_file() {
    [[ -f "$1" ]] || die "missing required file: $1"
}

restore_current_sources() {
    if [[ -n "$CURRENT_QLAPOTI" && -f "$CURRENT_QLAPOTI" ]]; then
        cp "$CURRENT_QLAPOTI" "$QLAPOTI_SRC"
    fi
    if [[ -n "$CURRENT_INTEGERS" && -f "$CURRENT_INTEGERS" ]]; then
        cp "$CURRENT_INTEGERS" "$INTEGERS_SRC"
    fi
    if [[ -n "$CURRENT_ID2ISO" && -f "$CURRENT_ID2ISO" ]]; then
        cp "$CURRENT_ID2ISO" "$ID2ISO_H"
    fi
}
trap restore_current_sources EXIT

while [[ $# -gt 0 ]]; do
    case "$1" in
        --iterations)
            ITERATIONS="$2"
            shift 2
            ;;
        --iterations=*)
            ITERATIONS="${1#*=}"
            shift
            ;;
        --levels)
            LEVELS="${2//,/ }"
            shift 2
            ;;
        --levels=*)
            LEVELS="${1#*=}"
            LEVELS="${LEVELS//,/ }"
            shift
            ;;
        --build-type)
            SQISIGN_BUILD_TYPE="$2"
            shift 2
            ;;
        --build-type=*)
            SQISIGN_BUILD_TYPE="${1#*=}"
            shift
            ;;
        --bad-prime)
            BAD_PRIME="$2"
            shift 2
            ;;
        --bad-prime=*)
            BAD_PRIME="${1#*=}"
            shift
            ;;
        --seed)
            SEED_ARG="$2"
            shift 2
            ;;
        --seed=*)
            SEED_ARG="${1#*=}"
            shift
            ;;
        --results-dir)
            RESULTS_DIR="$2"
            shift 2
            ;;
        --results-dir=*)
            RESULTS_DIR="${1#*=}"
            shift
            ;;
        --skip-normeq)
            RUN_NORMEQ=0
            shift
            ;;
        --skip-api)
            RUN_API_BENCH=0
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            die "unknown option: $1"
            ;;
    esac
done

[[ "$ITERATIONS" =~ ^[0-9]+$ ]] || die "--iterations must be a positive integer"
(( ITERATIONS > 0 )) || die "--iterations must be positive"
case "$BAD_PRIME" in
    on|off) ;;
    *) die "--bad-prime must be on or off" ;;
esac
for lvl in $LEVELS; do
    case "$lvl" in
        lvl1|lvl3|lvl5) ;;
        *) die "unsupported level: $lvl" ;;
    esac
done

if [[ -z "$RESULTS_DIR" ]]; then
    RESULTS_DIR="$ROOT/bench-results/original-vs-full6-pairing-${SQISIGN_BUILD_TYPE}-badprime-${BAD_PRIME}-$(date +%Y%m%d-%H%M%S)"
fi

for f in "$ORIG_QLAPOTI" "$ORIG_INTEGERS" "$QLAPOTI_SRC" "$INTEGERS_SRC" "$ID2ISO_H"; do
    require_file "$f"
done

JOBS="${JOBS:-}"
if [[ -z "$JOBS" ]]; then
    if command -v nproc >/dev/null 2>&1; then
        JOBS="$(nproc)"
    else
        JOBS=1
    fi
fi

mkdir -p "$RESULTS_DIR"
CURRENT_QLAPOTI="$(mktemp)"
CURRENT_INTEGERS="$(mktemp)"
CURRENT_ID2ISO="$(mktemp)"
cp "$QLAPOTI_SRC" "$CURRENT_QLAPOTI"
cp "$INTEGERS_SRC" "$CURRENT_INTEGERS"
cp "$ID2ISO_H" "$CURRENT_ID2ISO"

set_bad_prime_mode() {
    case "$BAD_PRIME" in
        on)
            perl -0pi -e 's/\.bad_primes_prod = (?:&ibz_const_one|&\(QUAT_prods_of_bad_primes\[0\]\)),/.bad_primes_prod = &(QUAT_prods_of_bad_primes[0]),/' "$ID2ISO_H"
            ;;
        off)
            perl -0pi -e 's/\.bad_primes_prod = (?:&ibz_const_one|&\(QUAT_prods_of_bad_primes\[0\]\)),/.bad_primes_prod = &ibz_const_one,/' "$ID2ISO_H"
            ;;
    esac
}

copy_variant_sources() {
    local variant="$1"
    case "$variant" in
        original)
            cp "$ORIG_QLAPOTI" "$QLAPOTI_SRC"
            cp "$ORIG_INTEGERS" "$INTEGERS_SRC"
            ;;
        full6|full6_pairing)
            cp "$CURRENT_QLAPOTI" "$QLAPOTI_SRC"
            cp "$CURRENT_INTEGERS" "$INTEGERS_SRC"
            ;;
    esac
    set_bad_prime_mode
}

variant_c_flags() {
    local variant="$1"
    case "$variant" in
        original)
            # dim2id2iso.c is shared by both builds, so explicitly restore its
            # old (1,1) biscalar path in the original variant.
            printf '%s\n' "-DQLAPOTI_Plus_DISABLE_SIMPLIFIED_CVP -DQLAPOTI_Plus_DISABLE_BASIS_SCALAR_POWER2 -DQLAPOTI_Plus_WEIL_BASIS_XADD_OPT=0 -DQLAPOTI_Plus_FIXED_E0_PAIRING_PRECOMP_OPT=0"
            ;;
        full6)
            # Qlapoti+ alone: retain the dynamic pairing so the third variant
            # measures only the fixed-pairing precomputation increment.
            printf '%s\n' "-DQLAPOTI_Plus_DISABLE_SIMPLIFIED_CVP -DQLAPOTI_Plus_DISABLE_WORD_PRIME_DIVISION -DQLAPOTI_Plus_SIGN_FAST_BASIS_MATRIX -DQLAPOTI_Plus_WEIL_BASIS_XADD_OPT=1 -DQLAPOTI_Plus_FIXED_E0_PAIRING_PRECOMP_OPT=0"
            ;;
        full6_pairing)
            printf '%s\n' "-DQLAPOTI_Plus_DISABLE_SIMPLIFIED_CVP -DQLAPOTI_Plus_DISABLE_WORD_PRIME_DIVISION -DQLAPOTI_Plus_SIGN_FAST_BASIS_MATRIX -DQLAPOTI_Plus_WEIL_BASIS_XADD_OPT=1 -DQLAPOTI_Plus_FIXED_E0_PAIRING_PRECOMP_OPT=1"
            ;;
    esac
}

build_targets() {
    local targets=()
    local lvl
    if (( RUN_API_BENCH )); then
        for lvl in $LEVELS; do
            targets+=("benchmark_$lvl")
        done
    fi
    if (( RUN_NORMEQ )); then
        for lvl in $LEVELS; do
            targets+=("sqisign_id2iso_benchmark_qlapoti_normeq_$lvl")
        done
    fi
    printf '%s\n' "${targets[@]}"
}

build_variant() {
    local variant="$1"
    local flags="$2"
    local build_dir="$ROOT/build-wsl-original-vs-full6-${SQISIGN_BUILD_TYPE}-${variant}-badprime-${BAD_PRIME}"
    mapfile -t targets < <(build_targets)
    (( ${#targets[@]} > 0 )) || die "nothing to build; both --skip-normeq and --skip-api were set"

    echo "===== configure $variant ====="
    cmake -S "$ROOT" -B "$build_dir" \
        -DSQISIGN_BUILD_TYPE="$SQISIGN_BUILD_TYPE" \
        -DCMAKE_BUILD_TYPE=Release \
        -DSQISIGN_BENCH_QLAPOTI=ON \
        -DCMAKE_C_FLAGS:STRING="$flags" \
        >"$RESULTS_DIR/${variant}.cmake.log" 2>&1

    echo "===== build $variant ====="
    cmake --build "$build_dir" --parallel "$JOBS" --target "${targets[@]}" \
        >"$RESULTS_DIR/${variant}.build.log" 2>&1
}

run_variant() {
    local variant="$1"
    local flags="$2"
    local build_dir="$ROOT/build-wsl-original-vs-full6-${SQISIGN_BUILD_TYPE}-${variant}-badprime-${BAD_PRIME}"
    local out="$RESULTS_DIR/${variant}.txt"
    local lvl

    {
        echo "variant=$variant"
        echo "iterations=$ITERATIONS"
        echo "levels=$LEVELS"
        echo "build_type=$SQISIGN_BUILD_TYPE"
        echo "bad_prime=$BAD_PRIME"
        echo "seed=$SEED_ARG"
        echo "c_flags=$flags"

        if (( RUN_NORMEQ )); then
            for lvl in $LEVELS; do
                echo "===== qlapoti_normeq $lvl ====="
                "$build_dir/src/id2iso/ref/$lvl/test/sqisign_id2iso_benchmark_qlapoti_normeq_$lvl" \
                    --iterations="$ITERATIONS" "$SEED_ARG"
            done
        fi

        if (( RUN_API_BENCH )); then
            for lvl in $LEVELS; do
                echo "===== benchmark $lvl ====="
                "$build_dir/apps/benchmark_$lvl" --iterations="$ITERATIONS" "$SEED_ARG"
            done
        fi
    } 2>&1 | tee "$out"
}

write_config() {
    cat >"$RESULTS_DIR/config.txt" <<EOF
iterations=$ITERATIONS
levels=$LEVELS
build_type=$SQISIGN_BUILD_TYPE
bad_prime=$BAD_PRIME
variants=$VARIANTS
seed=$SEED_ARG
run_normeq=$RUN_NORMEQ
run_api_bench=$RUN_API_BENCH
jobs=$JOBS

original_c_flags=$(variant_c_flags original)
full6_c_flags=$(variant_c_flags full6)
full6_pairing_c_flags=$(variant_c_flags full6_pairing)

original_sources:
  $ORIG_QLAPOTI
  $ORIG_INTEGERS

full6_sources:
  $QLAPOTI_SRC (snapshotted at benchmark start)
  $INTEGERS_SRC (snapshotted at benchmark start)

full6_pairing_sources:
  same optimized source snapshot as full6, with only fixed pairing precomputation enabled
EOF
}

write_summary() {
    local metrics="$RESULTS_DIR/metrics.csv"
    local comparison="$RESULTS_DIR/comparison.csv"
    local incremental="$RESULTS_DIR/pairing_increment.csv"
    local variant

    printf 'variant,bad_prime,build_type,level,metric,average,median,share,calls_per_run,unit,raw_file\n' >"$metrics"

    for variant in $VARIANTS; do
        local raw="$RESULTS_DIR/${variant}.txt"
        [[ -f "$raw" ]] || continue
        awk -v variant="$variant" \
            -v bad_prime="$BAD_PRIME" \
            -v build_type="$SQISIGN_BUILD_TYPE" \
            -v raw="$raw" '
            /^===== qlapoti_normeq / {
                level = $3
                next
            }
            /QLapoti took/ {
                printf "%s,%s,%s,%s,%s,%s,,,,%s,%s\n",
                    variant, bad_prime, build_type, level, "qlapoti_normeq", $3, "cycles", raw
                next
            }
            /^SQIsign_/ {
                level = $1
                sub(/^SQIsign_/, "", level)
                last_op = ""
                next
            }
            /^[[:space:]]+(keypair|sign|verify)[[:space:]]+\|/ {
                last_op = $1
                avg = ""; med = ""
                for (i = 1; i <= NF; i++) {
                    if ($i == "average") avg = $(i + 1)
                    if ($i == "median") med = $(i + 1)
                }
                printf "%s,%s,%s,%s,%s,%s,%s,,,%s,%s\n",
                    variant, bad_prime, build_type, level, last_op, avg, med, "megacycles", raw
                next
            }
            /^[[:space:]]+qlapoti[[:space:]]+\|/ {
                avg = ""; calls = ""; share = ""
                for (i = 1; i <= NF; i++) {
                    if ($i == "average") avg = $(i + 1)
                    if ($i == "calls/run") calls = $(i + 1)
                    if ($i == "share") share = $(i + 1)
                }
                sub(/%$/, "", share)
                printf "%s,%s,%s,%s,%s,%s,,%s,%s,%s,%s\n",
                    variant, bad_prime, build_type, level, last_op "_qlapoti", avg, share, calls, "megacycles", raw
                next
            }
        ' "$raw" >>"$metrics"
    done

    printf 'level,metric,original_average,variant,variant_average,faster_percent,unit,bad_prime,build_type\n' >"$comparison"
    awk -F, '
        NR == 1 { next }
        $1 == "original" {
            key = $4 "|" $5 "|" $10
            base[key] = $6
            next
        }
        $1 != "original" {
            key = $4 "|" $5 "|" $10
            if ((key in base) && base[key] + 0 > 0 && $6 + 0 > 0) {
                faster = (base[key] / $6 - 1.0) * 100.0
                printf "%s,%s,%s,%s,%s,%.2f,%s,%s,%s\n",
                    $4, $5, base[key], $1, $6, faster, $10, $2, $3
            }
        }
    ' "$metrics" >>"$comparison"

    printf 'level,metric,qlapoti_plus_average,variant,variant_average,faster_percent,unit,bad_prime,build_type\n' >"$incremental"
    awk -F, '
        NR == 1 { next }
        $1 == "full6" {
            key = $4 "|" $5 "|" $10
            base[key] = $6
            next
        }
        $1 == "full6_pairing" {
            key = $4 "|" $5 "|" $10
            if ((key in base) && base[key] + 0 > 0 && $6 + 0 > 0) {
                faster = (base[key] / $6 - 1.0) * 100.0
                printf "%s,%s,%s,%s,%s,%.2f,%s,%s,%s\n",
                    $4, $5, base[key], $1, $6, faster, $10, $2, $3
            }
        }
    ' "$metrics" >>"$incremental"
}

write_config

for variant in $VARIANTS; do
    flags="$(variant_c_flags "$variant")"
    copy_variant_sources "$variant"
    build_variant "$variant" "$flags"
    run_variant "$variant" "$flags"
done

write_summary

echo "Results written to: $RESULTS_DIR"
echo "Summary: $RESULTS_DIR/comparison.csv"
echo "Pairing increment: $RESULTS_DIR/pairing_increment.csv"
