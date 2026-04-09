/*
 * Estatísticas do grafo condicionadas à partição atual.
 *
 * Lê arestas (texto ou binário), remove duplicatas (min,max), constrói adjacências e:
 *   - conta triângulos internos por comunidade e triângulos “mistos” só entre dois rótulos
 *     (insularidade em objective.c);
 *   - numa passagem pelas arestas únicas: graus, dvk, arestas internas/corte e inter_edges.
 *
 * Requer que p->community[i] ∈ [0, num_communities) para todo vértice i.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "graph_stats.h"

#define BYTES_PER_EDGE (2 * sizeof(int32_t))

static int is_binary_file(const char *path) {
    const char *dot = strrchr(path, '.');
    return dot && strcmp(dot, ".bin") == 0;
}

static int parse_int(const char **pp, const char *end, int *out) {
    const char *p = *pp;

    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
        p++;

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

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (x < y)
        return -1;
    if (x > y)
        return 1;
    return 0;
}

static int cmp_pair(const void *a, const void *b) {
    const int *pa = (const int *)a;
    const int *pb = (const int *)b;
    if (pa[0] != pb[0])
        return pa[0] - pb[0];
    return pa[1] - pb[1];
}

static int edge_in_sorted_list(const int *adj, int len, int x) {
    int lo = 0, hi = len - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (adj[mid] == x)
            return 1;
        if (adj[mid] < x)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}

static void build_adj(int n, const int *pairs, size_t np, int **adj, const int *deg) {

    int *scratch = calloc((size_t)n, sizeof(int));

    for (size_t k = 0; k < np; k++) {
        int u = pairs[2 * k];
        int v = pairs[2 * k + 1];
        int pu = scratch[u]++;
        int pv = scratch[v]++;
        adj[u][pu] = v;
        adj[v][pv] = u;
    }
    free(scratch);

    for (int i = 0; i < n; i++) {
        int d = deg[i];
        if (d <= 1)
            continue;
        qsort(adj[i], (size_t)d, sizeof(int), cmp_int);
    }
}

/*
 * Triângulos: vértices u < v < w; internal_triangles[c] += 1 se os três em c;
 * cross_triangles[k][j] += 1 para triângulos com vértices apenas em k ∪ j e ambos os rótulos
 * presentes (2 vértices numa comunidade, 1 na outra). Três rótulos distintos: ignora.
 */
static void count_partition_triangles(int n, int **adj, const int *deg, const Partition *p,
                                      int C, long *internal_tri, long **cross_tri) {

    for (int c = 0; c < C; c++) {
        internal_tri[c] = 0;
        memset(cross_tri[c], 0, (size_t)C * sizeof(long));
    }

    for (int u = 0; u < n; u++) {
        const int *nu = adj[u];
        int du = deg[u];
        for (int i = 0; i < du; i++) {
            int v = nu[i];
            if (v <= u)
                continue;
            for (int j = i + 1; j < du; j++) {
                int w = nu[j];
                if (w <= v)
                    continue;
                if (!edge_in_sorted_list(adj[v], deg[v], w))
                    continue;

                int cu = p->community[u];
                int cv = p->community[v];
                int cw = p->community[w];

                if (cu == cv && cv == cw) {
                    internal_tri[cu]++;
                } else if (cu != cv && cv != cw && cu != cw) {
                    continue;
                } else {
                    int k2, j1;
                    if (cu == cv) {
                        k2 = cu;
                        j1 = cw;
                    } else if (cu == cw) {
                        k2 = cu;
                        j1 = cv;
                    } else {
                        k2 = cv;
                        j1 = cu;
                    }
                    cross_tri[k2][j1]++;
                    cross_tri[j1][k2]++;
                }
            }
        }
    }
}

/*
 * Preenche pairs com arestas únicas (u<v); retorna número de pares em *out_np.
 * buf pode ser NULL se file_size==0.
 */
