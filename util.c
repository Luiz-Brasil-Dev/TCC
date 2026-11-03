#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "util.h"

int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (x < y)
        return -1;
    if (x > y)
        return 1;
    return 0;
}

int sorted_contains(const int *a, int len, int x) {
    int lo = 0, hi = len - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (a[mid] == x)
            return 1;
        if (a[mid] < x)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}

void degree_from_pairs(int n, const int *pairs, size_t np, int *deg) {
    memset(deg, 0, (size_t)n * sizeof(int));
    for (size_t k = 0; k < np; k++) {
        deg[pairs[2 * k]]++;
        deg[pairs[2 * k + 1]]++;
    }
}

/*
 * Cada aresta insere u em adj[v] e v em adj[u]; depois ordena cada lista para
 * busca binária e enumeração de triângulos.
 */
void build_sorted_adj(int n, const int *pairs, size_t np, int **adj, const int *deg) {

    int *fill = calloc((size_t)n, sizeof(int));
    if (!fill) {
        fprintf(stderr, "build_sorted_adj: falha ao alocar.\n");
        exit(1);
    }

    for (size_t k = 0; k < np; k++) {
        int u = pairs[2 * k];
        int v = pairs[2 * k + 1];
        adj[u][fill[u]++] = v;
        adj[v][fill[v]++] = u;
    }
    free(fill);

    for (int i = 0; i < n; i++) {
        if (deg[i] > 1)
            qsort(adj[i], (size_t)deg[i], sizeof(int), cmp_int);
    }
}

void join_path(char *out, size_t cap, const char *dir, const char *name) {

    size_t n = strlen(dir);
    if (n > 0 && dir[n - 1] == '/')
        snprintf(out, cap, "%s%s", dir, name);
    else
        snprintf(out, cap, "%s/%s", dir, name);
}
