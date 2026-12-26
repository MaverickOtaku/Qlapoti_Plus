# Qlapoti+ and More

This repository contains the C implementations and benchmarks for *Qlapoti+ and More: Optimizing Isogeny-based Signatures*. Each directory builds independently.

| Experiment | Source and instructions | What the comparison measures |
| --- | --- | --- |
| SQIsign | [qlapoti-plus-SQIsign](qlapoti-plus-SQIsign/README.md) | Qlapoti and Qlapoti+ in SQIsign |
| salt-PRISM | [qlapoti-plus-saltPRISM](qlapoti-plus-saltPRISM/README.md) | PRISM v2 and the Qlapoti+ implementation |
| Qlapoty, Section 4.1 | [qlapoty-normeq](qlapoty-normeq/README.md) | The combined effect of three Qlapoti+ optimizations on Qlapoty norm solving with NIST Round 2 parameters |

## Run the Section 4.1 comparison

From the repository root, run the following quick check with Bash, a C11 compiler, CMake, Make or Ninja, and the GMP development files installed.

```sh
bash qlapoty-normeq/bench_compare.sh --iterations=5 --warmup=5 --rounds=1 --levels=lvl1,lvl3,lvl5
```

For each level the script checks solutions, compares the two runs' input and output digests, and writes paired timings to `qlapoty-normeq/results/`. See the [benchmark instructions](qlapoty-normeq/README.md) for longer runs and the source comparison. These measurements cover the norm solver only. Key generation and signing are outside the timed region.

The Round 2 parameters are retained for historical reproducibility. Use the license and attribution files supplied in each directory.
