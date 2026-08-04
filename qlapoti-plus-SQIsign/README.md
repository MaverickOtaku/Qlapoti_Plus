# SQIsign C implementation with Qlapoti+

This anonymous artifact contains the SQIsign C implementation with the Qlapoti+
optimizations and a reproducible benchmark that compares the optimized
implementation with the saved Qlapoti baseline. Both variants include the same
documented endtype-table correctness fix, so the comparison isolates performance
changes rather than a known correctness discrepancy.

The optimized implementation includes:

- multi-solution exploitation in extended Cornacchia with optimized choices;
- quick solvability test for the `q = 1` sum-of-two-squares case;
- faster normalization of repeated `lambda * alpha_0` multiples;
- faster modular inversion by precomputing the inverse associated with
  `alpha_0` and updating it with a smaller `lambda` inversion;
- fast paths for the power-of-two basis scalar and signing basis-matrix
  operations;
- direct `M4 = 2*M2 - A^2 - B^2` arithmetic and sign-only rounded division;
- one differential `xADD(P,Q,P-Q)` instead of a full `(1,1)` biscalar
  multiplication when preparing fixed-basis Weil pairings;
- optimize the rejection order of negative target norms, modular checks, trial division, primality testing, and Cornacchia.

The historical benchmark label for Qlapoti+ without fixed-pairing
precomputation is `full6`; `full6_pairing` adds only that precomputation. The
experimental word-sized small-prime valuation path remains in the source for
ablation tests, but is excluded from `full6` because it did not provide a stable
end-to-end speedup. The simplified-CVP micro-optimization is also excluded
because standalone benchmarks showed only marginal or unstable benefit.

The `bad_primes_prod` prefilter is enabled by default in the comparison
benchmark. Pass `--bad-prime off` only for an explicit ablation.

## Artifact layout

- `src/`: implementation and level-specific precomputed data;
- `scripts/bench_original_vs_full6.sh`: main three-variant benchmark driver;
- `scripts/qlapoti_opt_bench_sources/`: saved baseline sources used by the
  driver;
- `SQIsign_README.md`: upstream SQIsign build and platform documentation.

## Requirements

Run the benchmark on Linux, or in WSL on Windows, with Bash, CMake, a C
toolchain, Perl, and the dependencies documented in `SQIsign_README.md`.
The `broadwell` build additionally requires a compatible x86-64 processor.

## Quick benchmark reproduction

The main comparison benchmark script is:

```bash
bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl1,lvl3,lvl5 --build-type ref
```

The script always compares exactly three variants under the same seed:
`original`, using the saved Qlapoti/Cornacchia baseline sources; `full6`, using
Qlapoti+ with dynamic fixed-curve pairing computation; and `full6_pairing`,
which differs from `full6` only by enabling the fixed `E0` basis-pairing
precomputation. It writes the comparisons against `original` to
`comparison.csv` and the isolated `full6`-to-`full6_pairing` result to
`pairing_increment.csv`, under
`bench-results/original-vs-full6-pairing-<build-type>-badprime-<on|off>-<timestamp>/`.

The standard reference and x86-64 assembly/GF runs are:

```bash
# reference field arithmetic; bad-prime filter is on by default
bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl1,lvl3,lvl5 --build-type ref

# x86-64 assembly/GF implementation; bad-prime filter is on by default
bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl1,lvl3,lvl5 --build-type broadwell
```

### Expected results

The exact cycle counts depend on the processor, compiler, operating system,
and CPU-frequency settings. The following speedup factors were measured on
the platform used for the paper; the factors are computed as
`Baseline / Optimized`.

| Level | Build | Qlapoti | KeyGen | Sign | Verify |
|------:|:------|--------:|-------:|-----:|-------:|
| 1 | Reference | 1.51x | 1.17x | 1.16x | 1.01x |
| 3 | Reference | 3.93x | 1.64x | 1.60x | 1.00x |
| 5 | Reference | 2.95x | 1.31x | 1.27x | 1.00x |
| 1 | Broadwell | 1.71x | 1.22x | 1.19x | 1.00x |
| 3 | Broadwell | 4.54x | 2.05x | 1.79x | 0.99x |
| 5 | Broadwell | 3.28x | 1.37x | 1.35x | 1.00x |


### Repeated measurements


```bash
for i in 1 2 3 4 5; do
  echo "===== round $i / 5: ref ====="
  bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl1,lvl3,lvl5 --build-type ref

  echo "===== round $i / 5: broadwell ====="
  bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl1,lvl3,lvl5 --build-type broadwell
done
```

Useful shorter runs:

```bash
# Only NIST level 5
bash scripts/bench_original_vs_full6.sh --iterations 500 --levels lvl5 --build-type ref

# Only API keypair/sign/verify benchmarks, skipping qlapoti_normeq
bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl5 --build-type ref --skip-normeq

# Only qlapoti_normeq, skipping API keypair/sign/verify benchmarks
bash scripts/bench_original_vs_full6.sh --iterations 300 --levels lvl5 --build-type ref --skip-api
```

Manual CMake commands for building the optimized source tree directly are:

```bash
cmake -S . -B build-ref -DSQISIGN_BUILD_TYPE=ref -DCMAKE_BUILD_TYPE=Release \
  -DSQISIGN_BENCH_QLAPOTI=ON -DCMAKE_C_FLAGS="-DQLAPOTI_DISABLE_SIMPLIFIED_CVP -DQLAPOTI_DISABLE_WORD_PRIME_DIVISION"
cmake --build build-ref --parallel

cmake -S . -B build-broadwell -DSQISIGN_BUILD_TYPE=broadwell -DCMAKE_BUILD_TYPE=Release \
  -DSQISIGN_BENCH_QLAPOTI=ON -DCMAKE_C_FLAGS="-DQLAPOTI_DISABLE_SIMPLIFIED_CVP -DQLAPOTI_DISABLE_WORD_PRIME_DIVISION"
cmake --build build-broadwell --parallel
```

After building manually, a single benchmark binary can be run, for example, as:

```bash
./build-ref/src/id2iso/ref/lvl5/test/sqisign_id2iso_benchmark_qlapoti_normeq_lvl5 --iterations=300
```
## Upstream sources

This implementation builds on the following public repositories:

- [Qlapoti](https://github.com/KULeuven-COSIC/Qlapoti), containing the SageMath
  and C implementations of Qlapoti (accessed June 1, 2026).
- [SQIsign](https://github.com/SQIsign/the-sqisign), containing the official
  SQIsign implementation (accessed June 1, 2026).

The corresponding upstream licensing and attribution files are retained in
this repository.

## Upstream licensing

This repository retains the licensing and attribution files distributed
with the upstream SQIsign implementation and its third-party components.
See `SQIsign_LICENSE`, `SQIsign_NOTICE`, and `SQIsign_COPYING.LGPL` for details.


