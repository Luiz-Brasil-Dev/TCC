/*
 * Estatísticas do grafo condicionadas à partição atual.
 *
 * O grafo das arestas é sempre denso (índices 0..n-1 por vértices distintos); ver graph_load.c.
 * compute_graph_stats_from_graph evita reler o ficheiro quando o grafo já está em memória.
 *
 * Lê arestas (texto ou binário), remove duplicatas (min,max), constrói adjacências e:
 *   - conta triângulos internos por comunidade e triângulos “mistos” só entre dois rótulos
 *     (filtro de insularidade no particionador);
 *   - numa passagem pelas arestas únicas: graus, dvk, arestas internas/corte e inter_edges.
 *
 * Rótulos p->community[i] < 0: vértice fora da partição (não contabilizado; arestas
 * incidentes ignoradas nas contagens; triângulos com tal vértice ignorados).
 * Caso contrário: [0, num_communities) como antes.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "graph_stats.h"
#include "graph_load.h"

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (x < y)
        return -1;
    if (x > y)
        return 1;
    return 0;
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

/* |{ta,tb,tc} ∩ N[v]| — vértices do triângulo na vizinhança fechada de v. */
static int tri_vertices_in_closed_neighborhood(int v, int ta, int tb, int tc, int **adj, const int *deg) {
    const int *av = adj[v];
    int dv = deg[v];
    int n = 0;
    if (ta == v || edge_in_sorted_list(av, dv, ta))
        n++;
    if (tb == v || edge_in_sorted_list(av, dv, tb))
        n++;
    if (tc == v || edge_in_sorted_list(av, dv, tc))
        n++;
    return n;
}

static void bump_tvk_for_internal_triangle(double **tvk, int ck, int tu, int tv, int tw, int **adj, const int *deg,
                                           int *work, size_t work_cap) {

    size_t m = 0;
    for (int i = 0; i < deg[tu]; i++)
        work[m++] = adj[tu][i];
    for (int i = 0; i < deg[tv]; i++)
        work[m++] = adj[tv][i];
    for (int i = 0; i < deg[tw]; i++)
        work[m++] = adj[tw][i];

    if (m > work_cap) {
        fprintf(stderr, "graph_stats: buffer de trabalho para tvk demasiado pequeno.\n");
        exit(1);
    }

    qsort(work, m, sizeof(int), cmp_int);
    size_t u = 0;
    for (size_t i = 0; i < m; i++) {
        if (i == 0 || work[i] != work[i - 1])
            work[u++] = work[i];
    }
    m = u;

    for (size_t i = 0; i < m; i++) {
        int x = (int)work[i];
        int overlap = tri_vertices_in_closed_neighborhood(x, tu, tv, tw, adj, deg);
        if (overlap > 0)
            tvk[x][ck] += (double)overlap;
    }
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
 * Arestas de C_k para C_j (u ∈ C_k, v ∈ C_j) em que v participa de um triângulo interno de C_j.
 */
static void count_cut_edges_to_internal_triangle_vertices(int n, int **adj, const int *deg, const Partition *p, int C,
                                                          long **cut_tri) {

    unsigned char *in_internal_tri = calloc((size_t)n, 1);
    if (!in_internal_tri) {
        fprintf(stderr, "graph_stats: falha ao alocar máscara de triângulos internos.\n");
        exit(1);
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

                if (cu < 0 || cv < 0 || cw < 0)
                    continue;

                if (cu == cv && cv == cw) {
                    in_internal_tri[u] = 1;
                    in_internal_tri[v] = 1;
                    in_internal_tri[w] = 1;
                }
            }
        }
    }

    for (int k = 0; k < C; k++)
        memset(cut_tri[k], 0, (size_t)C * sizeof(long));

    for (int u = 0; u < n; u++) {
        int cu = p->community[u];
        if (cu < 0)
            continue;

        const int *nu = adj[u];
        int du = deg[u];
        for (int i = 0; i < du; i++) {
            int v = nu[i];
            int cv = p->community[v];
            if (cv < 0 || cv == cu)
                continue;

            if (in_internal_tri[v])
                cut_tri[cu][cv]++;
        }
    }

    free(in_internal_tri);
}

/*
 * Triângulos: vértices u < v < w; internal_triangles[c] += 1 se os três em c;
 * cross_triangles[k][j] += 1 para triângulos com vértices apenas em k ∪ j e ambos os rótulos
 * presentes (2 vértices numa comunidade, 1 na outra). Três rótulos distintos: ignora.
 */
