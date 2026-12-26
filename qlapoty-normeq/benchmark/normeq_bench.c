// Standalone Qlapoty norm-equation solver benchmark.
// Input generation, solution checks, and instrumentation are outside the timed region.
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <quaternion.h>
#include <quaternion_data.h>
#include "normeq_params.h"
#include <rng.h>
#include <time.h>

static uint64_t read_ticks(void) {
#if defined(__x86_64__) || defined(__i386__)
    unsigned lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

static void seed_rng(uint64_t seed) {
    unsigned char material[48];
    for (unsigned j = 0; j < 6; ++j) {
        uint64_t val = splitmix64(&seed);
        for (unsigned k = 0; k < 8; ++k)
            material[j*8+k] = (unsigned char)(val >> (8*k));
    }
    randombytes_init(material, NULL, 256);
}

static uint64_t hash_text(uint64_t state, const char *s) {
    for (; *s; ++s) {
        state ^= (unsigned char)*s;
        state *= UINT64_C(1099511628211);
    }
    state ^= 255;
    return state * UINT64_C(1099511628211);
}
static uint64_t hash_integer(uint64_t state, const ibz_t *x) {
    char *str = mpz_get_str(NULL, 16, *x);
    if (!str) { fprintf(stderr,"Out of memory\n"); exit(3); }
    state = hash_text(state, str);
    free(str);
    return state;
}
static uint64_t hash_ideal(uint64_t state, const quat_left_ideal_t *x) {
    state = hash_integer(state, &x->norm);
    state = hash_integer(state, &x->lattice.denom);
    for (int i=0; i<4; ++i)
        for (int j=0; j<4; ++j)
            state = hash_integer(state, &x->lattice.basis[i][j]);
    return state;
}
static uint64_t hash_element(uint64_t state, const quat_alg_elem_t *x) {
    state=hash_integer(state,&x->denom);
    for (int j=0;j<4;++j) state=hash_integer(state,&x->coord[j]);
    return state;
}

// Adapted from the upstream norm-equation benchmark's algebraic output checks.
static int check_solution(const quat_alg_elem_t *mu1,
                          const quat_alg_elem_t *mu2,
                          const quat_alg_elem_t *theta,
                          const quat_alg_elem_t *small,
                          const quat_left_ideal_t *ideal) {
    int fail = 0;
    ibz_t n, expected;
    quat_alg_elem_t m1c,m2c,sc,cmp;
    quat_left_ideal_t smaller, I1, I2;
    ibz_init(&n);ibz_init(&expected);
    quat_alg_elem_init(&m1c);quat_alg_elem_init(&m2c);
    quat_alg_elem_init(&sc);quat_alg_elem_init(&cmp);
    quat_left_ideal_init(&smaller);quat_left_ideal_init(&I1);quat_left_ideal_init(&I2);
    fail |= !quat_lattice_contains(NULL,&ideal->lattice,small);
    quat_alg_conj(&sc,small);
    ibz_mul(&sc.denom,&sc.denom,&ideal->norm);
    quat_lideal_mul(&smaller,ideal,&sc,&QUATALG_PINFTY);
    fail |= !quat_lattice_contains(NULL,&smaller.lattice,mu1);
    fail |= !quat_lattice_contains(NULL,&smaller.lattice,mu2);
    ibz_sqrt_floor(&n,&QUATALG_PINFTY.p);
    fail |= !(ibz_cmp(&smaller.norm,&n)<0);
    quat_alg_conj(&m1c,mu1);
    ibz_mul(&m1c.denom,&m1c.denom,&smaller.norm);
    quat_lideal_mul(&I1,&smaller,&m1c,&QUATALG_PINFTY);
    quat_alg_mul(&cmp,mu2,&m1c,&QUATALG_PINFTY);
    fail |= !quat_alg_elem_equal(&cmp,theta);
    quat_alg_conj(&m2c,mu2);
    ibz_mul(&m2c.denom,&m2c.denom,&smaller.norm);
    quat_lideal_mul(&I2,&smaller,&m2c,&QUATALG_PINFTY);
    ibz_add(&n,&I1.norm,&I2.norm);
    ibz_pow(&expected,&ibz_const_two,QUAT_qlapoti_used_power_of_two);
    fail |= ibz_cmp(&expected,&n)!=0;
    quat_left_ideal_finalize(&I2);quat_left_ideal_finalize(&I1);
    quat_left_ideal_finalize(&smaller);
    quat_alg_elem_finalize(&cmp);quat_alg_elem_finalize(&sc);
    quat_alg_elem_finalize(&m2c);quat_alg_elem_finalize(&m1c);
    ibz_finalize(&expected);ibz_finalize(&n);
    return fail;
}

typedef struct {
    quat_left_ideal_t input;
    quat_alg_elem_t mu1,mu2,theta,small;
    int success;
} sample_t;

static unsigned long parse_unsigned(const char *str, const char *flag) {
    char *end = NULL;
    errno=0;
    unsigned long x=strtoul(str,&end,0);
    if (errno || *str=='\0' || *end || x==0) {
        fprintf(stderr,"Bad %s: %s\n",flag,str);exit(2);
    }
    return x;
}
static uint64_t parse_seed(const char *str) {
    char *end = NULL;
    errno=0;
    uint64_t x=strtoull(str,&end,0);
    if (errno || *str=='\0' || *end) { fprintf(stderr,"Bad seed: %s\n",str);exit(2); }
    return x;
}

int main(int argc,char **argv) {
    unsigned long iterations=100, warmup=100;
    uint64_t seed=UINT64_C(0x6d8fe2bc471a9053);
    int verify=1;
    for (int i=1;i<argc;++i) {
        if (!strncmp(argv[i],"--iterations=",13)) iterations=parse_unsigned(argv[i]+13,"iterations");
        else if (!strncmp(argv[i],"--warmup=",9)) warmup=parse_unsigned(argv[i]+9,"warmup");
        else if (!strncmp(argv[i],"--seed=",7)) seed=parse_seed(argv[i]+7);
        else if (!strcmp(argv[i],"--no-check")) verify=0;
        else if (!strcmp(argv[i],"--help")) {
            printf("Usage: %s [--iterations=N] [--warmup=N] [--seed=INTEGER] [--no-check]\n",argv[0]);
            return 0;
        } else { fprintf(stderr,"Unknown argument: %s\n",argv[i]);return 2; }
    }
    const size_t count=(size_t)iterations+(size_t)warmup;
    if (count>100000 || count<iterations) { fprintf(stderr,"Too many iterations\n");return 2; }
    seed_rng(seed);
    sample_t *items=calloc(count,sizeof(*items));
    if (!items) { perror("calloc");return 3; }
    for(size_t i=0;i<count;++i) {
        quat_left_ideal_init(&items[i].input);
        quat_alg_elem_init(&items[i].mu1);quat_alg_elem_init(&items[i].mu2);
        quat_alg_elem_init(&items[i].theta);quat_alg_elem_init(&items[i].small);
    }
    int failed=0, solver_failures=0;
    ibz_t norm;
    ibz_init(&norm);
    const int bitsize=2*ibz_bitsize(&QUATALG_PINFTY.p);
    uint64_t input_hash=UINT64_C(14695981039346656037);
    for(size_t i=0;i<count;++i) {
        if (!ibz_generate_random_prime(&norm,0,bitsize,QUAT_primality_num_iter) ||
            !quat_sampling_random_ideal_O0_given_norm(&items[i].input,&norm,1,
                &QUAT_represent_integer_params,&QUAT_prime_cofactor)) {
            fprintf(stderr,"Input generation failed at %zu\n",i);
            failed=1; goto cleanup;
        }
        input_hash=hash_ideal(input_hash,&items[i].input);
    }
    uint64_t ticks=0, output_hash=UINT64_C(14695981039346656037);
    for(size_t i=0;i<count;++i) {
        const uint64_t before=(i>=warmup)?read_ticks():0;
        items[i].success=quat_qlapoty(&items[i].mu1,&items[i].mu2,
            &items[i].theta,&items[i].small,&items[i].input,&QUATALG_PINFTY,
            QUAT_qlapoti_iteration_bound, QUAT_qlapoti_gen_bound_bits,
            QUAT_qlapoti_used_power_of_two,&QUAT_cornacchia_extended_params);
        if (i>=warmup) ticks+=read_ticks()-before;
        if (!items[i].success) solver_failures++;
    }
    if (verify) {
        for(size_t i=0;i<count;++i) {
            if (!items[i].success || check_solution(&items[i].mu1,&items[i].mu2,
                &items[i].theta,&items[i].small,&items[i].input)) {
                fprintf(stderr,"Incorrect result at %zu\n",i);
                failed=1;
                break;
            }
        }
    }
    for(size_t i=0;i<count;++i) {
        output_hash=hash_element(output_hash,&items[i].mu1);
        output_hash=hash_element(output_hash,&items[i].mu2);
        output_hash=hash_element(output_hash,&items[i].theta);
        output_hash=hash_element(output_hash,&items[i].small);
    }
    printf("iterations=%lu\n",iterations);
    printf("warmup=%lu\n",warmup);
    printf("seed=%" PRIu64 "\n",seed);
    printf("prime_bits=%d\n",ibz_bitsize(&QUATALG_PINFTY.p));
    printf("input_digest=%016" PRIx64 "\n",input_hash);
    printf("output_digest=%016" PRIx64 "\n",output_hash);
#if defined(__x86_64__) || defined(__i386__)
    printf("tick_unit=cycles\n");
#else
    printf("tick_unit=nanoseconds\n");
#endif
    printf("avg_ticks=%" PRIu64 "\n",ticks/iterations);
    printf("solver_failures=%d\n",solver_failures);
    printf("checked=%d\n",verify);
    printf("status=%s\n",failed||solver_failures?"FAIL":"PASS");
    if (solver_failures) failed=1;
cleanup:
    ibz_finalize(&norm);
    for(size_t i=0;i<count;++i) {
        quat_left_ideal_finalize(&items[i].input);
        quat_alg_elem_finalize(&items[i].mu1);quat_alg_elem_finalize(&items[i].mu2);
        quat_alg_elem_finalize(&items[i].theta);quat_alg_elem_finalize(&items[i].small);
    }
    free(items);
    return failed?1:0;
}
