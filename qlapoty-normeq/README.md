# Qlapoty norm-equation solver comparison

This benchmark uses **one shared arithmetic codebase** and two alternative
implementations of `qlapoti.c`. Both variants use the same build flags, solver
parameters, generated ideal inputs, measurement harness, and output checks.

## Source and parameters

Section 4.1 of *Qlapoti+ and More* compares the [upstream Qlapoty solver](https://github.com/qlapoty/Qlapoty/blob/d4aea0356a1ab3ca11900bd50dcd931c41acba29/C-implementation/src/quaternion/ref/generic/qlapoti.c) with the [optimized solver](variants/optimized/qlapoti.c).
The [baseline](variants/original/qlapoti.c) is byte-identical to the upstream file at that commit.
The filename comes from Qlapoti. The benchmark calls `quat_qlapoty()` in both builds.

These are the NIST Round 2 parameter sets. The corresponding values of
`QUAT_qlapoti_used_power_of_two` for levels 1, 3, and 5 are 246, 374, and 498.
This experiment measures the three changes together. Timing ratios depend on the host and compiler.

## Layout

```text
qlapoty-normeq/
  variants/
    original/qlapoti.c      # Upstream Qlapoty solver
    optimized/qlapoti.c     # Exactly three arithmetic optimizations
  src/                      # Shared arithmetic and precomputed parameters
  include/                  # Shared headers
  benchmark/                # Shared input generator, timing and correctness checks
  CMakeLists.txt
  bench_compare.sh
  qlapoti_original_vs_optimized.diff
  LICENSE, COPYING.LGPL, NOTICE
```

**The two `qlapoti.c` files are the only solver variants.** All other code and
data are shared between the two builds.

## Three optimizations

1. **Faster inversions**: compute the modular inverse of a machine-word
   multiplier using a word-sized inverse and a cached quotient. Larger
   inputs use the general inversion routine.
2. **Algebraic expansion**: expand the target into terms proportional to the
   multiplier and its inverse, and reuse invariant coefficients.
3. **CVP computation workspace**: reuse matrix products and rounded-division
   scratch integers. Determine the quotient sign directly from input signs.

The remainder of the solver is unchanged.

## Benchmark

Run the commands below from the `qlapoty-normeq/` directory with Bash, CMake 3.16 or later, a C11 compiler, the GMP development library, and Ninja or Make.

```sh
bash bench_compare.sh --iterations=300 --warmup=100 --rounds=3 --levels=lvl1,lvl3,lvl5
```

For a quick check, use five warmups and five timed calls per variant.

```sh
bash bench_compare.sh --iterations=5 --warmup=5 --rounds=1 --levels=lvl1,lvl3,lvl5
```

The script builds six `normeq_{original,optimized}_lvl{1,3,5}` targets from this
single source tree. On each round it runs both versions with the same random
seed, compares input and output digests, verifies every solution, and writes
paired timings in `results/*.csv`. Execution order alternates across rounds.
Input generation and output verification are outside the timed solver region.

## Compare the solver sources

Compare the two `qlapoti.c` files directly.

```sh
diff -u variants/original/qlapoti.c variants/optimized/qlapoti.c
```

The same changes are recorded in the following file.

```sh
less qlapoti_original_vs_optimized.diff
```

To check the patch, apply it to a temporary copy of the baseline and compare the result with the optimized file.

```sh
tmpdir=$(mktemp -d)
cp variants/original/qlapoti.c "$tmpdir/qlapoti.c"
patch -d "$tmpdir" -p1 < qlapoti_original_vs_optimized.diff
cmp "$tmpdir/qlapoti.c" variants/optimized/qlapoti.c
```

Original license and notices are preserved. Timings measured in a virtualized
or shared system can vary; repeated paired runs on a stable machine are advised.
