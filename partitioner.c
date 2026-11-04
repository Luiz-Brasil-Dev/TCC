/*
 * Particionador por triângulos (partition_by_triangles). Ver docs/algoritmo.md.
 *
 * Etapas (os ficheiros de debug usam "Fase N" com a mesma numeração):
 *   0) Ler arestas → grafo simples denso; adjacências ordenadas; triângulos por vértice.
 *   1) Partição inicial:
 *        P1 — gulosa: semente = vértice vivo com mais triângulos; o seu fecho triangular vira
 *             nova comunidade; remove-se do restante e actualiza tri_count por delta.
 *             Vértices sem triângulos no restante → órfãos (-1).
 *        P2 — um singleton por vértice do 2-core.
 *      2-core: vértices fora do núcleo → -1, excluídos das Etapas 2–4.
 *   2) Órfãos de triângulo: comunidade que maximiza twins (σ·τ), ordem por fronteira dinâmica.
 *   3↔4) Ciclo até convergência (≤ 512 voltas):
 *        3) refino de bordas por twins, restrito às comunidades afetadas;
 *        4) fusões sequenciais pelo filtro de insularidade (I1/I2/I3).
 *      Continua enquanto houver migração (Etapa 3) ou fusão (Etapa 4).
 *   5) Etapa final: vértices fora do 2-core recebem a comunidade que maximiza twins.
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include "partitioner.h"
#include "graph_stats.h"
#include "graph_load.h"
#include "objective.h"
#include "util.h"

/* Grafo já carregado em partition_by_triangles — evita reler arestas em cada métrica. */
typedef struct {
    int n;
    const int *pairs;
    size_t np;
    int **adj;
    const int *deg;
    AttractivityVariant attractivity;
    InsularityVariant insularity;
    IntegrityVariant integrity;
    int neighbor_candidates; /* M6: Etapas 2 e 5 só com comunidades de vizinhos */
} GraphCache;

/*
 * Heap mínimo de chaves (a, b, v), comparadas lexicograficamente. Usado com remoção preguiçosa:
 * entradas desatualizadas são descartadas ao sair do topo (DEC-033). Substitui varreduras O(n).
 */
typedef struct {
    int a, b, v;
} HeapKey;

typedef struct {
    HeapKey *e;
    int len;
    int cap;
} KeyHeap;

static int heap_less(HeapKey x, HeapKey y) {
    if (x.a != y.a)
        return x.a < y.a;
    if (x.b != y.b)
        return x.b < y.b;
    return x.v < y.v;
}

static void heap_push(KeyHeap *h, int a, int b, int v) {

    if (h->len == h->cap) {
        int cap = h->cap ? 2 * h->cap : 64;
        HeapKey *e = realloc(h->e, (size_t)cap * sizeof(HeapKey));
        if (!e) {
            fprintf(stderr, "heap_push: falha ao alocar.\n");
            exit(1);
        }
        h->e = e;
        h->cap = cap;
    }
    int i = h->len++;
    HeapKey k = {a, b, v};
    while (i > 0) {
        int up = (i - 1) / 2;
        if (!heap_less(k, h->e[up]))
            break;
        h->e[i] = h->e[up];
        i = up;
    }
    h->e[i] = k;
}

static HeapKey heap_pop(KeyHeap *h) {

    HeapKey top = h->e[0];
    HeapKey last = h->e[--h->len];
    int i = 0;
    for (;;) {
        int c = 2 * i + 1;
        if (c >= h->len)
            break;
        if (c + 1 < h->len && heap_less(h->e[c + 1], h->e[c]))
            c++;
        if (!heap_less(h->e[c], last))
            break;
        h->e[i] = h->e[c];
        i = c;
    }
    if (h->len > 0)
        h->e[i] = last;
    return top;
}

static void print_partitioner_stage(const char *titulo, GraphCache *gc, Partition *p, int debug);

static GraphStats graph_stats_for_partition(GraphCache *gc, Partition *p) {
    return compute_graph_stats_from_graph(gc->n, gc->pairs, gc->np, gc->adj, gc->deg, p, gc->attractivity,
                                          gc->integrity);
}

/*
 * Triângulos por vértice
 * Para cada vértice u, pares de vizinhos (v,w) com v,w > u e aresta v–w formam
 * um triângulo; cada um incrementa tri_count em u, v e w (participação por vértice).
 */

static void count_triangle_incidence(int n, int **adj, const int *deg, int *tri_count) {

    memset(tri_count, 0, (size_t)n * sizeof(int));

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
                if (sorted_contains(adj[v], deg[v], w)) {
                    tri_count[u]++;
                    tri_count[v]++;
                    tri_count[w]++;
                }
            }
        }
    }
}

/*
 * Fecho triangular de u no subgrafo induzido por alive: u e todo par de vizinhos vivos (v,w) de u
 * com aresta v–w. Grava os vértices em out em ordem crescente de índice e devolve quantos são.
 * mark deve chegar zerado e sai zerado.
 */
static int triangle_closure_list(int u, int **adj, const int *deg, const unsigned char *alive, unsigned char *mark,
                                 int *out) {

    if (!alive[u])
        return 0;
    int len = 0;
    out[len++] = u;
    mark[u] = 1;

    const int *nu = adj[u];
    int du = deg[u];
    for (int i = 0; i < du; i++) {
        int v = nu[i];
        if (!alive[v])
            continue;
        for (int j = i + 1; j < du; j++) {
            int w = nu[j];
            if (!alive[w])
                continue;
            if (sorted_contains(adj[v], deg[v], w)) {
                if (!mark[v]) {
                    mark[v] = 1;
                    out[len++] = v;
                }
                if (!mark[w]) {
                    mark[w] = 1;
                    out[len++] = w;
                }
            }
        }
    }

    for (int i = 0; i < len; i++)
        mark[out[i]] = 0;
    qsort(out, (size_t)len, sizeof(int), cmp_int);
    return len;
}

/*
 * Ao remover u do subgrafo restante (alive[u] já false), decrementa tri_count de cada
 * par de vizinhos vivos (v,w) de u que formam triângulo com u e regista o novo valor no heap.
 */
static void remove_vertex_from_triangle_counts(int u, int **adj, const int *deg, int *tri_count,
                                               const unsigned char *alive, KeyHeap *heap) {

    const int *nu = adj[u];
    int du = deg[u];
    for (int i = 0; i < du; i++) {
        int v = nu[i];
        if (!alive[v])
            continue;
        for (int j = i + 1; j < du; j++) {
            int w = nu[j];
            if (!alive[w])
                continue;
            if (sorted_contains(adj[v], deg[v], w)) {
                tri_count[v]--;
                tri_count[w]--;
                if (tri_count[v] > 0)
                    heap_push(heap, -tri_count[v], 0, v);
                if (tri_count[w] > 0)
                    heap_push(heap, -tri_count[w], 0, w);
            }
        }
    }
}

#ifdef PARTITIONER_GREEDY_SELF_CHECK
static void count_triangle_incidence_alive(int n, int **adj, const int *deg, const unsigned char *alive,
                                           int *out) {

    memset(out, 0, (size_t)n * sizeof(int));
    for (int u = 0; u < n; u++) {
        if (!alive[u])
            continue;
        const int *nu = adj[u];
        int du = deg[u];
        for (int i = 0; i < du; i++) {
            int v = nu[i];
            if (v <= u || !alive[v])
                continue;
            for (int j = i + 1; j < du; j++) {
                int w = nu[j];
                if (w <= v || !alive[w])
                    continue;
                if (sorted_contains(adj[v], deg[v], w)) {
                    out[u]++;
                    out[v]++;
                    out[w]++;
                }
            }
        }
    }
}

static void assert_tri_count_matches_alive(int n, int **adj, const int *deg, const unsigned char *alive,
                                           const int *tri_count) {

    int *expect = malloc((size_t)n * sizeof(int));
    count_triangle_incidence_alive(n, adj, deg, alive, expect);
    for (int v = 0; v < n; v++) {
        if (!alive[v])
            continue;
        assert(tri_count[v] == expect[v]);
    }
    free(expect);
}
#endif

/*
 * Vértice vivo de maior tri_count (empate: menor índice), ou -1 se nenhum tem tri_count > 0.
 * Entradas do heap com valor antigo ou de vértice morto são descartadas (tri_count só decresce).
 */