static void count_partition_triangles(int n, int **adj, const int *deg, const Partition *p, int C, long *internal_tri,
                                      long **cross_tri, double **tvk, int *tri_work, size_t tri_work_cap,
                                      AttractivityVariant attractivity) {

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

                if (cu < 0 || cv < 0 || cw < 0)
                    continue;

                if (cu == cv && cv == cw) {
                    int ck = cu;
                    internal_tri[ck]++;
                    bump_tvk_for_internal_triangle(tvk, ck, u, v, w, adj, deg, tri_work, tri_work_cap);
                } else if (cu != cv && cv != cw && cu != cw) {
                    continue;
                } else {
                    int k2, j1, singleton;
                    if (cu == cv) {
                        k2 = cu;
                        j1 = cw;
                        singleton = w;
                    } else if (cu == cw) {
                        k2 = cu;
                        j1 = cv;
                        singleton = v;
                    } else {
                        k2 = cv;
                        j1 = cu;
                        singleton = u;
                    }
                    cross_tri[k2][j1]++;
                    cross_tri[j1][k2]++;

                    /* A3: T={singleton}∪C_k2 com |T∩C_k2|=2 → contribui só em t_{singleton,k2}. */
                    if (attractivity == ATTRACTIVITY_A3) {
                        int overlap =
                            tri_vertices_in_closed_neighborhood(singleton, u, v, w, adj, deg);
                        if (overlap > 0)
                            tvk[singleton][k2] += (double)overlap;
                    }
                }
            }
        }
    }
}

/*
 * E_k = (1 / (n_k(n_k-1))) sum_{u!=v in C_k} 1/l(u,v); 0 se n_k <= 1 ou par desconectado.
 * BFS no subgrafo induzido por C_k (arestas só entre membros da comunidade).
 */
static void compute_community_efficiency(int n, int **adj, const int *deg, const Partition *p, int C,
                                         const int *community_size, double *community_efficiency) {

    for (int k = 0; k < C; k++)
        community_efficiency[k] = 0.0;

    int *members = malloc((size_t)n * sizeof(int));
    int *dist = malloc((size_t)n * sizeof(int));
    int *queue = malloc((size_t)n * sizeof(int));

    if (!members || !dist || !queue) {
        fprintf(stderr, "graph_stats: falha ao alocar buffers para eficiência comunitária.\n");
        free(members);
        free(dist);
        free(queue);
        exit(1);
    }

    for (int k = 0; k < C; k++) {
        int nk = community_size[k];
        if (nk <= 1)
            continue;

        int mcount = 0;
        for (int v = 0; v < n; v++) {
            if (p->community[v] == k)
                members[mcount++] = v;
        }

        double sum_inv = 0.0;

        for (int mi = 0; mi < mcount; mi++) {
            int src = members[mi];

            for (int v = 0; v < n; v++)
                dist[v] = -1;
            dist[src] = 0;

            int qh = 0;
            int qt = 0;
            queue[qt++] = src;

            while (qh < qt) {
                int u = queue[qh++];
                int du = dist[u];
                const int *nu = adj[u];
                int degu = deg[u];

                for (int i = 0; i < degu; i++) {
                    int w = nu[i];
                    if (p->community[w] != k)
                        continue;
                    if (dist[w] >= 0)
                        continue;
                    dist[w] = du + 1;
                    queue[qt++] = w;
                }
            }

            for (int mj = 0; mj < mcount; mj++) {
                int dst = members[mj];
                if (dst == src)
                    continue;
                int d = dist[dst];
                if (d > 0)
                    sum_inv += 1.0 / (double)d;
            }
        }

        community_efficiency[k] = sum_inv / ((double)nk * (double)(nk - 1));
    }

    free(members);
    free(dist);
    free(queue);
}

/*
 * Preenche GraphStats a partir de arestas únicas e adjacências já construídas (adj não é libertado aqui).
 * deg é copiado para s.degree; pairs não é libertado aqui (pertence ao chamador).
 */
