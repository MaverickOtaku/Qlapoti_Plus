# PRISM C implementation with Qlapoti+

This anonymous artifact contains the PRISM v2 C implementation with the
Qlapoti+ optimizations and a reproducible benchmark that compares the optimized
implementation with the original PRISM v2 source snapshot.

The optimized implementation includes:

- multi-representative exploitation in extended Cornacchia;
- a quick solvability test for the `q = 1` sum-of-two-squares case;
- faster normalization of repeated `lambda * alpha_0` multiples;
- faster modular inversion by caching the inverse associated with `alpha_0`
  and updating it with the smaller `lambda` inverse;
- Qlapoti CVP arithmetic, workspace, and rejection-order improvements from the
  Qlapoti+ artifact;
- the PRISM-specific `non_diag=0` Cornacchia representative swap.

The Qlapoti+ source replacement is limited to
`src/quaternion/ref/generic/qlapoti.c` and
`src/quaternion/ref/generic/integers.c`. The optimized `normeq.c` starts from
the original PRISM file and adds only the `non_diag=0`, standard-order swap:
when necessary, it exchanges the Cornacchia representative `(x,y)` before
order conversion and primitivization so its parity matches the standard-order
basis. No Qlapoti+ changes from `id2iso`, signing, or pairing code are included
in this comparison.

## Artifact layout

- `src/`: directly buildable optimized PRISM implementation;
- `scripts/bench_original_vs_full6.sh`: main original-versus-optimized
  benchmark driver;
- `scripts/qlapoti_opt_bench_sources/`: fixed `original` and `opt` snapshots
  of `qlapoti.c`, `integers.c`, and `normeq.c`;
- the lower part of this file: the original PRISM README.

The three `original` snapshots are taken directly from the original PRISM v2
source archive. The benchmark driver copies the repository into
isolated temporary source trees and installs the selected snapshots there, so
it does not rewrite the working source tree.

## Requirements

Run the benchmark on Linux, or in WSL on Windows, with Bash, CMake, a C
toolchain, GNU Make, `rsync`, `sha256sum`, GMP, and the dependencies documented
in the original PRISM README below. The `asm` run uses the Broadwell
implementation and requires a compatible x86-64 processor.

## Quick benchmark reproduction

The main comparison benchmark is:

```bash
bash scripts/bench_original_vs_full6.sh \
  --iterations=300 \
  --rounds=1 \
  --seed=12345 \
  --levels=lvl1,lvl3,lvl5 \
  --impls=ref
```

The script compares exactly two variants under the same seed:

- `original`: the original PRISM `qlapoti.c`, `integers.c`, and `normeq.c`;
- `full6`: the Qlapoti+ `qlapoti.c` and `integers.c`, together with the
  original PRISM `normeq.c` plus the `non_diag=0` swap.

The historical label `full6` is retained for the optimized variant. The
Qlapoti norm-equation benchmark and the standalone `non_diag=0`
`quat_represent_integer` benchmark are enabled by default.

Results are written under
`bench-results/original-vs-full6-<timestamp>/`. The summary file
`comparison.tsv` reports:

```text
factor = original_megacycles / optimized_megacycles
```

A factor greater than `1` means the optimized variant is faster. Percentage
changes are not reported.


The standard reference and x86-64 assembly/GF runs are:

```bash
# Reference field arithmetic
bash scripts/bench_original_vs_full6.sh \
  --iterations=300 --rounds=1 --impls=ref

# Broadwell assembly/GF implementation
bash scripts/bench_original_vs_full6.sh \
  --iterations=300 --rounds=1 --impls=asm
```

### PRISM+ results
By applying Qlapoti+ and other optimizations to salt-Prism, we have

| Level | Operation | Reference Baseline | Reference Optimized | Reference Factor | Broadwell Baseline | Broadwell Optimized | Broadwell Factor |
|------:|:----------|-------------------:|--------------------:|-----------------:|-------------------:|--------------------:|-----------------:|
| 1 | Qlapoti | 6.36 | 4.13 | 1.54x | 4.17 | 2.44 | 1.71x |
| 1 | KeyGen | 24.94 | 22.88 | 1.09x | 14.34 | 12.31 | 1.17x |
| 1 | Sign | 38.68 | 30.65 | 1.26x | 27.14 | 18.71 | 1.45x |
| 1 | Verify | 7.67 | 7.86 | 0.98x | 3.49 | 3.44 | 1.01x |
| 3 | Qlapoti | 43.14 | 11.52 | 3.74x | 40.80 | 9.97 | 4.09x |
| 3 | KeyGen | 94.06 | 59.62 | 1.58x | 70.10 | 40.05 | 1.75x |
| 3 | Sign | 124.00 | 78.03 | 1.59x | 103.52 | 56.78 | 1.82x |
| 3 | Verify | 18.19 | 18.21 | 1.00x | 10.71 | 10.71 | 1.00x |
| 5 | Qlapoti | 31.55 | 10.19 | 3.10x | 29.52 | 8.68 | 3.40x |
| 5 | KeyGen | 127.34 | 106.31 | 1.20x | 85.96 | 64.77 | 1.33x |
| 5 | Sign | 193.68 | 144.21 | 1.34x | 148.16 | 98.02 | 1.51x |
| 5 | Verify | 34.15 | 34.20 | 1.00x | 18.92 | 18.80 | 1.01x |

To repeat both configurations five times with alternating execution order:

```bash
bash scripts/bench_original_vs_full6.sh \
  --iterations=300 --rounds=5 --impls=ref,asm
```

Useful shorter runs:

```bash
# Level 5 only
bash scripts/bench_original_vs_full6.sh \
  --iterations=100 --levels=lvl5 --impls=ref

# Skip the standalone Qlapoti norm-equation benchmark
bash scripts/bench_original_vs_full6.sh \
  --iterations=100 --levels=lvl5 --impls=ref --skip-normeq

# Skip the standalone non_diag=0 benchmark
bash scripts/bench_original_vs_full6.sh \
  --iterations=100 --levels=lvl5 --impls=ref --skip-represent-integer
```

For every selected reference implementation, the driver builds both variants,
runs the quaternion unit tests, alternates execution order between rounds, and
prints SHA-256 digests for all six source snapshots.

## Build the optimized source tree directly

The checked-in `src/` tree is the optimized variant:

```bash
cmake -S . -B build-ref \
  -DPRISM_BUILD_TYPE=ref \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-ref --parallel
ctest --test-dir build-ref
```



## Upstream sources

This implementation builds on the following public repositories:

- [PRISM-salt](https://github.com/mariascrs/PRISM_v2), containing the C implementations salty PRISM (accessed June 1, 2026).
- [Qlapoti](https://github.com/KULeuven-COSIC/Qlapoti), containing the SageMath
  and C implementations of Qlapoti (accessed June 1, 2026).
- [SQIsign](https://github.com/SQIsign/the-sqisign), containing the official
  SQIsign implementation (accessed June 1, 2026).

The corresponding upstream licensing and attribution files are retained in
this repo.

## Upstream licensing

This repo keeps the licensing and attribution files distributed
with the upstream SQIsign implementation and its third-party components.
See `PRISM_LICENSE`, `PRISM_NOTICE`,  `PRISM_README`, and `PRISM_COPYING.LGPL` for details.