static int pop_max_tri_alive(KeyHeap *heap, const int *tri_count, const unsigned char *alive) {

    while (heap->len > 0) {
        HeapKey k = heap_pop(heap);
        if (alive[k.v] && tri_count[k.v] == -k.a)
            return k.v;
    }
    return -1;
}

static void eval_objective_live(GraphStats *live, Partition *p, double *out_sigma, double *out_tau, double *out_twins) {

    objective_metrics(live, p, out_sigma, out_tau);
    if (out_twins)
        *out_twins = *out_sigma * *out_tau;
}

/*
 * Coloca v na comunidade que maximiza twins global. Candidatas: todas as existentes; com
 * gc->neighbor_candidates (M6, DEC-034), só as comunidades dos vizinhos rotulados, em ordem
 * crescente de índice (mesmo desempate), ou todas se v não tem vizinho rotulado.
 */
static int assign_vertex_max_twins(GraphCache *gc, GraphStats *live, GraphStatsWorkspace *w, Partition *p, int v,
                                   FILE *dbg, int proc_order, int gray_nbr, int assigned_nbr, int *cand_buf) {

    int old_c = p->community[v];
    int best_c = old_c >= 0 ? old_c : 0;
    double best_obj = -HUGE_VAL; /* A5 admite twins < 0 (DEC-038); em A1–A4 twins ≥ 0, mesma escolha */
    double best_sig = 0.0;
    double best_tau = 0.0;

    if (p->num_communities <= 0)
        return 0;

    if (dbg) {
        if (proc_order > 0)
            fprintf(dbg,
                    "\n  vértice %d | gray_nbr=%d assigned_nbr=%d | processamento #%d\n",
                    v + 1, gray_nbr, assigned_nbr, proc_order);
        else
            fprintf(dbg, "\n  vértice %d\n", v + 1);
    }

    int n_cand = 0;
    if (gc->neighbor_candidates) {
        for (int i = 0; i < gc->deg[v]; i++) {
            int c = p->community[gc->adj[v][i]];
            if (c >= 0)
                cand_buf[n_cand++] = c;
        }
        qsort(cand_buf, (size_t)n_cand, sizeof(int), cmp_int);
        int u = 0;
        for (int i = 0; i < n_cand; i++) {
            if (i == 0 || cand_buf[i] != cand_buf[i - 1])
                cand_buf[u++] = cand_buf[i];
        }
        n_cand = u;
    }
    int all = n_cand == 0;
    int n_try = all ? p->num_communities : n_cand;

    for (int t = 0; t < n_try; t++) {
        int c = all ? t : cand_buf[t];
        graph_stats_move_vertex(live, w, gc->adj, gc->deg, p, v, c);
        double sig, tau, tw;
        eval_objective_live(live, p, &sig, &tau, &tw);
        graph_stats_move_vertex(live, w, gc->adj, gc->deg, p, v, old_c);
        if (dbg)
            fprintf(dbg, "    comunidade %d: σ=%.4f τ=%.4f twins=%.4f\n", c, sig, tau, tw);
        if (tw > best_obj) {
            best_obj = tw;
            best_c = c;
            best_sig = sig;
            best_tau = tau;
        }
    }

    graph_stats_move_vertex(live, w, gc->adj, gc->deg, p, v, best_c);
    if (dbg)
        fprintf(dbg,
                "    => escolhida comunidade %d (σ=%.4f τ=%.4f twins=%.4f)\n",
                best_c, best_sig, best_tau, best_obj);
    return 1;
}

static int orphan_is_pending(int v, const Partition *p, const unsigned char *is_orphan,
                             const unsigned char *excluded) {

    if (excluded && excluded[v])
        return 0;
    if (is_orphan && !is_orphan[v])
        return 0;
    return p->community[v] < 0;
}

/*
 * Atribui órfãos pendentes por fronteira dinâmica: menor gray_nbr primeiro;
 * empate por maior assigned_nbr; empate por menor índice.
 * is_orphan == NULL: qualquer vértice com community < 0 (etapa final fora do 2-core).
 */
static int assign_orphans_by_frontier(GraphCache *gc, GraphStats *live, GraphStatsWorkspace *w, Partition *p, int n,
                                      int **adj, int *deg, const unsigned char *is_orphan,
                                      const unsigned char *excluded, FILE *dbg) {

    int *gray_nbr = calloc((size_t)n, sizeof(int));
    int max_d = 1;
    for (int v = 0; v < n; v++) {
        if (deg[v] > max_d)
            max_d = deg[v];
    }
    int *cand_buf = malloc((size_t)max_d * sizeof(int));
    int *assigned_nbr = calloc((size_t)n, sizeof(int));
    unsigned char *pending = calloc((size_t)n, 1);
    if (!gray_nbr || !assigned_nbr || !pending) {
        free(gray_nbr);
        free(assigned_nbr);
        free(pending);
        return 0;
    }

    int k = 0;
    for (int v = 0; v < n; v++) {
        if (!orphan_is_pending(v, p, is_orphan, excluded))
            continue;
        pending[v] = 1;
        k++;
        for (int i = 0; i < deg[v]; i++) {
            int u = adj[v][i];
            if (p->community[u] < 0)
                gray_nbr[v]++;
            else
                assigned_nbr[v]++;
        }
    }

    /* Heap (gray_nbr, −assigned_nbr, índice): mesma ordem da varredura linear, com remoção preguiçosa. */
    KeyHeap heap = {0};
    for (int v = 0; v < n; v++) {
        if (pending[v])
            heap_push(&heap, gray_nbr[v], -assigned_nbr[v], v);
    }

    int proc = 0;
    while (k > 0) {
        int best_v = -1;
        while (heap.len > 0) {
            HeapKey top = heap_pop(&heap);
            if (pending[top.v] && gray_nbr[top.v] == top.a && -assigned_nbr[top.v] == top.b) {
                best_v = top.v;
                break;
            }
        }

        if (best_v < 0)
            break;

        proc++;
        assign_vertex_max_twins(gc, live, w, p, best_v, dbg, proc, gray_nbr[best_v], assigned_nbr[best_v], cand_buf);

        pending[best_v] = 0;
        k--;

        for (int i = 0; i < deg[best_v]; i++) {
            int u = adj[best_v][i];
            if (!pending[u])
                continue;
            gray_nbr[u]--;
            assigned_nbr[u]++;
            heap_push(&heap, gray_nbr[u], -assigned_nbr[u], u);
        }
    }

    free(heap.e);
    free(cand_buf);
    free(gray_nbr);
    free(assigned_nbr);
    free(pending);
    return proc;
}

static void write_fase1_debug(const char *output_dir, int n, const int *tri_count_initial, const int *seeds,
                              const int *tri_at_seed, int n_seeds, const Partition *p,
                              const unsigned char *is_orphan, const unsigned char *excluded_2core, int num_comm) {

    char path[4096];
    join_path(path, sizeof(path), output_dir, "Fase1_debug.txt");
    FILE *dbg = fopen(path, "w");
    if (!dbg) {
        perror("Fase1_debug.txt");
        return;
    }

    fprintf(dbg,
            "Etapa 1 — debug da formação inicial de comunidades\n"
            "Critério: tri_count no subgrafo restante; re-ranking após cada fecho.\n"
            "Sementes: ordem de processamento (tri_count no momento da escolha).\n"
            "Rótulos: 1…n (índice denso + 1, como no plot). Comunidade -1 = órfão ou fora do 2-core.\n\n");

    int n_orphan = 0;
    int n_out_core = 0;
    int n_assigned = 0;

    fprintf(dbg, "--- Sementes (ordem de processamento) ---\n");
    for (int t = 0; t < n_seeds; t++) {
        int v = seeds[t];
        int c = p->community[v];
        fprintf(dbg,
                "  semente #%d: vértice %d | triângulos (no restante) = %d | comunidade = %d\n",
                t + 1, v + 1, tri_at_seed[t], c);
    }

    fprintf(dbg, "\n--- Vértices (tri_count inicial no grafo completo) ---\n");
    for (int v = 0; v < n; v++) {
        int c = p->community[v];
        const char *status;

        if (excluded_2core[v]) {
            status = "fora_2core";
            n_out_core++;
        } else if (is_orphan[v]) {
            status = "órfão";
            n_orphan++;
        } else {
            status = "atribuído";
            n_assigned++;
        }

        fprintf(dbg,
                "  vértice %d | triângulos = %d | comunidade = %d | %s\n",
                v + 1, tri_count_initial[v], c, status);
    }

    fprintf(dbg, "\n--- Resumo ---\n");
    fprintf(dbg, "  comunidades abertas: %d\n", num_comm);
    fprintf(dbg, "  órfãos de triângulo: %d\n", n_orphan);
    fprintf(dbg, "  fora do 2-core: %d\n", n_out_core);
    fprintf(dbg, "  atribuídos na gulosa: %d\n", n_assigned);
    fclose(dbg);
}