static void collect_unique_edges(const char *buf, size_t file_size, int is_bin,
                                 int **out_pairs, size_t *out_np) {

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
            if (!parse_int(&cur, end, &u) || !parse_int(&cur, end, &v))
                break;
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

GraphStats compute_graph_stats(const char *edges_file, Partition *p) {

    int fd = open(edges_file, O_RDONLY);
    if (fd == -1) {
        printf("Error opening edges file\n");
        exit(1);
    }

    struct stat st;

    if (fstat(fd, &st) == -1) {
        printf("Error stating edges file\n");
        close(fd);
        exit(1);
    }

    size_t file_size = (size_t)st.st_size;
    const char *buf = NULL;

    if (file_size > 0) {
        buf = (const char *)mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);

        if (buf == MAP_FAILED) {
            printf("Error mmap edges file\n");
            close(fd);
            exit(1);
        }
    }

    close(fd);

    int n = p->n;
    int C = p->num_communities;

    int *pairs = NULL;
    size_t np = 0;
    const int is_bin = is_binary_file(edges_file);

    collect_unique_edges(buf, file_size, is_bin, &pairs, &np);

    if (buf != NULL && file_size > 0)
        munmap((void *)buf, file_size);

    int *degree = calloc((size_t)n, sizeof(int));
    for (size_t k = 0; k < np; k++) {
        int u = pairs[2 * k];
        int v = pairs[2 * k + 1];
        degree[u]++;
        degree[v]++;
    }

    int **adj = malloc((size_t)n * sizeof(int *));
    for (int i = 0; i < n; i++) {
        adj[i] = degree[i] > 0 ? malloc((size_t)degree[i] * sizeof(int)) : NULL;
    }
    build_adj(n, pairs, np, adj, degree);

    long *internal_tri = calloc((size_t)C, sizeof(long));
    long **cross_tri = malloc((size_t)C * sizeof(long *));
    for (int i = 0; i < C; i++)
        cross_tri[i] = calloc((size_t)C, sizeof(long));

    count_partition_triangles(n, adj, degree, p, C, internal_tri, cross_tri);

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);

    long *internal_edges = calloc((size_t)C, sizeof(long));
    long *degree_sum = calloc((size_t)C, sizeof(long));
    long *cut_edges = calloc((size_t)C, sizeof(long));
    int *community_size = calloc((size_t)C, sizeof(int));

    int **dvk = malloc((size_t)n * sizeof(int *));
    for (int i = 0; i < n; i++)
        dvk[i] = calloc((size_t)C, sizeof(int));

    long **inter_edges = malloc((size_t)C * sizeof(long *));
    for (int i = 0; i < C; i++)
        inter_edges[i] = calloc((size_t)C, sizeof(long));

    for (int i = 0; i < n; i++)
        community_size[p->community[i]]++;

    long m = 0;

    for (size_t k = 0; k < np; k++) {
        int u = pairs[2 * k];
        int v = pairs[2 * k + 1];

        int cu = p->community[u];
        int cv = p->community[v];

        dvk[u][cv]++;
        dvk[v][cu]++;

        if (cu == cv)
            internal_edges[cu]++;
        else {
            cut_edges[cu]++;
            cut_edges[cv]++;
            inter_edges[cu][cv]++;
            inter_edges[cv][cu]++;
        }
        m++;
    }

    free(pairs);

    for (int i = 0; i < n; i++)
        degree_sum[p->community[i]] += degree[i];

    GraphStats s;

    s.n = n;
    s.num_communities = C;
    s.m = m;
    s.degree = degree;
    s.internal_edges = internal_edges;
    s.degree_sum = degree_sum;
    s.cut_edges = cut_edges;
    s.community_size = community_size;
    s.dvk = dvk;
    s.inter_edges = inter_edges;
    s.internal_triangles = internal_tri;
    s.cross_triangles = cross_tri;

    return s;
}

void free_graph_stats(GraphStats *s) {

    for (int i = 0; i < s->n; i++)
        free(s->dvk[i]);

    free(s->dvk);

    for (int i = 0; i < s->num_communities; i++)
        free(s->inter_edges[i]);

    free(s->inter_edges);

    free(s->internal_triangles);

    for (int i = 0; i < s->num_communities; i++)
        free(s->cross_triangles[i]);
    free(s->cross_triangles);

    free(s->degree);
    free(s->internal_edges);
    free(s->degree_sum);
    free(s->cut_edges);
    free(s->community_size);
}
