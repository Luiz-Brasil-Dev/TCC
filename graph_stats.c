/*
 * Estatísticas do grafo condicionadas à partição atual.
 *
 * O grafo das arestas é sempre denso (índices 0..n-1 por vértices distintos); ver graph_load.c.
 * compute_graph_stats_from_graph evita reler o ficheiro quando o grafo já está em memória.
 *
 * Lê arestas (texto ou binário), remove duplicatas (min,max), constrói adjacências e:
 *   - conta triângulos internos por comunidade e triângulos “mistos” só entre dois rótulos
 *     (filtro de insularidade no particionador);
 *   - numa passagem pelas arestas únicas: arestas internas, inter_edges e soma de graus por comunidade;
 *   - tvk (intensidade triangular por vértice × comunidade) para a atratividade;
 *   - E_k (eficiência do subgrafo induzido) para a integridade S1.
 *
 * Rótulos p->community[i] < 0: vértice fora da partição (não contabilizado; arestas
 * incidentes ignoradas nas contagens; triângulos com tal vértice ignorados).
 * Caso contrário: [0, num_communities) como antes.
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "graph_stats.h"
#include "graph_load.h"
#include "objective.h"
#include "util.h"

/* |{ta,tb,tc} ∩ N[v]| — vértices do triângulo na vizinhança fechada de v. */
static int tri_vertices_in_closed_neighborhood(int v, int ta, int tb, int tc, int **adj, const int *deg) {
    const int *av = adj[v];
    int dv = deg[v];
    int n = 0;
    if (ta == v || sorted_contains(av, dv, ta))
        n++;
    if (tb == v || sorted_contains(av, dv, tb))
        n++;
    if (tc == v || sorted_contains(av, dv, tc))
        n++;
    return n;
}

/*
 * tvk[x][ck] += sign·|T ∩ N[x]| para todo x, com T = {tu,tv,tw}.
 * Como |T ∩ N[x]| = Σ_{a∈T} [x = a ou x ∈ N(a)], basta somar sign em a e em cada vizinho de a:
 * O(d_tu + d_tv + d_tw), sem ordenar. Os valores de tvk são inteiros (exatos em double), logo
 * somar 1 três vezes dá o mesmo resultado que somar 3 uma vez.
 */