static void partition_dbg_emit(FILE *dbg, const char *fmt, ...) {

    va_list ap;
    if (dbg) {
        va_start(ap, fmt);
        vfprintf(dbg, fmt, ap);
        va_end(ap);
    }
}

/*
 * Renumera rótulos 0 … K-1 sem buracos. Se old_to_new != NULL, grava old_to_new[c] = novo rótulo
 * (ou -1 se a comunidade c deixou de existir).
 */
static void relabel_compact_map(Partition *p, int *old_to_new) {

    int n = p->n;
    int C = p->num_communities;

    if (n <= 0 || C <= 0)
        return;

    unsigned char *used = calloc((size_t)C, 1);
    for (int i = 0; i < n; i++) {
        int c = p->community[i];
        if (c >= 0 && c < C)
            used[c] = 1;
    }

    int *map = malloc((size_t)C * sizeof(int));
    int k = 0;
    for (int c = 0; c < C; c++) {
        if (used[c])
            map[c] = k++;
        else if (old_to_new)
            map[c] = -1;
    }

    if (old_to_new)
        memcpy(old_to_new, map, (size_t)C * sizeof(int));

    for (int i = 0; i < n; i++) {
        int c = p->community[i];
        if (c < 0)
            continue;
        if (c < C)
            p->community[i] = map[c];
    }

    p->num_communities = k;
    free(map);
    free(used);
}

static void affected_mark_all(unsigned char *affected, int C) {
    if (!affected || C <= 0)
        return;
    memset(affected, 1, (size_t)C);
}

static void affected_clear(unsigned char *affected, int C) {
    if (!affected || C <= 0)
        return;
    memset(affected, 0, (size_t)C);
}

static void affected_dbg_list(FILE *dbg, const unsigned char *affected, int C) {
    if (!dbg || !affected || C <= 0)
        return;

    int first = 1;
    fprintf(dbg, "  comunidades afetadas:");
    for (int c = 0; c < C; c++) {
        if (!affected[c])
            continue;
        fprintf(dbg, "%s %d", first ? "" : ",", c);
        first = 0;
    }
    if (first)
        fprintf(dbg, " (nenhuma)");
    fprintf(dbg, "\n");
}

typedef struct {
    int id;
    int size;
} CommOrder;

static int cmp_comm_size_asc(const void *a, const void *b) {
    const CommOrder *ca = (const CommOrder *)a;
    const CommOrder *cb = (const CommOrder *)b;
    if (ca->size != cb->size)
        return ca->size < cb->size ? -1 : 1;
    return ca->id < cb->id ? -1 : (ca->id > cb->id ? 1 : 0);
}

static int cmp_comm_size_desc(const void *a, const void *b) {
    const CommOrder *ca = (const CommOrder *)a;
    const CommOrder *cb = (const CommOrder *)b;
    if (ca->size != cb->size)
        return ca->size > cb->size ? -1 : 1;
    return ca->id < cb->id ? -1 : (ca->id > cb->id ? 1 : 0);
}

static int insularity_orient_pair(const GraphStats *s, int c, int nb, int *out_from, int *out_into) {

    int nk = s->community_size[c];
    int nj = s->community_size[nb];

    if (nk < nj) {
        *out_from = c;
        *out_into = nb;
    } else if (nj < nk) {
        *out_from = nb;
        *out_into = c;
    } else {
        *out_from = c < nb ? c : nb;
        *out_into = c < nb ? nb : c;
    }
    return 1;
}

static int insularity_merge_ok(const GraphStats *s, int c, int nb, InsularityVariant iv, int *out_from, int *out_into,
                               long *out_left, long *out_right) {

    if (c == nb || s->community_size[c] <= 0 || s->community_size[nb] <= 0)
        return 0;
    if (s->inter_edges[c][nb] <= 0)
        return 0;

    insularity_orient_pair(s, c, nb, out_from, out_into);

    long left = 0;
    long right = 0;
    int merge_ok = 0;

    if (iv == INSULARITY_I1) {
        left = s->internal_triangles[*out_from];
        right = s->cross_triangles[*out_from][*out_into];
        merge_ok = (left < right);
    } else if (iv == INSULARITY_I2) {
        left = s->internal_edges[*out_from];
        right = s->inter_edges[*out_from][*out_into];
        merge_ok = (left <= right);
    } else {
        left = s->internal_triangles[*out_from];
        right = s->cross_triangle_cut_edges[*out_from][*out_into];
        merge_ok = (left <= right);
    }

    if (out_left)
        *out_left = left;
    if (out_right)
        *out_right = right;
    return merge_ok;
}

/* Σ n_k·σ_k (fórmula S3) de uma comunidade com n_k vértices, m_k arestas internas e volume vol_k. */
static double s3_weighted(long nk, long mk, long vol, long m_total) {
    if (vol <= 0 || m_total <= 0)
        return 0.0;
    return (double)nk * ((2.0 * (double)mk) / (double)vol - (double)vol / (2.0 * (double)m_total));
}

/*
 * I4/I5/I6 (DEC-037): ganho de fundir c e nb. I4: excesso de arestas sobre o esperado ao acaso,
 * 2m·e(c,nb) − vol_c·vol_nb (> 0 ⇔ ganho de modularidade do par > 0). I5: variação de Σ n_k·σ_k
 * com a fórmula de S3. I6: I4, mas só se houver triângulo cruzado entre as duas (T_cross > 0).
 * A fusão só é aceita com ganho estritamente positivo.
 */
static double insularity_merge_gain(const GraphStats *s, int c, int nb, InsularityVariant iv) {
    long e = s->inter_edges[c][nb];
    long vc = s->degree_sum[c], vn = s->degree_sum[nb];
    if (iv == INSULARITY_I6 && s->cross_triangles[c][nb] <= 0)
        return -1.0;
    if (iv == INSULARITY_I4 || iv == INSULARITY_I6)
        return (double)(2LL * (long long)s->m_total * (long long)e - (long long)vc * (long long)vn);
    long nc = s->community_size[c], nn = s->community_size[nb];
    long mc = s->internal_edges[c], mn = s->internal_edges[nb];
    return s3_weighted(nc + nn, mc + mn + e, vc + vn, s->m_total) - s3_weighted(nc, mc, vc, s->m_total) -
           s3_weighted(nn, mn, vn, s->m_total);
}

/*
 * Fase 4 — filtro de insularidade sequencial (I1/I2/I3):
 * comunidades da menor para a maior; vizinhos da maior para a menor; várias fusões por chamada;
 * stats actualizadas incrementalmente entre fusões; compactação única no fim.
 */
