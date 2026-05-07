#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reader.h"

typedef struct {
    int v;
    int c;
} VC;

static void chomp_line(char *s) {

    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r'))
        s[--len] = '\0';
}

/* Extrai inteiros da linha até encontrar '#' ou fim (até max ints). */
static void parse_line_ints(const char *line, int *out, int max, int *count_out) {

    const char *p = line;
    int n = 0;

    while (n < max && *p) {
        while (*p && isspace((unsigned char)*p))
            p++;
        if (*p == '\0' || *p == '#')
            break;
        char *end = NULL;
        long x = strtol(p, &end, 10);
        if (end == p)
            break;
        out[n++] = (int)x;
        p = end;
    }

    *count_out = n;
}

Partition load_partition(const char *filename) {

    FILE *f = fopen(filename, "r");

    if (!f) {
        fprintf(stderr, "Erro: não foi possível abrir \"%s\"\n", filename);
        exit(1);
    }

    enum { MODE_UNKNOWN, MODE_LEGACY, MODE_PAIR } mode = MODE_UNKNOWN;

    int *legacy = NULL;
    size_t n_legacy = 0;
    size_t cap_legacy = 0;

    VC *pairs = NULL;
    size_t np = 0;
    size_t cap_pairs = 1024;
    pairs = malloc(cap_pairs * sizeof(VC));

    char buf[65536];

    while (fgets(buf, sizeof(buf), f)) {
        chomp_line(buf);

        const char *start = buf;
        while (*start && isspace((unsigned char)*start))
            start++;
        if (*start == '\0' || *start == '#')
            continue;

        int ints[4];
        int nc;
        parse_line_ints(start, ints, 4, &nc);

        if (nc == 0)
            continue;

        if (mode == MODE_UNKNOWN) {
            if (nc == 1)
                mode = MODE_LEGACY;
            else if (nc == 2)
                mode = MODE_PAIR;
            else {
                fprintf(stderr,
                        "Erro: em \"%s\" cada linha deve ter 1 inteiro (formato antigo) ou 2 "
                        "(índice comunidade); primeira linha útil tem %d inteiro(s).\n",
                        filename, nc);
                free(pairs);
                free(legacy);
                fclose(f);
                exit(1);
            }
        }

        if (mode == MODE_LEGACY) {
            if (nc != 1) {
                fprintf(stderr,
                        "Erro: formato antigo (uma comunidade por linha) em \"%s\" — linha com %d "
                        "inteiro(s).\n",
                        filename, nc);
                free(pairs);
                free(legacy);
                fclose(f);
                exit(1);
            }
            if (n_legacy >= cap_legacy) {
                cap_legacy = cap_legacy ? cap_legacy * 2 : 256;
                legacy = realloc(legacy, cap_legacy * sizeof(int));
            }
            legacy[n_legacy++] = ints[0];
        } else {
            if (nc != 2) {
                fprintf(stderr,
                        "Erro: formato \"índice comunidade\" em \"%s\" — esperados 2 inteiros por linha, "
                        "lidos %d.\n",
                        filename, nc);
                free(pairs);
                fclose(f);
                exit(1);
            }
            if (np >= cap_pairs) {
                cap_pairs *= 2;
                pairs = realloc(pairs, cap_pairs * sizeof(VC));
            }
            pairs[np].v = ints[0];
            pairs[np].c = ints[1];
            np++;
        }
    }

    fclose(f);

    if (mode == MODE_UNKNOWN) {
        fprintf(stderr, "Erro: ficheiro vazio ou só comentários: \"%s\"\n", filename);
        free(pairs);
        free(legacy);
        exit(1);
    }

    if (mode == MODE_LEGACY) {

        free(pairs);

        int *community = malloc((size_t)n_legacy * sizeof(int));
        memcpy(community, legacy, n_legacy * sizeof(int));
        free(legacy);

        int maxC = -1;
        for (size_t i = 0; i < n_legacy; i++) {
            if (community[i] > maxC)
                maxC = community[i];
        }

        Partition p;
        p.community = community;
        p.n = (int)n_legacy;
        p.num_communities = maxC + 1;
        return p;
    }

    /* MODE_PAIR */

    free(legacy);

    if (np == 0) {
        fprintf(stderr, "Erro: sem pares índice/comunidade em \"%s\"\n", filename);
        free(pairs);
        exit(1);
    }

    int max_v = -1;
    for (size_t i = 0; i < np; i++) {
        if (pairs[i].v > max_v)
            max_v = pairs[i].v;
    }

    int n = max_v + 1;
    if ((size_t)n != np) {
        fprintf(stderr,
                "Erro: em \"%s\" esperados %d linhas \"índice comunidade\" (vértices 0..%d), lidas %zu.\n",
                filename, n, max_v, np);
        free(pairs);
        exit(1);
    }

    int *community = calloc((size_t)n, sizeof(int));
    unsigned char *seen = calloc((size_t)n, sizeof(unsigned char));
    int maxC = -1;

    for (size_t i = 0; i < np; i++) {
        int v = pairs[i].v;
        int c = pairs[i].c;
        if (v < 0 || v >= n) {
            fprintf(stderr, "Erro: índice de vértice %d fora de [0, %d] em \"%s\".\n", v, n - 1, filename);
            free(pairs);
            free(community);
            free(seen);
            exit(1);
        }
        if (seen[v]) {
            fprintf(stderr, "Erro: índice de vértice %d repetido em \"%s\".\n", v, filename);
            free(pairs);
            free(community);
            free(seen);
            exit(1);
        }
        seen[v] = 1;
        community[v] = c;
        if (c > maxC)
            maxC = c;
    }

    free(pairs);

    for (int i = 0; i < n; i++) {
        if (!seen[i]) {
            fprintf(stderr, "Erro: falta o vértice %d em \"%s\" (conjunto deve ser 0..%d).\n", i, filename,
                    n - 1);
            free(community);
            free(seen);
            exit(1);
        }
    }

    free(seen);

    Partition p;

    p.community = community;
    p.n = n;
    p.num_communities = maxC + 1;

    return p;
}

void free_partition(Partition *p) {

    free(p->community);
}
