#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "graph_load.h"
#include "util.h"

#define BYTES_PER_EDGE (2 * sizeof(int32_t))

static int cmp_pair(const void *a, const void *b) {
    const int *pa = (const int *)a;
    const int *pb = (const int *)b;
    if (pa[0] != pb[0])
        return pa[0] - pb[0];
    return pa[1] - pb[1];
}

static int is_binary_file(const char *path) {
    const char *dot = strrchr(path, '.');
    return dot && strcmp(dot, ".bin") == 0;
}

static int is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/* Avança sobre espaços e linhas de comentário iniciadas por '#'. */
static const char *skip_space_and_comments(const char *p, const char *end) {
    for (;;) {
        while (p < end && is_space(*p))
            p++;
        if (p < end && *p == '#') {
            while (p < end && *p != '\n')
                p++;
            continue;
        }
        return p;
    }
}

static int parse_int(const char **pp, const char *end, int *out) {
    const char *p = skip_space_and_comments(*pp, end);
    if (p >= end || *p < '0' || *p > '9')
        return 0;
    int val = 0;
    while (p < end && *p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }
    *pp = p;
    *out = val;
    return 1;
}

static int rank_sorted(const int *orig, int n, int x) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (orig[mid] == x)
            return mid;
        if (orig[mid] < x)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

/*
 * Arestas únicas (u < v, sem laços) com endpoints nos IDs originais do ficheiro.
 * Texto: pares "u v" de inteiros não negativos; linhas iniciadas por '#' são ignoradas.
 */
static void collect_unique_edges_raw(const char *buf, size_t file_size, int is_bin, int **out_pairs, size_t *out_np) {

    size_t cap = 1024;
    int *pairs = malloc(cap * 2 * sizeof(int));
    size_t np = 0;

    if (is_bin && file_size > 0) {
        size_t num_edges = file_size / BYTES_PER_EDGE;
        const int32_t *eb = (const int32_t *)buf;
        for (size_t k = 0; k < num_edges; k++) {
            int u = (int)eb[2 * k];
            int v = (int)eb[2 * k + 1];
            if (u == v)
                continue;
            if (u > v) {
                int t = u;
                u = v;
                v = t;
            }
            if (np >= cap) {
                cap *= 2;
                pairs = realloc(pairs, cap * 2 * sizeof(int));
            }
            pairs[2 * np] = u;
            pairs[2 * np + 1] = v;
            np++;
        }
    } else if (buf) {
        const char *cur = buf;
        const char *end = buf + file_size;
        while (cur < end) {
            int u, v;
            if (!parse_int(&cur, end, &u) || !parse_int(&cur, end, &v)) {
                if (skip_space_and_comments(cur, end) < end)
                    fprintf(stderr,
                            "graph_load_edges_dense: aviso — token inválido após %zu aresta(s); "
                            "resto do ficheiro ignorado (IDs devem ser inteiros >= 0).\n",
                            np);
                break;
            }
            if (u == v)
                continue;
            if (u > v) {
                int t = u;
                u = v;
                v = t;
            }
            if (np >= cap) {
                cap *= 2;
                pairs = realloc(pairs, cap * 2 * sizeof(int));
            }
            pairs[2 * np] = u;
            pairs[2 * np + 1] = v;
            np++;
        }
    }

    qsort(pairs, np, 2 * sizeof(int), cmp_pair);

    size_t w = 0;
    for (size_t r = 0; r < np; r++) {
        if (w > 0 && pairs[2 * r] == pairs[2 * (w - 1)] && pairs[2 * r + 1] == pairs[2 * (w - 1) + 1])
            continue;
        pairs[2 * w] = pairs[2 * r];
        pairs[2 * w + 1] = pairs[2 * r + 1];
        w++;
    }
    np = w;

    *out_pairs = pairs;
    *out_np = np;
}

void graph_load_edges_dense(const char *path, int *out_n, int **out_edges, size_t *out_num, int **out_orig_ids) {

    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("graph_load_edges_dense: open");
        exit(1);
    }
    struct stat st;
    if (fstat(fd, &st) == -1) {
        perror("graph_load_edges_dense: fstat");
        close(fd);
        exit(1);
    }
    size_t file_size = (size_t)st.st_size;
    const char *buf = NULL;
    if (file_size > 0) {
        buf = (const char *)mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (buf == MAP_FAILED) {
            perror("graph_load_edges_dense: mmap");
            close(fd);
            exit(1);
        }
    }
    close(fd);

    const int is_bin = is_binary_file(path);
    int *pairs = NULL;
    size_t np = 0;

    collect_unique_edges_raw(buf, file_size, is_bin, &pairs, &np);

    if (buf != NULL && file_size > 0)
        munmap((void *)buf, file_size);

    if (np == 0 || pairs == NULL) {
        free(pairs);
        *out_n = 0;
        *out_edges = NULL;
        *out_num = 0;
        *out_orig_ids = NULL;
        return;
    }

    size_t nv = 2 * np;
    int *verts = malloc(nv * sizeof(int));
    for (size_t k = 0; k < np; k++) {
        verts[2 * k] = pairs[2 * k];
        verts[2 * k + 1] = pairs[2 * k + 1];
    }
    qsort(verts, nv, sizeof(int), cmp_int);

    int V = 0;
    for (size_t i = 0; i < nv; i++) {
        if (V == 0 || verts[i] != verts[V - 1])
            verts[V++] = verts[i];
    }

    int *orig = malloc((size_t)V * sizeof(int));
    memcpy(orig, verts, (size_t)V * sizeof(int));
    free(verts);

    for (size_t k = 0; k < np; k++) {
        int ru = rank_sorted(orig, V, pairs[2 * k]);
        int rv = rank_sorted(orig, V, pairs[2 * k + 1]);
        if (ru < 0 || rv < 0) {
            fprintf(stderr, "graph_load_edges_dense: vértice não encontrado no mapa (interno).\n");
            free(orig);
            free(pairs);
            exit(1);
        }
        pairs[2 * k] = ru;
        pairs[2 * k + 1] = rv;
    }

    *out_n = V;
    *out_edges = pairs;
    *out_num = np;
    *out_orig_ids = orig;
}

void graph_save_vertex_ids(const char *path, const int *orig_ids, int n) {

    FILE *f = fopen(path, "w");
    if (!f) {
        perror("graph_save_vertex_ids");
        exit(1);
    }
    for (int i = 0; i < n; i++)
        fprintf(f, "%d\n", orig_ids[i]);
    fclose(f);
}