static int refine_insularity_community_merges(Partition *p, GraphCache *gc, GraphStats *live, GraphStatsWorkspace *w,
                                              int **adj, const int *deg, FILE *dbg,
                                              unsigned char **merged_communities, int *merged_C) {

    int C = p->num_communities;
    InsularityVariant iv = gc->insularity;

    if (merged_communities)
        *merged_communities = NULL;
    if (merged_C)
        *merged_C = C;

    if (C <= 1 || !live) {
        partition_dbg_emit(dbg,
                         "\n--- Fase 4 debug: uma comunidade; fim do filtro neste passo. ---\n");
        return 0;
    }

    partition_dbg_emit(dbg, "\n========== Fase 4 — filtro de insularidade %s / varredura sequencial ==========\n",
                       insularity_name(iv));
    partition_dbg_emit(dbg, "  comunidades K = %d\n", C);
    partition_dbg_emit(dbg,
                       "  Ordem: comunidades activas (tamanho asc); vizinhos (tamanho desc); passagens até estabilizar.\n");
    if (iv == INSULARITY_I1)
        partition_dbg_emit(dbg,
                           "  Teste: T_in(from) vs T_cross(from,into); fundir se T_in < T_cross\n");
    else if (iv == INSULARITY_I2)
        partition_dbg_emit(dbg,
                           "  Teste: E_in(from) vs e(from,into); fundir se E_in <= e\n");
    else if (iv == INSULARITY_I4)
        partition_dbg_emit(dbg, "  Teste: 2m·e(c,nb) − vol_c·vol_nb > 0; funde com o vizinho de maior excesso\n");
    else if (iv == INSULARITY_I6)
        partition_dbg_emit(dbg, "  Teste: I4 com T_cross(c,nb) > 0; funde com o vizinho de maior excesso\n");
    else if (iv == INSULARITY_I5)
        partition_dbg_emit(dbg, "  Teste: ganho de Σ n_k·σ_k (S3) > 0; funde com o vizinho de maior ganho\n");
    else
        partition_dbg_emit(dbg,
                           "  Teste: T_in(from) vs E_tri(from,into); fundir se T_in <= E_tri\n");

    unsigned char *survivor_old = calloc((size_t)C, 1);
    CommOrder *order = malloc((size_t)C * sizeof(CommOrder));
    CommOrder *nbrs = malloc((size_t)C * sizeof(CommOrder));
    if (!survivor_old || !order || !nbrs) {
        fprintf(stderr, "refine_insularity_community_merges: falha ao alocar.\n");
        exit(1);
    }

    int merge_count = 0;
    int pass = 0;

    for (;;) {
        int pass_merged = 0;
        pass++;
        partition_dbg_emit(dbg, "\n  --- Passagem %d ---\n", pass);

        int n_active = 0;
        for (int c = 0; c < C; c++) {
            if (live->community_size[c] > 0) {
                order[n_active].id = c;
                order[n_active].size = live->community_size[c];
                n_active++;
            }
        }
        qsort(order, (size_t)n_active, sizeof(CommOrder), cmp_comm_size_asc);

        for (int ti = 0; ti < n_active; ti++) {
            int c = order[ti].id;
            if (live->community_size[c] <= 0)
                continue;

            int nn = 0;
            for (int j = 0; j < C; j++) {
                if (j == c || live->community_size[j] <= 0)
                    continue;
                if (live->inter_edges[c][j] > 0) {
                    nbrs[nn].id = j;
                    nbrs[nn].size = live->community_size[j];
                    nn++;
                }
            }
            qsort(nbrs, (size_t)nn, sizeof(CommOrder), cmp_comm_size_desc);

            /* I4/I5: entre os vizinhos com ganho > 0, o de maior ganho (empate: ordem de nbrs). */
            int chosen_nb = -1;
            if (iv == INSULARITY_I4 || iv == INSULARITY_I5 || iv == INSULARITY_I6) {
                double best_gain = 0.0;
                for (int ni = 0; ni < nn; ni++) {
                    double gain = insularity_merge_gain(live, c, nbrs[ni].id, iv);
                    partition_dbg_emit(dbg, "    c=%d nb=%d | ganho %.6g\n", c, nbrs[ni].id, gain);
                    if (gain > best_gain) {
                        best_gain = gain;
                        chosen_nb = nbrs[ni].id;
                    }
                }
                if (chosen_nb < 0)
                    continue;
            }

            for (int ni = 0; ni < nn; ni++) {
                int nb = nbrs[ni].id;
                int from;
                int into;
                long left = 0;
                long right = 0;

                if (chosen_nb >= 0) {
                    if (nb != chosen_nb)
                        continue;
                    insularity_orient_pair(live, c, nb, &from, &into);
                } else if (!insularity_merge_ok(live, c, nb, iv, &from, &into, &left, &right)) {
                    partition_dbg_emit(dbg,
                                     "    c=%d nb=%d | %ld vs %ld | não\n",
                                     c, nb, left, right);
                    continue;
                }

                partition_dbg_emit(dbg,
                                 "    c=%d nb=%d | %ld vs %ld | FUNDIR %d -> %d\n",
                                 c, nb, left, right, from, into);
                /*
                 * Só I3 lê cross_triangle_cut_edges. Os moves da Etapa 3 não o mantêm, por isso a 1.ª fusão
                 * da chamada reconta tudo; as seguintes partem de uma matriz correcta e usam o delta local.
                 */
                CutEdgesUpdate cut_update = iv != INSULARITY_I3 ? CUT_EDGES_SKIP
                                          : merge_count == 0    ? CUT_EDGES_FULL
                                                                : CUT_EDGES_LOCAL;
                graph_stats_merge_communities(live, w, adj, deg, p, from, into, cut_update);
#ifdef PARTITIONER_MERGE_SELF_CHECK
                graph_stats_assert_matches_rebuild(live, adj, deg, gc->pairs, gc->np, p, iv == INSULARITY_I3, 0);
#endif
                survivor_old[into] = 1;
                merge_count++;
                pass_merged = 1;
                break;
            }
        }

        if (!pass_merged)
            break;
    }

    if (merge_count == 0) {
        free(nbrs);
        free(order);
        free(survivor_old);
        partition_dbg_emit(dbg, "  >>> Paragem: nenhuma fusão sob %s.\n", insularity_name(iv));
        partition_dbg_emit(dbg, "\n--- Fim do filtro (0 fusões) ---\n");
        return 0;
    }

    int *old_to_new = malloc((size_t)C * sizeof(int));
    relabel_compact_map(p, old_to_new);

    unsigned char *affected = calloc((size_t)p->num_communities, 1);
    for (int old = 0; old < C; old++) {
        if (survivor_old[old] && old_to_new[old] >= 0)
            affected[old_to_new[old]] = 1;
    }

    /* Reindexa as stats vivas e recalcula E_k só das comunidades que absorveram outras. */
    graph_stats_compact_labels(live, w, adj, deg, p, old_to_new, p->num_communities, affected);
#ifdef PARTITIONER_MERGE_SELF_CHECK
    graph_stats_assert_matches_rebuild(live, adj, deg, gc->pairs, gc->np, p, iv == INSULARITY_I3, 1);
#endif
    if (getenv("GRAPH_STATS_SELF_CHECK"))
        graph_stats_self_check_objective(live, adj, deg, gc->pairs, gc->np, p, 1e-9);

    if (merged_C)
        *merged_C = p->num_communities;
    if (merged_communities)
        *merged_communities = affected;
    else
        free(affected);

    free(old_to_new);
    free(nbrs);
    free(order);
    free(survivor_old);

    partition_dbg_emit(dbg, "\n--- Fim do filtro (%d fusão(ões) sequencial(is) aplicada(s)) ---\n", merge_count);
    return merge_count;
}

/*
 * Vértice toca alguma comunidade afetada: a própria ou a de algum vizinho.
 */
static int touches_affected_community(int v, int **adj, const int *deg, const int *community,
                                      const unsigned char *affected, int C) {

    int cv = community[v];
    if (cv >= 0 && cv < C && affected[cv])
        return 1;

    for (int i = 0; i < deg[v]; i++) {
        int nb = adj[v][i];
        int cn = community[nb];
        if (cn >= 0 && cn < C && affected[cn])
            return 1;
    }
    return 0;
}

static int is_border_vertex(int v, int **adj, const int *deg, const int *community) {

    int cv = community[v];
    for (int i = 0; i < deg[v]; i++) {
        int nb = adj[v][i];
        if (community[nb] != cv)
            return 1;
    }
    return 0;
}

/*
 * 2-núcleo: remoção iterativa de vértices com grau < 2 no subgrafo induzido restante.
 * Elimina cadeias e extremos de “grafos linha” / pendentes.
 * Retorna in_core[n]: 1 se o vértice fica no 2-core, 0 caso contrário. Libertar com free().
 */
static unsigned char *compute_2core_membership(int n, int **adj, const int *deg) {

    unsigned char *in_core = malloc((size_t)n);
    if (n <= 0)
        return in_core;

    int *d = malloc((size_t)n * sizeof(int));
    unsigned char *removed = calloc((size_t)n, 1);
    memcpy(d, deg, (size_t)n * sizeof(int));

    int *q = malloc((size_t)n * sizeof(int));
    int qe = 0;
    for (int v = 0; v < n; v++) {
        if (d[v] < 2)
            q[qe++] = v;
    }

    int qs = 0;
    while (qs < qe) {
        int v = q[qs++];
        if (removed[v])
            continue;
        removed[v] = 1;
        for (int i = 0; i < deg[v]; i++) {
            int u = adj[v][i];
            if (removed[u])
                continue;
            d[u]--;
            if (d[u] < 2)
                q[qe++] = u;
        }
    }

    for (int v = 0; v < n; v++)
        in_core[v] = (unsigned char)(!removed[v]);

    free(removed);
    free(d);
    free(q);
    return in_core;
}