static GraphStats fill_stats_from_partition_data(int n, const int *pairs, size_t np, int **adj, const int *deg,
                                                 Partition *p, AttractivityVariant attractivity) {

    int C = p->num_communities;

    int *degree = malloc((size_t)n * sizeof(int));
    memcpy(degree, deg, (size_t)n * sizeof(int));

    long *internal_tri = calloc((size_t)C, sizeof(long));
    long **cross_tri = malloc((size_t)C * sizeof(long *));
    long **cross_cut_tri = malloc((size_t)C * sizeof(long *));
    for (int i = 0; i < C; i++) {
        cross_tri[i] = calloc((size_t)C, sizeof(long));
        cross_cut_tri[i] = calloc((size_t)C, sizeof(long));
    }

    double **tvk = malloc((size_t)n * sizeof(double *));
    for (int i = 0; i < n; i++)
        tvk[i] = calloc((size_t)C, sizeof(double));

    int max_deg = 0;
    for (int i = 0; i < n; i++) {
        if (degree[i] > max_deg)
            max_deg = degree[i];
    }
    size_t tri_work_cap = (size_t)max_deg * 3 + 16;
    if (tri_work_cap < 16)
        tri_work_cap = 16;
    int *tri_work = malloc(tri_work_cap * sizeof(int));

    count_partition_triangles(n, adj, degree, p, C, internal_tri, cross_tri, tvk, tri_work, tri_work_cap,
                              attractivity);
    count_cut_edges_to_internal_triangle_vertices(n, adj, degree, p, C, cross_cut_tri);
    free(tri_work);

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

    int n_labeled = 0;
    for (int i = 0; i < n; i++) {
        int c = p->community[i];
        if (c >= 0) {
            n_labeled++;
            if (c < C)
                community_size[c]++;
        }
    }

    long m = 0;

    for (size_t k = 0; k < np; k++) {
        int u = pairs[2 * k];
        int v = pairs[2 * k + 1];

        int cu = p->community[u];
        int cv = p->community[v];

        if (cu < 0 || cv < 0)
            continue;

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

    for (int i = 0; i < n; i++) {
        int c = p->community[i];
        if (c >= 0 && c < C)
            degree_sum[c] += degree[i];
    }

    double *community_efficiency = calloc((size_t)C, sizeof(double));
    if (!community_efficiency) {
        fprintf(stderr, "graph_stats: falha ao alocar community_efficiency.\n");
        exit(1);
    }
    compute_community_efficiency(n, adj, degree, p, C, community_size, community_efficiency);

    GraphStats s;

    s.n = n;
    s.n_labeled = n_labeled;
    s.num_communities = C;
    s.m = m;
    s.degree = degree;
    s.internal_edges = internal_edges;
    s.degree_sum = degree_sum;
    s.cut_edges = cut_edges;
    s.community_size = community_size;
    s.community_efficiency = community_efficiency;
    s.dvk = dvk;
    s.tvk = tvk;
    s.inter_edges = inter_edges;
    s.internal_triangles = internal_tri;
    s.cross_triangles = cross_tri;
    s.cross_triangle_cut_edges = cross_cut_tri;
    s.attractivity = attractivity;

    return s;
}

GraphStats compute_graph_stats_from_graph(int n, const int *pairs, size_t np, int **adj, const int *deg,
                                          Partition *p, AttractivityVariant attractivity) {

    return fill_stats_from_partition_data(n, pairs, np, adj, deg, p, attractivity);
}

GraphStats compute_graph_stats(const char *edges_file, Partition *p, AttractivityVariant attractivity) {

    int n;
    int *pairs = NULL;
    size_t np = 0;
    int *orig_ids = NULL;

    graph_load_edges_dense(edges_file, &n, &pairs, &np, &orig_ids);
    free(orig_ids);

    if (n != p->n) {
        fprintf(stderr,
                "compute_graph_stats: tamanho da partição (%d) não coincide com o grafo denso das arestas (%d). "
                "Cada linha da partição corresponde a um índice interno 0..n-1 (ficheiro vertex_ids.txt do "
                "particionador).\n",
                p->n, n);
        free(pairs);
        exit(1);
    }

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

    GraphStats s = fill_stats_from_partition_data(n, pairs, np, adj, degree, p, attractivity);

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(degree);
    free(pairs);

    return s;
}

void free_graph_stats(GraphStats *s) {

    for (int i = 0; i < s->n; i++)
        free(s->dvk[i]);

    free(s->dvk);

    if (s->tvk) {
        for (int i = 0; i < s->n; i++)
            free(s->tvk[i]);
        free(s->tvk);
    }

    for (int i = 0; i < s->num_communities; i++)
        free(s->inter_edges[i]);

    free(s->inter_edges);

    free(s->internal_triangles);

    for (int i = 0; i < s->num_communities; i++)
        free(s->cross_triangles[i]);
    free(s->cross_triangles);

    if (s->cross_triangle_cut_edges) {
        for (int i = 0; i < s->num_communities; i++)
            free(s->cross_triangle_cut_edges[i]);
        free(s->cross_triangle_cut_edges);
    }

    free(s->degree);
    free(s->internal_edges);
    free(s->degree_sum);
    free(s->cut_edges);
    free(s->community_size);
    free(s->community_efficiency);
}