static void bump_tvk_for_internal_triangle_signed(double **tvk, int ck, int tu, int tv, int tw, int **adj,
                                                  const int *deg, double sign) {

    const int tri[3] = {tu, tv, tw};
    for (int t = 0; t < 3; t++) {
        int a = tri[t];
        tvk[a][ck] += sign;
        for (int i = 0; i < deg[a]; i++)
            tvk[adj[a][i]][ck] += sign;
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
                if (!sorted_contains(adj[v], deg[v], w))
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
                                      long **cross_tri, double **tvk,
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
                if (!sorted_contains(adj[v], deg[v], w))
                    continue;

                int cu = p->community[u];
                int cv = p->community[v];
                int cw = p->community[w];

                if (cu < 0 || cv < 0 || cw < 0)
                    continue;

                if (cu == cv && cv == cw) {
                    int ck = cu;
                    internal_tri[ck]++;
                    bump_tvk_for_internal_triangle_signed(tvk, ck, u, v, w, adj, deg, 1.0);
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
 * members/dist/queue: buffers de n posições fornecidos pelo chamador.
 */
static double community_efficiency_k_bufs(int n, int **adj, const int *deg, const Partition *p, int k, int nk,
                                          int *members, int *dist, int *queue) {

    if (nk <= 1)
        return 0.0;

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

    return sum_inv / ((double)nk * (double)(nk - 1));
}

/* Preenche E_k para todas as comunidades (integridade S1). */
static void compute_community_efficiency(int n, int **adj, const int *deg, const Partition *p, int C,
                                         const int *community_size, double *community_efficiency) {

    int *members = malloc((size_t)n * sizeof(int));
    int *dist = malloc((size_t)n * sizeof(int));
    int *queue = malloc((size_t)n * sizeof(int));

    if (!members || !dist || !queue) {
        fprintf(stderr, "graph_stats: falha ao alocar buffers para eficiência comunitária.\n");
        exit(1);
    }

    for (int k = 0; k < C; k++)
        community_efficiency[k] =
            community_efficiency_k_bufs(n, adj, deg, p, k, community_size[k], members, dist, queue);

    free(members);
    free(dist);
    free(queue);
}

void graph_stats_workspace_init(GraphStatsWorkspace *w, int n, int max_deg) {

    memset(w, 0, sizeof(*w));
    w->n_cap = n;
    w->tri_per_nbr = malloc((size_t)(max_deg > 0 ? max_deg : 1) * sizeof(int));
    w->bfs_members = malloc((size_t)n * sizeof(int));
    w->bfs_dist = malloc((size_t)n * sizeof(int));
    w->bfs_queue = malloc((size_t)n * sizeof(int));
    if (!w->tri_per_nbr || !w->bfs_members || !w->bfs_dist || !w->bfs_queue) {
        fprintf(stderr, "graph_stats_workspace_init: falha ao alocar.\n");
        exit(1);
    }
}

void graph_stats_workspace_free(GraphStatsWorkspace *w) {

    free(w->tri_per_nbr);
    free(w->bfs_members);
    free(w->bfs_dist);
    free(w->bfs_queue);
    memset(w, 0, sizeof(*w));
}

void graph_stats_workspace_reset_diag(GraphStatsWorkspace *w) {
    if (w)
        w->bfs_calls = 0;
}

void graph_stats_recompute_efficiency(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg,
                                      Partition *p, int k) {

    if (s->integrity == INTEGRITY_S2)
        return;

    if (k < 0 || k >= s->num_communities)
        return;

    w->bfs_calls++;
    s->community_efficiency[k] = community_efficiency_k_bufs(s->n, adj, deg, p, k, s->community_size[k],
                                                             w->bfs_members, w->bfs_dist, w->bfs_queue);
}

/* Triângulo não interno com rótulos cu, cv, cw >= 0: só conta se forem exactamente dois rótulos. */
static void apply_cross_triangle_delta(GraphStats *s, int **adj, const int *deg, int tu, int tv, int tw, int cu,
                                       int cv, int cw, double sign) {

    if (cu != cv && cv != cw && cu != cw)
        return;

    int k2, j1, singleton;
    if (cu == cv) {
        k2 = cu;
        j1 = cw;
        singleton = tw;
    } else if (cu == cw) {
        k2 = cu;
        j1 = cv;
        singleton = tv;
    } else {
        k2 = cv;
        j1 = cu;
        singleton = tu;
    }

    s->cross_triangles[k2][j1] += (long)sign;
    s->cross_triangles[j1][k2] += (long)sign;

    if (s->attractivity == ATTRACTIVITY_A3) {
        int overlap = tri_vertices_in_closed_neighborhood(singleton, tu, tv, tw, adj, deg);
        if (overlap > 0)
            s->tvk[singleton][k2] += sign * (double)overlap;
    }
}

/*
 * Soma sign × (contribuição dos triângulos que contêm v) às estatísticas. Triângulos com algum
 * vértice sem rótulo são ignorados.
 *
 * Todo triângulo interno T = {v,a,b} está na comunidade c de v, e o seu efeito em tvk[x][c] é
 * |T ∩ N[x]| = [x ∈ N[v]] + [x ∈ N[a]] + [x ∈ N[b]]. Somando sobre os t triângulos internos de v,
 * com c_a = nº deles que contêm o vizinho a:
 *     tvk[x][c] += sign · ( t·[x ∈ N[v]] + Σ_a c_a·[x ∈ N[a]] ),
 * aplicado em O(d_v + Σ_{a : c_a > 0} d_a) em vez de O(d_v + d_a + d_b) por triângulo.
 * Os incrementos são inteiros (exactos em double), logo o resultado não depende da ordem.
 */
static void delta_triangles_at_vertex(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg,
                                      const Partition *p, int v, double sign) {

    int cv = p->community[v];
    if (cv < 0)
        return;

    const int *nv = adj[v];
    int dv = deg[v];
    int *per_nbr = w->tri_per_nbr;
    memset(per_nbr, 0, (size_t)dv * sizeof(int));
    long t_int = 0;

    for (int i = 0; i < dv; i++) {
        int a = nv[i];
        int ca = p->community[a];
        if (ca < 0)
            continue;
        for (int j = i + 1; j < dv; j++) {
            int b = nv[j];
            int cb = p->community[b];
            if (cb < 0)
                continue;
            if (!sorted_contains(adj[a], deg[a], b))
                continue;
            if (ca == cv && cb == cv) {
                per_nbr[i]++;
                per_nbr[j]++;
                t_int++;
            } else {
                apply_cross_triangle_delta(s, adj, deg, v, a, b, cv, ca, cb, sign);
            }
        }
    }

    if (t_int == 0)
        return;

    s->internal_triangles[cv] += (long)sign * t_int;

    double **tvk = s->tvk;
    double st = sign * (double)t_int;
    tvk[v][cv] += st;
    for (int i = 0; i < dv; i++)
        tvk[nv[i]][cv] += st;

    for (int i = 0; i < dv; i++) {
        if (per_nbr[i] == 0)
            continue;
        int a = nv[i];
        double sa = sign * (double)per_nbr[i];
        tvk[a][cv] += sa;
        for (int k = 0; k < deg[a]; k++)
            tvk[adj[a][k]][cv] += sa;
    }
}

static void update_edges_for_vertex_community(GraphStats *s, int **adj, const int *deg, Partition *p, int v, int c_v,
                                              long edge_sign) {

    int C = s->num_communities;
    if (c_v < 0 || c_v >= C)
        return;

    const int *nv = adj[v];
    int dv = deg[v];

    for (int i = 0; i < dv; i++) {
        int u = nv[i];
        int cu = p->community[u];
        if (cu < 0 || cu >= C)
            continue;

        if (c_v == cu)
            s->internal_edges[c_v] += edge_sign;
        else {
            s->inter_edges[c_v][cu] += edge_sign;
            s->inter_edges[cu][c_v] += edge_sign;
        }
        s->m += edge_sign;
    }
}

void graph_stats_move_vertex_structural(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg,
                                        Partition *p, int v, int new_c) {

    int C = s->num_communities;
    int old_c = p->community[v];

    if (old_c == new_c)
        return;

    if (new_c >= C || new_c < -1) {
        fprintf(stderr, "graph_stats_move_vertex: comunidade inválida %d (K=%d)\n", new_c, C);
        exit(1);
    }

    delta_triangles_at_vertex(s, w, adj, deg, p, v, -1.0);

    if (old_c >= 0) {
        update_edges_for_vertex_community(s, adj, deg, p, v, old_c, -1);
        s->community_size[old_c]--;
        s->degree_sum[old_c] -= deg[v];
    }

    p->community[v] = new_c;

    if (new_c >= 0) {
        update_edges_for_vertex_community(s, adj, deg, p, v, new_c, 1);
        s->community_size[new_c]++;
        s->degree_sum[new_c] += deg[v];
    }

    delta_triangles_at_vertex(s, w, adj, deg, p, v, 1.0);
}

void graph_stats_move_vertex(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg, Partition *p, int v,
                             int new_c) {

    int old_c = p->community[v];
    if (old_c == new_c)
        return;

    graph_stats_move_vertex_structural(s, w, adj, deg, p, v, new_c);

    if (old_c >= 0)
        graph_stats_recompute_efficiency(s, w, adj, deg, p, old_c);
    if (new_c >= 0)
        graph_stats_recompute_efficiency(s, w, adj, deg, p, new_c);
}

void graph_stats_refresh_cross_triangle_cut_edges(GraphStats *s, int **adj, const int *deg, Partition *p) {

    if (!s || !s->cross_triangle_cut_edges || s->num_communities <= 0)
        return;
    count_cut_edges_to_internal_triangle_vertices(s->n, adj, deg, p, s->num_communities, s->cross_triangle_cut_edges);
}

/* v participa de algum triângulo com os três vértices na sua própria comunidade? */
static int vertex_in_internal_triangle(int v, int **adj, const int *deg, const Partition *p) {

    int c = p->community[v];
    const int *nv = adj[v];
    int dv = deg[v];
    for (int i = 0; i < dv; i++) {
        int a = nv[i];
        if (p->community[a] != c)
            continue;
        for (int j = i + 1; j < dv; j++) {
            int b = nv[j];
            if (p->community[b] != c)
                continue;
            if (sorted_contains(adj[a], deg[a], b))
                return 1;
        }
    }
    return 0;
}

/*
 * cross_triangle_cut_edges após fundir from em into, supondo a matriz correcta antes da fusão.
 * Só os triângulos internos de into podem ter mudado, então:
 *   linha into  = linha into + linha from (as marcas dos vértices das outras comunidades não mudam);
 *   coluna into = recontada a partir dos membros de into que estão em triângulo interno;
 *   linha/coluna from = 0.
 */
static void update_cut_edges_after_merge(GraphStats *s, int **adj, const int *deg, const Partition *p, int from,
                                         int into, const int *into_members, int n_into) {

    long **cut = s->cross_triangle_cut_edges;
    int C = s->num_communities;

    for (int j = 0; j < C; j++) {
        if (j != from && j != into)
            cut[into][j] += cut[from][j];
    }
    for (int j = 0; j < C; j++) {
        cut[from][j] = 0;
        cut[j][from] = 0;
        cut[j][into] = 0;
    }

    for (int i = 0; i < n_into; i++) {
        int v = into_members[i];
        if (!vertex_in_internal_triangle(v, adj, deg, p))
            continue;
        for (int k = 0; k < deg[v]; k++) {
            int cu = p->community[adj[v][k]];
            if (cu >= 0 && cu != into)
                cut[cu][into]++;
        }
    }
}

void graph_stats_merge_communities(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg, Partition *p,
                                   int from, int into,
                                   CutEdgesUpdate cut_update) {

    if (!s || !p || from == into || from < 0 || into < 0 || from >= s->num_communities || into >= s->num_communities)
        return;
    if (s->community_size[from] <= 0)
        return;

    int n = p->n;
    int *verts = malloc((size_t)n * sizeof(int));
    if (!verts) {
        fprintf(stderr, "graph_stats_merge_communities: falha ao alocar.\n");
        exit(1);
    }

    int nv = 0;
    for (int v = 0; v < n; v++) {
        if (p->community[v] == from)
            verts[nv++] = v;
    }

    for (int i = 0; i < nv; i++)
        graph_stats_move_vertex_structural(s, w, adj, deg, p, verts[i], into);

    if (cut_update == CUT_EDGES_FULL) {
        graph_stats_refresh_cross_triangle_cut_edges(s, adj, deg, p);
    } else if (cut_update == CUT_EDGES_LOCAL) {
        int n_into = 0;
        for (int v = 0; v < n; v++) {
            if (p->community[v] == into)
                verts[n_into++] = v;
        }
        update_cut_edges_after_merge(s, adj, deg, p, from, into, verts, n_into);
    }

    free(verts);
}

/* Matriz C×C nova com as entradas [old_to_new] da antiga; liberta a antiga (old_C linhas). */
static long **remap_square_matrix(long **old, int old_C, const int *old_to_new, int new_C) {

    long **m = malloc((size_t)new_C * sizeof(long *));
    if (!m) {
        fprintf(stderr, "graph_stats_compact_labels: falha ao alocar.\n");
        exit(1);
    }
    for (int i = 0; i < new_C; i++) {
        m[i] = calloc((size_t)new_C, sizeof(long));
        if (!m[i]) {
            fprintf(stderr, "graph_stats_compact_labels: falha ao alocar.\n");
            exit(1);
        }
    }
    for (int i = 0; i < old_C; i++) {
        int ni = old_to_new[i];
        if (ni >= 0) {
            for (int j = 0; j < old_C; j++) {
                int nj = old_to_new[j];
                if (nj >= 0)
                    m[ni][nj] = old[i][j];
            }
        }
        free(old[i]);
    }
    free(old);
    return m;
}

void graph_stats_compact_labels(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg, Partition *p,
                                const int *old_to_new, int new_C, const unsigned char *recompute_efficiency) {

    int old_C = s->num_communities;

    for (int c = 0; c < old_C; c++) {
        if (old_to_new[c] < 0 && s->community_size[c] != 0) {
            fprintf(stderr, "graph_stats_compact_labels: comunidade %d removida mas não vazia.\n", c);
            exit(1);
        }
    }

    long *internal_edges = calloc((size_t)new_C, sizeof(long));
    long *degree_sum = calloc((size_t)new_C, sizeof(long));
    int *community_size = calloc((size_t)new_C, sizeof(int));
    double *community_efficiency = calloc((size_t)new_C, sizeof(double));
    long *internal_triangles = calloc((size_t)new_C, sizeof(long));
    if (!internal_edges || !degree_sum || !community_size || !community_efficiency || !internal_triangles) {
        fprintf(stderr, "graph_stats_compact_labels: falha ao alocar.\n");
        exit(1);
    }

    for (int c = 0; c < old_C; c++) {
        int nc = old_to_new[c];
        if (nc < 0)
            continue;
        internal_edges[nc] = s->internal_edges[c];
        degree_sum[nc] = s->degree_sum[c];
        community_size[nc] = s->community_size[c];
        community_efficiency[nc] = s->community_efficiency[c];
        internal_triangles[nc] = s->internal_triangles[c];
    }

    free(s->internal_edges);
    free(s->degree_sum);
    free(s->community_size);
    free(s->community_efficiency);
    free(s->internal_triangles);
    s->internal_edges = internal_edges;
    s->degree_sum = degree_sum;
    s->community_size = community_size;
    s->community_efficiency = community_efficiency;
    s->internal_triangles = internal_triangles;

    s->inter_edges = remap_square_matrix(s->inter_edges, old_C, old_to_new, new_C);
    s->cross_triangles = remap_square_matrix(s->cross_triangles, old_C, old_to_new, new_C);
    s->cross_triangle_cut_edges = remap_square_matrix(s->cross_triangle_cut_edges, old_C, old_to_new, new_C);

    for (int v = 0; v < s->n; v++) {
        double *row = calloc((size_t)new_C, sizeof(double));
        if (!row) {
            fprintf(stderr, "graph_stats_compact_labels: falha ao alocar.\n");
            exit(1);
        }
        for (int c = 0; c < old_C; c++) {
            int nc = old_to_new[c];
            if (nc >= 0)
                row[nc] = s->tvk[v][c];
        }
        free(s->tvk[v]);
        s->tvk[v] = row;
    }

    s->num_communities = new_C;

    if (recompute_efficiency) {
        for (int k = 0; k < new_C; k++) {
            if (recompute_efficiency[k])
                graph_stats_recompute_efficiency(s, w, adj, deg, p, k);
        }
    }
}

#ifdef PARTITIONER_MERGE_SELF_CHECK
void graph_stats_assert_matches_rebuild(GraphStats *s, int **adj, const int *deg, const int *pairs, size_t np,
                                        Partition *p, int check_cut_edges, int check_efficiency) {

    GraphStats ref = compute_graph_stats_from_graph(s->n, pairs, np, adj, deg, p, s->attractivity,
                                                    s->integrity);
    int C = s->num_communities;
    assert(ref.num_communities == C);
    assert(s->m == ref.m);

    for (int k = 0; k < C; k++) {
        assert(s->internal_triangles[k] == ref.internal_triangles[k]);
        assert(s->internal_edges[k] == ref.internal_edges[k]);
        assert(s->degree_sum[k] == ref.degree_sum[k]);
        assert(s->community_size[k] == ref.community_size[k]);
        if (check_efficiency)
            assert(s->community_efficiency[k] == ref.community_efficiency[k]);
        for (int j = 0; j < C; j++) {
            assert(s->inter_edges[k][j] == ref.inter_edges[k][j]);
            assert(s->cross_triangles[k][j] == ref.cross_triangles[k][j]);
            if (check_cut_edges)
                assert(s->cross_triangle_cut_edges[k][j] == ref.cross_triangle_cut_edges[k][j]);
        }
    }
    for (int v = 0; v < s->n; v++) {
        for (int k = 0; k < C; k++)
            assert(s->tvk[v][k] == ref.tvk[v][k]);
    }
    free_graph_stats(&ref);
}
#endif

void graph_stats_self_check_objective(GraphStats *s, int **adj, const int *deg, const int *pairs, size_t np,
                                      Partition *p, double tol) {

    double sig_live, tau_live;
    objective_metrics(s, p, &sig_live, &tau_live);

    GraphStats rebuilt = compute_graph_stats_from_graph(s->n, pairs, np, adj, deg, p, s->attractivity,
                                                        s->integrity);
    double sig_ref, tau_ref;
    objective_metrics(&rebuilt, p, &sig_ref, &tau_ref);
    free_graph_stats(&rebuilt);

    if (fabs(sig_live - sig_ref) > tol || fabs(tau_live - tau_ref) > tol) {
        fprintf(stderr,
                "graph_stats_self_check_objective: σ live=%.12f ref=%.12f | τ live=%.12f ref=%.12f\n",
                sig_live, sig_ref, tau_live, tau_ref);
        exit(1);
    }
}

/*
 * Preenche GraphStats a partir de arestas únicas e adjacências já construídas.
 * adj, deg e pairs pertencem ao chamador (não são libertados aqui).
 */
GraphStats compute_graph_stats_from_graph(int n, const int *pairs, size_t np, int **adj, const int *deg,
                                          Partition *p, AttractivityVariant attractivity,
                                          IntegrityVariant integrity) {

    int C = p->num_communities;

    long *internal_tri = calloc((size_t)C, sizeof(long));
    long **cross_tri = malloc((size_t)C * sizeof(long *));
    long **cross_cut_tri = malloc((size_t)C * sizeof(long *));
    long **inter_edges = malloc((size_t)C * sizeof(long *));
    for (int i = 0; i < C; i++) {
        cross_tri[i] = calloc((size_t)C, sizeof(long));
        cross_cut_tri[i] = calloc((size_t)C, sizeof(long));
        inter_edges[i] = calloc((size_t)C, sizeof(long));
    }

    double **tvk = malloc((size_t)n * sizeof(double *));
    for (int i = 0; i < n; i++)
        tvk[i] = calloc((size_t)C, sizeof(double));

    count_partition_triangles(n, adj, deg, p, C, internal_tri, cross_tri, tvk,
                              attractivity);
    count_cut_edges_to_internal_triangle_vertices(n, adj, deg, p, C, cross_cut_tri);

    long *internal_edges = calloc((size_t)C, sizeof(long));
    long *degree_sum = calloc((size_t)C, sizeof(long));
    int *community_size = calloc((size_t)C, sizeof(int));

    for (int i = 0; i < n; i++) {
        int c = p->community[i];
        if (c >= 0 && c < C) {
            community_size[c]++;
            degree_sum[c] += deg[i];
        }
    }

    /* m conta só arestas com os dois extremos rotulados (vértices -1 ficam de fora). */
    long m = 0;
    for (size_t k = 0; k < np; k++) {
        int cu = p->community[pairs[2 * k]];
        int cv = p->community[pairs[2 * k + 1]];
        if (cu < 0 || cv < 0)
            continue;

        if (cu == cv)
            internal_edges[cu]++;
        else {
            inter_edges[cu][cv]++;
            inter_edges[cv][cu]++;
        }
        m++;
    }

    double *community_efficiency = calloc((size_t)C, sizeof(double));
    if (!community_efficiency) {
        fprintf(stderr, "graph_stats: falha ao alocar community_efficiency.\n");
        exit(1);
    }
    if (integrity == INTEGRITY_S1)
        compute_community_efficiency(n, adj, deg, p, C, community_size, community_efficiency);

    GraphStats s;

    s.n = n;
    s.num_communities = C;
    s.m = m;
    s.internal_edges = internal_edges;
    s.degree_sum = degree_sum;
    s.community_size = community_size;
    s.community_efficiency = community_efficiency;
    s.tvk = tvk;
    s.inter_edges = inter_edges;
    s.internal_triangles = internal_tri;
    s.cross_triangles = cross_tri;
    s.cross_triangle_cut_edges = cross_cut_tri;
    s.attractivity = attractivity;
    s.integrity = integrity;

    return s;
}

GraphStats compute_graph_stats(const char *edges_file, Partition *p, AttractivityVariant attractivity,
                               IntegrityVariant integrity) {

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

    int *degree = malloc((size_t)n * sizeof(int));
    degree_from_pairs(n, pairs, np, degree);

    int **adj = malloc((size_t)n * sizeof(int *));
    for (int i = 0; i < n; i++)
        adj[i] = degree[i] > 0 ? malloc((size_t)degree[i] * sizeof(int)) : NULL;
    build_sorted_adj(n, pairs, np, adj, degree);

    GraphStats s = compute_graph_stats_from_graph(n, pairs, np, adj, degree, p, attractivity, integrity);

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(degree);
    free(pairs);

    return s;
}

void free_graph_stats(GraphStats *s) {

    if (s->tvk) {
        for (int i = 0; i < s->n; i++)
            free(s->tvk[i]);
        free(s->tvk);
    }

    for (int i = 0; i < s->num_communities; i++) {
        free(s->inter_edges[i]);
        free(s->cross_triangles[i]);
        free(s->cross_triangle_cut_edges[i]);
    }
    free(s->inter_edges);
    free(s->cross_triangles);
    free(s->cross_triangle_cut_edges);

    free(s->internal_triangles);
    free(s->internal_edges);
    free(s->degree_sum);
    free(s->community_size);
    free(s->community_efficiency);
}