/* Membros por comunidade: listas com capacidade dinâmica, O(n + K) de memória (DEC-033). */
typedef struct {
    int **lists;
    int *size;
    int *cap;
    int *pos_in_list;
    /* Comunidades já testadas para o vértice corrente da Etapa 3: marca por geração [K]. */
    unsigned *cand_mark;
    unsigned cand_gen;
} CommMemberIndex;

static void comm_index_free(CommMemberIndex *idx, int C) {

    if (!idx->lists)
        return;
    for (int c = 0; c < C; c++)
        free(idx->lists[c]);
    free(idx->lists);
    free(idx->size);
    free(idx->cap);
    free(idx->cand_mark);
    free(idx->pos_in_list);
    memset(idx, 0, sizeof(*idx));
}

static void comm_index_build(CommMemberIndex *idx, const Partition *p, int C, int n) {

    idx->size = calloc((size_t)C, sizeof(int));
    idx->cap = calloc((size_t)C, sizeof(int));
    idx->pos_in_list = malloc((size_t)n * sizeof(int));
    idx->lists = malloc((size_t)C * sizeof(int *));
    idx->cand_mark = calloc((size_t)C, sizeof(unsigned));
    idx->cand_gen = 0;
    if (!idx->size || !idx->cap || !idx->pos_in_list || !idx->lists || !idx->cand_mark) {
        fprintf(stderr, "comm_index_build: falha ao alocar.\n");
        exit(1);
    }

    for (int v = 0; v < n; v++) {
        int c = p->community[v];
        if (c >= 0 && c < C)
            idx->cap[c]++;
    }
    for (int c = 0; c < C; c++) {
        if (idx->cap[c] < 4)
            idx->cap[c] = 4;
        idx->lists[c] = malloc((size_t)idx->cap[c] * sizeof(int));
        if (!idx->lists[c]) {
            fprintf(stderr, "comm_index_build: falha ao alocar lista.\n");
            exit(1);
        }
    }

    for (int v = 0; v < n; v++)
        idx->pos_in_list[v] = -1;

    for (int v = 0; v < n; v++) {
        int c = p->community[v];
        if (c < 0 || c >= C)
            continue;
        int slot = idx->size[c];
        idx->lists[c][slot] = v;
        idx->pos_in_list[v] = slot;
        idx->size[c]++;
    }
}

static void comm_index_remove(CommMemberIndex *idx, int v, int c) {

    if (c < 0 || idx->pos_in_list[v] < 0)
        return;

    int i = idx->pos_in_list[v];
    int last = idx->lists[c][idx->size[c] - 1];
    idx->lists[c][i] = last;
    idx->pos_in_list[last] = i;
    idx->pos_in_list[v] = -1;
    idx->size[c]--;
}

static void comm_index_add(CommMemberIndex *idx, int v, int c) {

    if (idx->size[c] == idx->cap[c]) {
        int cap = 2 * idx->cap[c];
        int *l = realloc(idx->lists[c], (size_t)cap * sizeof(int));
        if (!l) {
            fprintf(stderr, "comm_index_add: falha ao alocar.\n");
            exit(1);
        }
        idx->lists[c] = l;
        idx->cap[c] = cap;
    }
    int slot = idx->size[c];
    idx->lists[c][slot] = v;
    idx->pos_in_list[v] = slot;
    idx->size[c]++;
}

static int border_refine_candidate(int v, int **adj, int *deg, const int *community,
                                   const unsigned char *excluded_2core, const unsigned char *sweep_affected, int C) {

    if (excluded_2core[v])
        return 0;
    if (!is_border_vertex(v, adj, deg, community))
        return 0;
    if (!touches_affected_community(v, adj, deg, community, sweep_affected, C))
        return 0;
    return 1;
}

static int dirty_queue_build(int *queue, unsigned char *in_gen, int n, int C, const CommMemberIndex *idx,
                             const unsigned char *sweep_affected, const unsigned char *excluded_2core, int **adj,
                             int *deg, const int *community) {

    memset(in_gen, 0, (size_t)n);
    int len = 0;

    for (int k = 0; k < C; k++) {
        if (!sweep_affected[k])
            continue;
        for (int mi = 0; mi < idx->size[k]; mi++) {
            int v = idx->lists[k][mi];
            if (!border_refine_candidate(v, adj, deg, community, excluded_2core, sweep_affected, C))
                continue;
            if (in_gen[v])
                continue;
            in_gen[v] = 1;
            queue[len++] = v;
        }
        for (int mi = 0; mi < idx->size[k]; mi++) {
            int v = idx->lists[k][mi];
            for (int i = 0; i < deg[v]; i++) {
                int u = adj[v][i];
                if (!border_refine_candidate(u, adj, deg, community, excluded_2core, sweep_affected, C))
                    continue;
                if (in_gen[u])
                    continue;
                in_gen[u] = 1;
                queue[len++] = u;
            }
        }
    }

    if (len > 1)
        qsort(queue, (size_t)len, sizeof(int), cmp_int);
    return len;
}

/* Insere u na fila da geração (heap mínimo por índice), se ainda não estiver nela. */
static void dirty_queue_insert(KeyHeap *queue, unsigned char *in_gen, int u) {

    if (in_gen[u])
        return;
    in_gen[u] = 1;
    heap_push(queue, 0, 0, u);
}

typedef struct {
    unsigned long dirty_candidates;
    unsigned long border_trials;
} BorderRefineDiag;

/*
 * Avalia migração de v (borda) com detach único da origem e rollback barato de E_c.
 * Retorna 1 se houve migração; best_* só válidos se retorno 1 ou best==cur.
 */
static int border_vertex_pick_twins(GraphCache *gc, GraphStats *live, GraphStatsWorkspace *w, Partition *p,
                                    CommMemberIndex *idx, int v, int **adj, int *deg, FILE *dbg,
                                    int *out_best, double *out_sig, double *out_tau, double *out_twins,
                                    BorderRefineDiag *diag, double base_sig, double base_tau, double base_twins) {

    int C = p->num_communities;
    int cur = p->community[v];
    int best = cur;
    double best_val = base_twins;
    double best_sig = base_sig;
    double best_tau = base_tau;

    int need_eff = live->integrity == INTEGRITY_S1;
    double e_cur_saved = need_eff ? live->community_efficiency[cur] : 0.0;

    graph_stats_move_vertex_structural(live, w, gc->adj, gc->deg, p, v, -1);
    if (need_eff)
        graph_stats_recompute_efficiency(live, w, gc->adj, gc->deg, p, cur);

    if (++idx->cand_gen == 0) {
        memset(idx->cand_mark, 0, (size_t)C * sizeof(unsigned));
        idx->cand_gen = 1;
    }
    unsigned gen = idx->cand_gen;

    for (int i = 0; i < deg[v]; i++) {
        int c = p->community[adj[v][i]];
        if (c < 0 || c >= C || c == cur || idx->cand_mark[c] == gen)
            continue;
        idx->cand_mark[c] = gen;
        diag->border_trials++;

        double e_c_saved = need_eff ? live->community_efficiency[c] : 0.0;
        graph_stats_move_vertex_structural(live, w, gc->adj, gc->deg, p, v, c);
        if (need_eff)
            graph_stats_recompute_efficiency(live, w, gc->adj, gc->deg, p, c);

        double sigc, tauc, twc;
        eval_objective_live(live, p, &sigc, &tauc, &twc);

        graph_stats_move_vertex_structural(live, w, gc->adj, gc->deg, p, v, -1);
        if (need_eff)
            live->community_efficiency[c] = e_c_saved;

        if (dbg)
            fprintf(dbg, "    mover para %d: σ=%.4f τ=%.4f twins=%.4f\n", c, sigc, tauc, twc);
        if (twc > best_val) {
            best_val = twc;
            best = c;
            best_sig = sigc;
            best_tau = tauc;
        }
    }


    if (best == cur) {
        graph_stats_move_vertex_structural(live, w, gc->adj, gc->deg, p, v, cur);
        if (need_eff)
            live->community_efficiency[cur] = e_cur_saved;
        *out_best = cur;
        *out_sig = base_sig;
        *out_tau = base_tau;
        *out_twins = base_twins;
        return 0;
    }

    graph_stats_move_vertex_structural(live, w, gc->adj, gc->deg, p, v, best);
    if (need_eff)
        graph_stats_recompute_efficiency(live, w, gc->adj, gc->deg, p, best);

    comm_index_remove(idx, v, cur);
    comm_index_add(idx, v, best);

    *out_best = best;
    *out_sig = best_sig;
    *out_tau = best_tau;
    *out_twins = best_val;
    return 1;
}

