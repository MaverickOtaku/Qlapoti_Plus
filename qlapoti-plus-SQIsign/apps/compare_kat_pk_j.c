#include "api.h"
#include <ec.h>
#include <fp2.h>
#include <stdio.h>
#include <string.h>
#include <verification.h>

static int
hex_value(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static int
read_next_pk(FILE *fp, unsigned char *pk)
{
    char line[8192];

    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "pk = ", 5) != 0)
            continue;

        const char *p = line + 5;
        for (size_t i = 0; i < CRYPTO_PUBLICKEYBYTES; i++) {
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
                p++;
            int hi = hex_value((unsigned char)p[0]);
            int lo = hex_value((unsigned char)p[1]);
            if (hi < 0 || lo < 0)
                return 0;
            pk[i] = (unsigned char)((hi << 4) | lo);
            p += 2;
        }
        return 1;
    }

    return 0;
}

int
main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s baseline.rsp optimized.rsp\n", argv[0]);
        return 2;
    }

    FILE *base = fopen(argv[1], "r");
    FILE *opt = fopen(argv[2], "r");
    if (!base || !opt) {
        fprintf(stderr, "could not open input files\n");
        return 2;
    }

    unsigned char pk_base[CRYPTO_PUBLICKEYBYTES];
    unsigned char pk_opt[CRYPTO_PUBLICKEYBYTES];
    unsigned count = 0;
    unsigned same_bytes = 0;
    unsigned same_j = 0;

    while (read_next_pk(base, pk_base)) {
        if (!read_next_pk(opt, pk_opt)) {
            fprintf(stderr, "optimized file ended early at pk %u\n", count);
            return 2;
        }

        public_key_t b, o;
        public_key_from_bytes(&b, pk_base);
        public_key_from_bytes(&o, pk_opt);

        fp2_t jb, jo;
        ec_j_inv(&jb, &b.curve);
        ec_j_inv(&jo, &o.curve);

        same_bytes += memcmp(pk_base, pk_opt, CRYPTO_PUBLICKEYBYTES) == 0;
        same_j += fp2_is_equal(&jb, &jo) != 0;
        count++;
    }

    unsigned extra = 0;
    while (read_next_pk(opt, pk_opt))
        extra++;

    printf("pk_count=%u\n", count);
    printf("pk_byte_equal=%u\n", same_bytes);
    printf("pk_j_equal=%u\n", same_j);
    printf("opt_extra_pk=%u\n", extra);

    fclose(base);
    fclose(opt);

    return (count > 0 && same_j == count && extra == 0) ? 0 : 1;
}
