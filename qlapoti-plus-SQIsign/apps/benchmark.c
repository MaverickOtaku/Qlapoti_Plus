// SPDX-License-Identifier: Apache-2.0

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <inttypes.h>

#include <api.h>
#include <rng.h>
#include <bench.h>
#include <bench_test_arguments.h>
#if defined(TARGET_BIG_ENDIAN)
#include <tutil.h>
#endif

#ifdef SQISIGN_BENCH_QLAPOTI
void sqisign_bench_qlapoti_reset(void);
uint64_t sqisign_bench_qlapoti_cycles(void);
uint64_t sqisign_bench_qlapoti_calls(void);
#endif

#ifdef SQISIGN_BENCH_HOTSPOTS
void sqisign_hotspot_reset(void);
void sqisign_hotspot_report(const char *phase, size_t runs, uint64_t total_cycles);
#endif

#if defined(SQISIGN_BENCH_QLAPOTI) || defined(SQISIGN_BENCH_HOTSPOTS)
static uint64_t
print_bench_line(const char *name, const uint64_t *cycles_list, size_t count)
{
    uint64_t cycles = 0;
    for (size_t i = 0; i < count; ++i) {
        cycles += cycles_list[i];
    }

    uint64_t variance = 0;
    for (size_t i = 0; i < count; ++i) {
        int64_t off = cycles_list[i] - cycles / count;
        variance += off * off;
    }
    variance /= count;

    printf("  %-10s", name);
    printf(" | average %9" _FMT " | stddev %9" _FMT,
           _TRUNC(cycles / count),
           _TRUNC(ISQRT(variance)));
    printf(" | median %9" _FMT " | min %9" _FMT " | max %9" _FMT,
           _TRUNC(cycles_list[count / 2]),
           _TRUNC(cycles_list[0]),
           _TRUNC(cycles_list[count - 1]));
    printf("  (%s)\n", _UNIT);

    return cycles;
}
#endif

#ifdef SQISIGN_BENCH_QLAPOTI
static void
print_qlapoti_share(const char *name, uint64_t total_cycles, uint64_t qlapoti_cycles, uint64_t qlapoti_calls, size_t runs)
{
    double share = total_cycles ? (100.0 * (double)qlapoti_cycles / (double)total_cycles) : 0.0;
    printf("  %-10s", name);
    printf(" | average %9" _FMT " | calls/run %7.3lf | share %6.2lf%%\n",
           _TRUNC(qlapoti_cycles / runs),
           (double)qlapoti_calls / (double)runs,
           share);
}
#endif