/*
 * Refinamento de bordas (twins) até estabilidade local. Retorna 1 se houve alguma migração.
 * Candidatos: nós de borda (vizinho noutra comunidade) que tocam alguma comunidade em
 * `affected_seed` (própria comunidade ou vizinho). Na 1.ª chamada externa, marcar todas
 * as comunidades em `affected_seed`; após um lote na Etapa 4, todas as comunidades que
 * absorveram outra são marcadas.
 * Para cada vértice candidato, os destinos possíveis são somente as comunidades de seus
 * vizinhos diretos.
 * Em varreduras internas, cada migração marca a comunidade de origem para a próxima varredura.
 * Se dbg != NULL, escreve em Fase3_debug.txt (aberto pelo chamador).
 */
static int refine_border_twins(GraphCache *gc, GraphStats *live, GraphStatsWorkspace *ws, Partition *p, int n,
                               int **adj, int *deg, unsigned char *excluded_2core, unsigned char *affected_seed,
                               FILE *dbg, int outer_macro_cycle) {

    int C = p->num_communities;

    if (dbg)
        fprintf(dbg,
                "\n############ Etapa 3 — refino de bordas | ciclo externo #%d ############\n",
                outer_macro_cycle);

    graph_stats_workspace_reset_diag(ws);

    CommMemberIndex comm_idx;
    memset(&comm_idx, 0, sizeof(comm_idx));
    comm_index_build(&comm_idx, p, C, n);

    unsigned char *sweep_affected = calloc((size_t)C, 1);
    unsigned char *next_sweep = calloc((size_t)C, 1);
    int *gen_queue = malloc((size_t)n * sizeof(int));
    KeyHeap queue = {0};
    unsigned char *in_gen = calloc((size_t)n, 1);
    if (!sweep_affected || !next_sweep || !gen_queue || !in_gen) {
        fprintf(stderr, "refine_border_twins: falha ao alocar.\n");
        exit(1);
    }
    memcpy(sweep_affected, affected_seed, (size_t)C);

    BorderRefineDiag diag = {0, 0};
    int changed_any = 0;
    int changed = 1;
    int guard = 0;
    int objective_valid = 0;
    double current_sig = 0.0;
    double current_tau = 0.0;
    double current_twins = 0.0;

    while (changed && guard++ < n * 4) {
        changed = 0;

        int border_count = 0;
        int gen_len = dirty_queue_build(gen_queue, in_gen, n, C, &comm_idx, sweep_affected, excluded_2core, adj,
                                        deg, p->community);

        if (dbg) {
            fprintf(dbg, "\n--- Varredura interna %d ---\n", guard);
            affected_dbg_list(dbg, sweep_affected, C);
            fprintf(dbg, "  candidatos sujos nesta geração: %d\n", gen_len);
        }

        memset(next_sweep, 0, (size_t)C);

        /* gen_queue vem ordenada; o heap mínimo devolve a mesma ordem, inclusive com inserções u > v. */
        queue.len = 0;
        for (int qi = 0; qi < gen_len; qi++)
            heap_push(&queue, 0, 0, gen_queue[qi]);

        while (queue.len > 0) {
            int v = heap_pop(&queue).v;
            int cur = p->community[v];

            border_count++;
            diag.dirty_candidates++;

            if (!objective_valid) {
                eval_objective_live(live, p, &current_sig, &current_tau, &current_twins);
                objective_valid = 1;
            }
            double sig0 = current_sig;
            double tau0 = current_tau;
            double base = current_twins;

            if (dbg) {
                fprintf(dbg, "\n  vértice %d | comunidade atual = %d\n", v + 1, cur);
                fprintf(dbg,
                        "    ficar em %d: σ=%.4f τ=%.4f twins=%.4f\n",
                        cur, sig0, tau0, base);
            }

            int best = cur;
            double best_sig = sig0;
            double best_tau = tau0;
            double best_val = base;
            int migrated = border_vertex_pick_twins(gc, live, ws, p, &comm_idx, v, adj, deg, dbg, &best,
                                                    &best_sig, &best_tau, &best_val, &diag, sig0, tau0, base);

            if (dbg && migrated)
                fprintf(dbg, "    => [MIGRAÇÃO]\n");

            if (migrated) {
                changed = 1;
                changed_any = 1;
                current_sig = best_sig;
                current_tau = best_tau;
                current_twins = best_val;
                if (cur >= 0 && cur < C)
                    next_sweep[cur] = 1;

                for (int i = 0; i < deg[v]; i++) {
                    int u = adj[v][i];
                    if (u <= v)
                        continue;
                    if (border_refine_candidate(u, adj, deg, p->community, excluded_2core, sweep_affected, C))
                        dirty_queue_insert(&queue, in_gen, u);
                }
            }
        }

        if (dbg && border_count == 0)
            fprintf(dbg,
                    "  nenhum candidato de borda na área afetada\n");

        memcpy(sweep_affected, next_sweep, (size_t)C);
        memset(in_gen, 0, (size_t)n);
    }

    if (getenv("GRAPH_STATS_SELF_CHECK"))
        graph_stats_self_check_objective(live, gc->adj, gc->deg, gc->pairs, gc->np, p, 1e-9);

    if (dbg) {
        fprintf(dbg,
                "\n--- Fim Etapa 3 neste ciclo externo — alguma migração ocorreu: %s ---\n",
                changed_any ? "sim" : "não");
        fprintf(dbg,
                "  diagnóstico: candidatos=%lu trials=%lu bfs=%lu\n",
                diag.dirty_candidates, diag.border_trials, ws->bfs_calls);
    }

    free(in_gen);
    free(gen_queue);
    free(queue.e);
    free(next_sweep);
    free(sweep_affected);
    comm_index_free(&comm_idx, C);

    return changed_any;
}

/* Cada linha: índice denso do vértice e comunidade ("v c"). */

void save_partition(const char *filename, const Partition *p) {

    FILE *f = fopen(filename, "w");
    if (!f) {
        perror("save_partition");
        exit(1);
    }
    for (int i = 0; i < p->n; i++)
        fprintf(f, "%d %d\n", i, p->community[i]);
    fclose(f);
}

static void ensure_output_dir(const char *dir) {

    struct stat st;

    if (stat(dir, &st) == 0) {
        if (!S_ISDIR(st.st_mode)) {
            fprintf(stderr, "%s: not a directory\n", dir);
            exit(1);
        }
        return;
    }

    if (mkdir(dir, 0755) != 0) {
        perror(dir);
        exit(1);
    }
}

static void write_vertex_ids_if_needed(const char *output_dir, Partition *p, const int *vertex_orig_ids) {

    if (!vertex_orig_ids || !output_dir || p->n <= 0)
        return;
    char map_path[4096];
    join_path(map_path, sizeof(map_path), output_dir, "vertex_ids.txt");
    graph_save_vertex_ids(map_path, vertex_orig_ids, p->n);
}

static void save_partition_in_dir(const char *output_dir, const char *basename, Partition *p,
                                  const int *vertex_orig_ids) {

    char path[4096];
    join_path(path, sizeof(path), output_dir, basename);
    save_partition(path, p);
    write_vertex_ids_if_needed(output_dir, p, vertex_orig_ids);
}

/* Invoca plot_partition.py na cwd do processo (correr optim a partir da raiz do repositório). */

static void try_run_partition_plot(const char *edges_file, const char *part_path, const char *png_path,
                                   const char *title) {

    char cmd[8192];
    int n = snprintf(cmd, sizeof(cmd),
                       "python3 plot_partition.py \"%s\" \"%s\" -o \"%s\" --title \"%s\"", edges_file, part_path,
                       png_path, title ? title : "partition");
    if (n <= 0 || (size_t)n >= sizeof(cmd)) {
        fprintf(stderr, "try_run_partition_plot: comando demasiado longo\n");
        return;
    }
    int rc = system(cmd);
    if (rc != 0)
        fprintf(stderr,
                "  (aviso: plot %s não gerado — python3/plot_partition.py na cwd? código %d)\n", png_path, rc);
}