void
bench(size_t runs)
{
    const size_t m_len = 32;
    const size_t sm_len = CRYPTO_BYTES + m_len;

    unsigned char *pkbuf = calloc(runs, CRYPTO_PUBLICKEYBYTES);
    unsigned char *skbuf = calloc(runs, CRYPTO_SECRETKEYBYTES);
    unsigned char *smbuf = calloc(runs, sm_len);
    unsigned char *mbuf = calloc(runs, m_len);

    unsigned char *pk[runs], *sk[runs], *sm[runs], *m[runs];
    for (size_t i = 0; i < runs; ++i) {
        pk[i] = pkbuf + i * CRYPTO_PUBLICKEYBYTES;
        sk[i] = skbuf + i * CRYPTO_SECRETKEYBYTES;
        sm[i] = smbuf + i * sm_len;
        m[i] = mbuf + i * m_len;
        if (randombytes(m[i], m_len))
            abort();
    }

    unsigned long long len;

    printf("%s (%zu iterations)\n", CRYPTO_ALGNAME, runs);

#ifdef SQISIGN_BENCH_HOTSPOTS
    uint64_t cycles1, cycles2;
    uint64_t cycles_list[runs];

    sqisign_hotspot_reset();
    for (size_t i = 0; i < runs; ++i) {
        cycles1 = cpucycles();
        crypto_sign_keypair(pk[i], sk[i]);
        cycles2 = cpucycles();
        cycles_list[i] = cycles2 - cycles1;
    }
    qsort(cycles_list, runs, sizeof(uint64_t), CMPFUNC);
    uint64_t keypair_cycles = print_bench_line("keypair", cycles_list, runs);
    sqisign_hotspot_report("keypair", runs, keypair_cycles);

    sqisign_hotspot_reset();
    for (size_t i = 0; i < runs; ++i) {
        cycles1 = cpucycles();
        len = sm_len;
        crypto_sign(sm[i], &len, m[i], m_len, sk[i]);
        if (len != sm_len)
            abort();
        cycles2 = cpucycles();
        cycles_list[i] = cycles2 - cycles1;
    }
    qsort(cycles_list, runs, sizeof(uint64_t), CMPFUNC);
    uint64_t sign_cycles = print_bench_line("sign", cycles_list, runs);
    sqisign_hotspot_report("sign", runs, sign_cycles);

    int ret;
    sqisign_hotspot_reset();
    for (size_t i = 0; i < runs; ++i) {
        cycles1 = cpucycles();
        len = m_len;
        ret = crypto_sign_open(m[i], &len, sm[i], sm_len, pk[i]);
        if (ret)
            abort();
        cycles2 = cpucycles();
        cycles_list[i] = cycles2 - cycles1;
    }
    qsort(cycles_list, runs, sizeof(uint64_t), CMPFUNC);
    uint64_t verify_cycles = print_bench_line("verify", cycles_list, runs);
    sqisign_hotspot_report("verify", runs, verify_cycles);
#elif defined(SQISIGN_BENCH_QLAPOTI)
    uint64_t cycles1, cycles2;
    uint64_t cycles_list[runs];
    uint64_t keypair_qlapoti_cycles;
    uint64_t keypair_qlapoti_calls;
    uint64_t sign_qlapoti_cycles;
    uint64_t sign_qlapoti_calls;

    sqisign_bench_qlapoti_reset();
    for (size_t i = 0; i < runs; ++i) {
        cycles1 = cpucycles();
        crypto_sign_keypair(pk[i], sk[i]);
        cycles2 = cpucycles();
        cycles_list[i] = cycles2 - cycles1;
    }
    keypair_qlapoti_cycles = sqisign_bench_qlapoti_cycles();
    keypair_qlapoti_calls = sqisign_bench_qlapoti_calls();
    qsort(cycles_list, runs, sizeof(uint64_t), CMPFUNC);
    uint64_t keypair_cycles = print_bench_line("keypair", cycles_list, runs);
    print_qlapoti_share("qlapoti", keypair_cycles, keypair_qlapoti_cycles, keypair_qlapoti_calls, runs);

    sqisign_bench_qlapoti_reset();
    for (size_t i = 0; i < runs; ++i) {
        cycles1 = cpucycles();
        len = sm_len;
        crypto_sign(sm[i], &len, m[i], m_len, sk[i]);
        if (len != sm_len)
            abort();
        cycles2 = cpucycles();
        cycles_list[i] = cycles2 - cycles1;
    }
    sign_qlapoti_cycles = sqisign_bench_qlapoti_cycles();
    sign_qlapoti_calls = sqisign_bench_qlapoti_calls();
    qsort(cycles_list, runs, sizeof(uint64_t), CMPFUNC);
    uint64_t sign_cycles = print_bench_line("sign", cycles_list, runs);
    print_qlapoti_share("qlapoti", sign_cycles, sign_qlapoti_cycles, sign_qlapoti_calls, runs);
#else
    BENCH_CODE_1(runs);
    crypto_sign_keypair(pk[i], sk[i]);
    BENCH_CODE_2("keypair");

    BENCH_CODE_1(runs);
    len = sm_len;
    crypto_sign(sm[i], &len, m[i], m_len, sk[i]);
    if (len != sm_len)
        abort();
    BENCH_CODE_2("sign");
#endif

#ifndef SQISIGN_BENCH_HOTSPOTS
    int ret;
    BENCH_CODE_1(runs);
    len = m_len;
    ret = crypto_sign_open(m[i], &len, sm[i], sm_len, pk[i]);
    if (ret)
        abort();
    BENCH_CODE_2("verify");
#endif

    free(pkbuf);
    free(skbuf);
    free(smbuf);
    free(mbuf);
}

int
main(int argc, char *argv[])
{
    uint32_t seed[12] = { 0 };
    int iterations = SQISIGN_TEST_REPS;
    int help = 0;
    int seed_set = 0;

#ifndef NDEBUG
    fprintf(stderr,
            "\x1b[31mIt looks like SQIsign was compiled with assertions enabled.\n"
            "This will severely impact performance measurements.\x1b[0m\n");
#endif

    for (int i = 1; i < argc; i++) {
        if (!help && strcmp(argv[i], "--help") == 0) {
            help = 1;
            continue;
        }

        if (!seed_set && !parse_seed(argv[i], seed)) {
            seed_set = 1;
            continue;
        }

        if (sscanf(argv[i], "--iterations=%d", &iterations) == 1) {
            continue;
        }
    }

    if (help || iterations <= 0) {
        printf("Usage: %s [--iterations=<iterations>] [--seed=<seed>]\n", argv[0]);
        printf("Where <iterations> is the number of iterations used for benchmarking; if not "
               "present, uses the default: %d)\n",
               iterations);
        printf("Where <seed> is the random seed to be used; if not present, a random seed is "
               "generated\n");
        return 1;
    }

    if (!seed_set) {
        randombytes_select((unsigned char *)seed, sizeof(seed));
    }

    print_seed(seed);

#if defined(TARGET_BIG_ENDIAN)
    for (int i = 0; i < 12; i++) {
        seed[i] = BSWAP32(seed[i]);
    }
#endif

    randombytes_init((unsigned char *)seed, NULL, 256);
    cpucycles_init();

    bench(iterations);

    return 0;
}