static void checkpoint_partition_and_plot(const char *output_dir, const char *edges_file, GraphCache *gc,
                                          Partition *p, const char *part_fname, const char *png_fname,
                                          const char *stage_title, const char *plot_title,
                                          const int *vertex_orig_ids, int debug) {

    if (!output_dir || !debug)
        return;
    char part_path[4096];
    char png_path[4096];
    join_path(part_path, sizeof(part_path), output_dir, part_fname);
    join_path(png_path, sizeof(png_path), output_dir, png_fname);
    save_partition(part_path, p);
    write_vertex_ids_if_needed(output_dir, p, vertex_orig_ids);
    print_partitioner_stage(stage_title, gc, p, debug);
    try_run_partition_plot(edges_file, part_path, png_path, plot_title ? plot_title : stage_title);
}

/* Métricas no terminal (só com debug); ficheiros por fase são opcionais (output_dir + debug). */

static void print_partitioner_stage(const char *titulo, GraphCache *gc, Partition *p, int debug) {

    if (!debug)
        return;

    fprintf(stdout, "\n--- %s ---\n", titulo);
    fprintf(stdout, "  variantes: %s × %s × %s\n", attractivity_name(gc->attractivity),
            insularity_name(gc->insularity), integrity_name(gc->integrity));

    GraphStats s = graph_stats_for_partition(gc, p);

    double sigma, tau;
    objective_metrics(&s, p, &sigma, &tau);

    fprintf(stdout, "  integridade:      %.6f\n", sigma);
    fprintf(stdout, "  atratividade:     %.6f\n", tau);
    fprintf(stdout, "  twins:        %.6f\n", sigma * tau);
    fprintf(stdout, "  modularidade Q:     %.6f\n", modularity(&s, p));

    free_graph_stats(&s);
}

Partition partition_by_triangles(const char *edges_file, const PartitionerOptions *opts_in) {

    PartitionerOptions default_opts = PARTITIONER_OPTIONS_DEFAULT;
    const PartitionerOptions *opts = opts_in ? opts_in : &default_opts;
    const char *output_dir = opts->output_dir;
    int debug = opts->debug;

    int n_raw;
    int *pairs;
    size_t np;
    int *vertex_orig_ids = NULL;

    graph_load_edges_dense(edges_file, &n_raw, &pairs, &np, &vertex_orig_ids);

    /* Sem arestas / sem vértices após remapeamento denso. */

    if (n_raw <= 0 || pairs == NULL || np == 0) {
        Partition p;
        p.community = NULL;
        p.n = 0;
        p.num_communities = 0;
        free(pairs);
        free(vertex_orig_ids);
        return p;
    }

    int n = n_raw;

    /* Grafo em memória: graus + listas de adjacência. */

    int *deg = calloc((size_t)n, sizeof(int));
    degree_from_pairs(n, pairs, np, deg);

    int **adj = malloc((size_t)n * sizeof(int *));
    for (int i = 0; i < n; i++)
        adj[i] = malloc((size_t)deg[i] * sizeof(int));
    build_sorted_adj(n, pairs, np, adj, deg);

    /* Um único workspace para todos os moves incrementais (Etapas 2–5). */
    GraphStatsWorkspace ws;
    int max_deg = 0;
    for (int i = 0; i < n; i++) {
        if (deg[i] > max_deg)
            max_deg = deg[i];
    }
    graph_stats_workspace_init(&ws, n, max_deg);

    GraphCache gc;
    gc.n = n;
    gc.pairs = pairs;
    gc.np = np;
    gc.adj = adj;
    gc.deg = deg;
    gc.attractivity = opts->attractivity;
    gc.insularity = opts->insularity;
    gc.integrity = opts->integrity;
    gc.neighbor_candidates = opts->neighbor_candidates;

    int *tri_count = malloc((size_t)n * sizeof(int));
    count_triangle_incidence(n, adj, deg, tri_count);

    int *tri_count_initial = malloc((size_t)n * sizeof(int));
    memcpy(tri_count_initial, tri_count, (size_t)n * sizeof(int));

    int *assigned = malloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++)
        assigned[i] = -1;

    unsigned char *alive = calloc((size_t)n, 1);
    for (int i = 0; i < n; i++)
        alive[i] = 1;

    unsigned char *mark = calloc((size_t)n, 1);
    int *seeds = malloc((size_t)n * sizeof(int));
    int *tri_at_seed = malloc((size_t)n * sizeof(int));
    int n_seeds = 0;

    int num_comm = 0;
    if (opts->initial == INITIAL_P2) {
        /*
         * P2: cada vértice no 2-core é a sua comunidade; fora do núcleo permanece -1
         * (Fase 5 usa vizinhos cinza — community < 0).
         */
        unsigned char *in_2core = compute_2core_membership(n, adj, deg);
        for (int v = 0; v < n; v++) {
            if (in_2core[v])
                assigned[v] = num_comm++;
        }
        free(in_2core);
        free(alive);
        free(mark);
    } else {
        /*
         * P1 — fase gulosa: semente com maior tri_count, fecho triangular,
         * nova comunidade; remove vértices do restante e atualiza tri_count por delta.
         */
        KeyHeap heap = {0};
        for (int v = 0; v < n; v++) {
            if (tri_count[v] > 0)
                heap_push(&heap, -tri_count[v], 0, v);
        }
        int *closure = malloc((size_t)n * sizeof(int));

        for (;;) {
            int u = pop_max_tri_alive(&heap, tri_count, alive);
            if (u < 0)
                break;

            seeds[n_seeds] = u;
            tri_at_seed[n_seeds] = tri_count[u];
            n_seeds++;

            int len = triangle_closure_list(u, adj, deg, alive, mark, closure);

            for (int i = 0; i < len; i++) {
                if (assigned[closure[i]] < 0)
                    assigned[closure[i]] = num_comm;
            }
            num_comm++;

            for (int i = 0; i < len; i++) {
                int v = closure[i];
                alive[v] = 0;
                remove_vertex_from_triangle_counts(v, adj, deg, tri_count, alive, &heap);
            }
#ifdef PARTITIONER_GREEDY_SELF_CHECK
            assert_tri_count_matches_alive(n, adj, deg, alive, tri_count);
#endif
        }

        free(closure);
        free(heap.e);
        free(alive);
        free(mark);
    }

    if (num_comm == 0)
        num_comm = 1;

    unsigned char *is_orphan = calloc((size_t)n, 1);
    unsigned char *excluded_2core = calloc((size_t)n, 1);
    for (int v = 0; v < n; v++) {
        if (assigned[v] < 0)
            is_orphan[v] = 1;
    }

    Partition p;
    p.n = n;
    p.num_communities = num_comm;
    p.community = malloc((size_t)n * sizeof(int));
    memcpy(p.community, assigned, (size_t)n * sizeof(int));
    free(assigned);

    /*
     * 2-core: fora do núcleo → rótulo -1 e excluídos de F2–F4; atribuição por twins no fim do pipeline.
     */
    {
        unsigned char *in_2core = compute_2core_membership(n, adj, deg);
        int n_core = 0;
        for (int v = 0; v < n; v++) {
            if (in_2core[v]) {
                n_core++;
            } else {
                p.community[v] = -1;
                is_orphan[v] = 0;
                excluded_2core[v] = 1;
            }
        }
        free(in_2core);
        if (debug)
            fprintf(stdout,
                    "\n  2-core: %d / %d vértices no núcleo; fora → -1 até etapa final (twins).\n",
                    n_core, n);
    }

    /*
     * Fase1.txt: -1 = órfão (triângulo) ou fora do 2-core. Órfãos permanecem -1 até a Etapa 2.
     */

    if (output_dir && debug) {
        ensure_output_dir(output_dir);
        write_fase1_debug(output_dir, n, tri_count_initial, seeds, tri_at_seed, n_seeds, &p, is_orphan,
                          excluded_2core, num_comm);
        save_partition_in_dir(output_dir, "Fase1.txt", &p, vertex_orig_ids);
    } else if (output_dir) {
        ensure_output_dir(output_dir);
    }

    GraphStats live = graph_stats_for_partition(&gc, &p);
    if (getenv("GRAPH_STATS_SELF_CHECK"))
        graph_stats_self_check_objective(&live, adj, deg, pairs, np, &p, 1e-9);

    if (debug) {
        fprintf(stdout, "\n========== Particionador: diagnóstico por etapa ==========\n");
        print_partitioner_stage(
            "Etapa 1 — Pós gulosa (re-ranking) e 2-core (órfãos; fora 2-core = -1 até etapa final)",
            &gc, &p, debug);
    }

    /* Fase 2: órfãos (-1) — maximização de twins entre todas as comunidades. */
    FILE *f2_dbg = NULL;
    if (output_dir && debug) {
        char path2[4096];
        join_path(path2, sizeof(path2), output_dir, "Fase2_debug.txt");
        f2_dbg = fopen(path2, "w");
        if (!f2_dbg)
            perror("Fase2_debug.txt");
        else {
            fprintf(f2_dbg,
                    "Etapa 2 — debug da atribuição de órfãos por twins\n"
                    "Objetivo: maximizar twins = σ·τ global; por candidatura listam-se σ, τ e twins.\n"
                    "Órfãos: vértices sem triângulos na gulosa; rótulos 1…n (índice denso + 1, como no plot).\n"
                    "Ordem: fronteira dinâmica (menos vizinhos cinza primeiro; empate: mais vizinhos atribuídos).\n\n");
        }
    }

    assign_orphans_by_frontier(&gc, &live, &ws, &p, n, adj, deg, is_orphan, excluded_2core, f2_dbg);
    if (getenv("GRAPH_STATS_SELF_CHECK"))
        graph_stats_self_check_objective(&live, adj, deg, pairs, np, &p, 1e-9);
    if (f2_dbg)
        fclose(f2_dbg);
    free(is_orphan);

    if (debug) {
        print_partitioner_stage("Etapa 2 — Após órfãos por twins", &gc, &p, debug);
        if (output_dir)
            save_partition_in_dir(output_dir, "Fase2.txt", &p, vertex_orig_ids);
    }

    free(tri_count);
    free(tri_count_initial);
    free(seeds);
    free(tri_at_seed);

    /*
     * Etapas 3 e 4:
     *   Cada volta: Etapa 3 (refino de bordas) → Etapa 4 (fusões sequenciais I1/I2/I3).
     */

    FILE *f3_dbg = NULL;
    FILE *f4_dbg = NULL;
    if (output_dir && debug) {
        char path3[4096];
        char path4[4096];
        join_path(path3, sizeof(path3), output_dir, "Fase3_debug.txt");
        join_path(path4, sizeof(path4), output_dir, "Fase4_debug.txt");
        f3_dbg = fopen(path3, "w");
        if (!f3_dbg)
            perror("Fase3_debug.txt");
        else {
            fprintf(f3_dbg,
                    "Etapa 3 — debug do refino de bordas\n"
                    "Objetivo: maximizar twins = σ·τ global; por candidatura listam-se σ, τ e twins.\n"
                    "Candidatos: nós de borda tocando comunidades afetadas; rótulos 1…n (índice denso + 1, como no plot).\n"
                    "Migração: linha \"=> [MIGRAÇÃO]\"; comunidade de origem entra na próxima varredura interna.\n\n");
        }
        f4_dbg = fopen(path4, "w");
        if (!f4_dbg)
            perror("Fase4_debug.txt");
    }

    int round = 0;
    int fase4_round = 0;
    int total_merges = 0;
    int guard = 0;
    int affected_C = p.num_communities;
    unsigned char *affected_seed = calloc((size_t)affected_C, 1);
    affected_mark_all(affected_seed, affected_C);

    while (guard++ < 512) {
        int borders_changed;
        int merged_count;
        int merged_C = 0;
        unsigned char *merged_communities = NULL;

        round++;
        borders_changed =
            refine_border_twins(&gc, &live, &ws, &p, n, adj, deg, excluded_2core, affected_seed, f3_dbg, round);
        if (output_dir && debug && (borders_changed || round == 1)) {
            char part_name[128];
            char plot_name[128];
            char st_title[192];
            char pl_title[160];
            snprintf(part_name, sizeof(part_name), "fase3_loop%02d.txt", round);
            snprintf(plot_name, sizeof(plot_name), "fase3_loop%02d.png", round);
            snprintf(st_title, sizeof(st_title), "Loop %d — Etapa 3 (refino de bordas)", round);
            snprintf(pl_title, sizeof(pl_title), "fase3 loop %d", round);
            checkpoint_partition_and_plot(output_dir, edges_file, &gc, &p, part_name, plot_name, st_title, pl_title,
                                          vertex_orig_ids, debug);
        }

        fase4_round++;
        if (f4_dbg && fase4_round > 1)
            fprintf(f4_dbg, "\n########## Fase 4 — chamada #%d ##########\n", fase4_round);

        merged_count = refine_insularity_community_merges(&p, &gc, &live, &ws, adj, deg, f4_dbg,
                                                          &merged_communities, &merged_C);
        if (merged_count > 0) {
            total_merges += merged_count;
            free(affected_seed);
            affected_C = merged_C;
            affected_seed = merged_communities;
            if (output_dir && debug) {
                char part_name[128];
                char plot_name[128];
                char st_title[192];
                char pl_title[160];
                snprintf(part_name, sizeof(part_name), "fase4_loop%02d.txt", fase4_round);
                snprintf(plot_name, sizeof(plot_name), "fase4_loop%02d.png", fase4_round);
                snprintf(st_title, sizeof(st_title), "Loop %d — Etapa 4 (%d fusões sequenciais)", fase4_round,
                         merged_count);
                snprintf(pl_title, sizeof(pl_title), "fase4 loop %d (%d fusões)", fase4_round, merged_count);
                checkpoint_partition_and_plot(output_dir, edges_file, &gc, &p, part_name, plot_name, st_title,
                                                pl_title, vertex_orig_ids, debug);
            }
        } else {
            free(merged_communities);
        }

        if (!borders_changed && merged_count == 0)
            break;

        if (merged_count == 0)
            affected_clear(affected_seed, affected_C);
    }

    free(affected_seed);

    if (f3_dbg)
        fclose(f3_dbg);
    if (f4_dbg)
        fclose(f4_dbg);

    if (debug)
        fprintf(stdout,
                "\n  Etapa 3↔4: %d volta(s), %d fusão(ões) na Etapa 4.\n",
                round, total_merges);
    if (guard >= 512 && debug)
        fprintf(stderr,
                "  Aviso: limite de 512 voltas Etapa 3↔4 — possível não convergência.\n");

    /*
     * Fora do 2-core: ainda com community == -1; escolher, entre todas, a comunidade que maximiza twins.
     * Mesma ordem por fronteira da Etapa 2; com --debug grava Fase5_debug.txt.
     */
    {
        FILE *f5_dbg = NULL;
        if (output_dir && debug) {
            char path5[4096];
            join_path(path5, sizeof(path5), output_dir, "Fase5_debug.txt");
            f5_dbg = fopen(path5, "w");
            if (!f5_dbg)
                perror("Fase5_debug.txt");
            else {
                fprintf(f5_dbg,
                        "Etapa final (Fase 5) — debug da atribuição fora do 2-core por twins\n"
                        "Objetivo: maximizar twins = σ·τ global; por candidatura listam-se σ, τ e twins.\n"
                        "Vértices: ainda com community == -1 após Etapas 2–4; rótulos 1…n (índice denso + 1, como no plot).\n"
                        "Ordem: fronteira dinâmica (menos vizinhos cinza primeiro; empate: mais vizinhos atribuídos).\n\n");
            }
        }

        int n_out_core = assign_orphans_by_frontier(&gc, &live, &ws, &p, n, adj, deg, NULL, NULL, f5_dbg);
        if (f5_dbg)
            fclose(f5_dbg);
        if (n_out_core > 0 && debug)
            fprintf(stdout,
                    "\n  Fora do 2-core: %d vértice(s) atribuído(s) por maximização de twins.\n",
                    n_out_core);
    }

    free(excluded_2core);

    if (debug)
        print_partitioner_stage(
            "Etapa final — Após bordas, insularidade e atribuição fora do 2-core (twins)",
            &gc, &p, debug);

    if (output_dir)
        save_partition_in_dir(output_dir, "partitions.txt", &p, vertex_orig_ids);

    free_graph_stats(&live);
    graph_stats_workspace_free(&ws);

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(deg);
    free(pairs);
    free(vertex_orig_ids);

    return p;
}
