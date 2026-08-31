/*
 * Particionamento por triângulos + duas fases objetivas.
 *
 * Fluxo principal (partition_by_triangles):
 *   1) Ler arestas → grafo simples (sem laços, sem arestas repetidas).
 *   2) Graus e listas de adjacência ordenadas (busca binária em vizinhança).
 *   3) Contar quantos triângulos cada vértice participa.
 *   4) Ordenar vértices por essa contagem (mais triângulos primeiro).
 *   5) Fase gulosa: sementes com triângulos formam comunidades pelo fecho triangular;
 *      se a semente tem vizinhos suficientes numa comunidade existente, absorve-se
 *      nessa comunidade em vez de abrir nova. Vértices sem triângulos → órfãos.
 *   5b) 2-core no grafo: remove-se iterativamente vértices de grau < 2 (cadeias / pendantes).
 *      Fora do 2-core → -1 (excluídos de F2–F4) até à etapa final (twins).
 *   6) Órfãos (triângulo): maximizar twins entre todas as comunidades;
 *      ordem por fronteira dinâmica (menos vizinhos ainda sem rótulo primeiro).
 *   7–8) Ciclo até convergência: alterna Etapa 3 (bordas) e Etapa 4 (lote de fusões disjuntas);
 *      continua enquanto houver migração de borda ou fusão (não exige ambas na mesma volta).
 *   9) Vértices fora do 2-core: atribuir comunidade por maximização de twins (mesma ordem por fronteira).
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include "partitioner.h"
#include "graph_stats.h"
#include "graph_load.h"
#include "objective.h"

/* Grafo já carregado em partition_by_triangles — evita reler arestas em cada métrica. */
typedef struct {
    int valid;
    int n;
    const int *pairs;
    size_t np;
    int **adj;
    const int *deg;
    AttractivityVariant attractivity;
    InsularityVariant insularity;
} GraphCache;

static void join_path(char *out, size_t cap, const char *dir, const char *name);

static void print_partitioner_stage(const char *titulo, GraphCache *gc, const char *edges_file, Partition *p,
                                    int debug);

static GraphStats graph_stats_for_partition(GraphCache *gc, const char *edges_file, Partition *p) {

    AttractivityVariant attr = (gc && gc->valid) ? gc->attractivity : ATTRACTIVITY_A1;
    if (gc && gc->valid)
        return compute_graph_stats_from_graph(gc->n, gc->pairs, gc->np, gc->adj, gc->deg, p, attr);
    return compute_graph_stats(edges_file, p, attr);
}

/* --- ordenação auxiliar (vizinhos e pares u≤v) --- */

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (x < y)
        return -1;
    if (x > y)
        return 1;
    return 0;
}

/* Vizinhança está ordenada → teste de aresta em O(log grau). */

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

/* Grau de cada vértice a partir da lista de arestas únicas. */

static void degree_from_pairs(int n, const int *pairs, size_t np, int *deg) {
    memset(deg, 0, (size_t)n * sizeof(int));
    for (size_t k = 0; k < np; k++) {
        int u = pairs[2 * k];
        int v = pairs[2 * k + 1];
        deg[u]++;
        deg[v]++;
    }
}

/*
 * Preenche adj[i] com os vizinhos de i (cada aresta insere u em adj[v] e v em adj[u]),
 * depois ordena cada lista para busca binária e enumeração de triângulos.
 */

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
        int *a = adj[i];
        int d = deg[i];
        if (d <= 1)
            continue;
        qsort(a, (size_t)d, sizeof(int), cmp_int);
    }
}

/*
 * Etapa 2 — Triângulos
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
                if (edge_in_sorted_list(adj[v], deg[v], w)) {
                    tri_count[u]++;
                    tri_count[v]++;
                    tri_count[w]++;
                }
            }
        }
    }
}

/* Mínimo de vizinhos já atribuídos à mesma comunidade para absorver em vez de semear. */
#define GREEDY_ABSORB_MIN_NEIGHBORS 2

/* Ordenação para a fase gulosa: mais triângulos primeiro; empate por índice. */

typedef struct {
    int idx;
    int tri;
} NodeTri;

static int cmp_node_tri_desc(const void *a, const void *b) {
    const NodeTri *na = (const NodeTri *)a;
    const NodeTri *nb = (const NodeTri *)b;
    if (na->tri != nb->tri)
        return nb->tri - na->tri;
    return na->idx - nb->idx;
}

/*
 * Conjunto usado ao abrir ou absorver numa comunidade a partir de u:
 * u e todo par de vizinhos (v,w) de u que formam triângulo (aresta v–w).
 */
static void mark_triangle_closure(int u, int n, int **adj, const int *deg, unsigned char *mark) {

    memset(mark, 0, (size_t)n);
    mark[u] = 1;

    const int *nu = adj[u];
    int du = deg[u];
    for (int i = 0; i < du; i++) {
        int v = nu[i];
        for (int j = i + 1; j < du; j++) {
            int w = nu[j];
            if (edge_in_sorted_list(adj[v], deg[v], w)) {
                mark[v] = 1;
                mark[w] = 1;
            }
        }
    }
}

/*
 * 1 se existir triângulo (u,v,w) com v e w vizinhos de u já na comunidade c.
 */
static int shares_triangle_with_community(int u, int c, int **adj, const int *deg, const int *assigned) {

    const int *nu = adj[u];
    int du = deg[u];

    for (int i = 0; i < du; i++) {
        int v = nu[i];
        if (assigned[v] != c)
            continue;
        for (int j = i + 1; j < du; j++) {
            int w = nu[j];
            if (assigned[w] != c)
                continue;
            if (edge_in_sorted_list(adj[v], deg[v], w))
                return 1;
        }
    }
    return 0;
}

/*
 * Comunidade dominante entre vizinhos já atribuídos de u.
 * Absorve só se houver ≥ GREEDY_ABSORB_MIN_NEIGHBORS vizinhos em c e triângulo com c.
 */
static int greedy_absorb_target(int u, int **adj, const int *deg, const int *assigned, int num_comm) {

    if (num_comm <= 0)
        return -1;

    int *nbr_count = calloc((size_t)num_comm, sizeof(int));
    const int *nu = adj[u];
    int du = deg[u];

    for (int i = 0; i < du; i++) {
        int c = assigned[nu[i]];
        if (c >= 0 && c < num_comm)
            nbr_count[c]++;
    }

    int best_c = -1;
    int best_n = 0;
    for (int c = 0; c < num_comm; c++) {
        if (nbr_count[c] > best_n || (nbr_count[c] == best_n && best_c >= 0 && c < best_c)) {
            best_n = nbr_count[c];
            best_c = c;
        }
    }

    free(nbr_count);

    if (best_n >= GREEDY_ABSORB_MIN_NEIGHBORS && best_c >= 0 &&
        shares_triangle_with_community(u, best_c, adj, deg, assigned))
        return best_c;
    return -1;
}

/* σ, τ e twins — usa grafo em memória quando GraphCache válido. */
static void eval_objective_all(GraphCache *gc, const char *edges_file, Partition *p, double *out_sigma,
                               double *out_tau, double *out_twins) {

    GraphStats s = graph_stats_for_partition(gc, edges_file, p);
    objective_metrics(&s, p, out_sigma, out_tau);
    if (out_twins)
        *out_twins = *out_sigma * *out_tau;
    free_graph_stats(&s);
}

/* Coloca v na comunidade, entre todas as existentes, que maximiza twins global. */
static int assign_vertex_max_twins(GraphCache *gc, const char *edges_file, Partition *p, int v, FILE *dbg,
                                   int proc_order, int gray_nbr, int assigned_nbr) {

    int cur = p->community[v];
    int best_c = cur >= 0 ? cur : 0;
    double best_obj = -1.0;
    double best_sig = 0.0;
    double best_tau = 0.0;

    if (p->num_communities <= 0)
        return 0;

    if (dbg) {
        /* Rótulo 1…n como no plot_partition.py (índice denso + 1). */
        if (proc_order > 0)
            fprintf(dbg,
                    "\n  vértice %d | gray_nbr=%d assigned_nbr=%d | processamento #%d\n",
                    v + 1, gray_nbr, assigned_nbr, proc_order);
        else
            fprintf(dbg, "\n  vértice %d\n", v + 1);
    }

    for (int c = 0; c < p->num_communities; c++) {
        p->community[v] = c;
        double sig, tau, tw;
        eval_objective_all(gc, edges_file, p, &sig, &tau, &tw);
        if (dbg)
            fprintf(dbg, "    comunidade %d: σ=%.4f τ=%.4f twins=%.4f\n", c, sig, tau, tw);
        if (tw > best_obj) {
            best_obj = tw;
            best_c = c;
            best_sig = sig;
            best_tau = tau;
        }
    }

    p->community[v] = best_c;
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
static int assign_orphans_by_frontier(GraphCache *gc, const char *edges_file, Partition *p, int n, int **adj,
                                      int *deg, const unsigned char *is_orphan, const unsigned char *excluded,
                                      FILE *dbg) {

    int *gray_nbr = calloc((size_t)n, sizeof(int));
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

    int proc = 0;
    while (k > 0) {
        int best_v = -1;
        int best_gray = n + 1;
        int best_assigned = -1;

        for (int v = 0; v < n; v++) {
            if (!pending[v])
                continue;
            if (best_v < 0 || gray_nbr[v] < best_gray ||
                (gray_nbr[v] == best_gray && assigned_nbr[v] > best_assigned) ||
                (gray_nbr[v] == best_gray && assigned_nbr[v] == best_assigned && v < best_v)) {
                best_gray = gray_nbr[v];
                best_assigned = assigned_nbr[v];
                best_v = v;
            }
        }

        if (best_v < 0)
            break;

        proc++;
        assign_vertex_max_twins(gc, edges_file, p, best_v, dbg, proc, gray_nbr[best_v], assigned_nbr[best_v]);

        pending[best_v] = 0;
        k--;

        for (int i = 0; i < deg[best_v]; i++) {
            int u = adj[best_v][i];
            if (!pending[u])
                continue;
            gray_nbr[u]--;
            assigned_nbr[u]++;
        }
    }

    free(gray_nbr);
    free(assigned_nbr);
    free(pending);
    return proc;
}

static void write_fase1_debug(const char *output_dir, int n, const NodeTri *order, const int *tri_count,
                              const Partition *p, const unsigned char *is_orphan,
                              const unsigned char *excluded_2core, int num_comm) {

    char path[4096];
    join_path(path, sizeof(path), output_dir, "Fase1_debug.txt");
    FILE *dbg = fopen(path, "w");
    if (!dbg) {
        perror("Fase1_debug.txt");
        return;
    }

    fprintf(dbg,
            "Etapa 1 — debug da formação inicial de comunidades\n"
            "Critério: quantidade de triângulos em que cada vértice participa (tri_count).\n"
            "Ordem gulosa: maior tri_count primeiro.\n"
            "Rótulos: 1…n (índice denso + 1, como no plot). Comunidade -1 = órfão ou fora do 2-core.\n\n");

    int n_orphan = 0;
    int n_out_core = 0;
    int n_assigned = 0;

    fprintf(dbg, "--- Vértices (ordem gulosa) ---\n");
    for (int t = 0; t < n; t++) {
        int v = order[t].idx;
        const int vid = v;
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
                vid + 1, tri_count[v], c, status);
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

/* Todos os vértices de `from` passam a `into`; não altera num_communities até compactar. */

static void merge_community_into(Partition *p, int from, int into) {

    if (from == into)
        return;

    for (int i = 0; i < p->n; i++) {
        if (p->community[i] == from)
            p->community[i] = into;
    }
}

typedef struct {
    int from;
    int into;
    long margin;
} MergeCandidate;

static int cmp_merge_candidate(const void *a, const void *b) {
    const MergeCandidate *ca = (const MergeCandidate *)a;
    const MergeCandidate *cb = (const MergeCandidate *)b;

    if (ca->margin != cb->margin)
        return ca->margin > cb->margin ? -1 : 1;
    if (ca->from != cb->from)
        return ca->from < cb->from ? -1 : 1;
    if (ca->into != cb->into)
        return ca->into < cb->into ? -1 : 1;
    return 0;
}

/*
 * Fase 4 — filtro de insularidade em lote disjunto (I1/I2/I3 via gc->insularity):
 * 1) Um único snapshot identifica todos os pares candidatos.
 * 2) Ordena-os por margem decrescente e seleciona um emparelhamento: cada comunidade participa
 *    de no máximo uma fusão nesta chamada.
 * 3) Aplica o lote sem descobrir novos candidatos e compacta os rótulos uma única vez.
 * Retorna a quantidade de fusões. Se merged_communities != NULL, devolve um vetor recém-alocado
 * que marca, após a compactação, todas as comunidades que absorveram outra; merged_C recebe
 * o tamanho do vetor. O chamador deve libertá-lo.
 * `dbg` é opcional; o chamador abre/fecha o ficheiro (vários ciclos externos).
 */
static int refine_insularity_community_merges(Partition *p, GraphCache *gc, const char *edges_file, FILE *dbg,
                                              unsigned char **merged_communities, int *merged_C) {

    int C = p->num_communities;
    InsularityVariant iv = (gc && gc->valid) ? gc->insularity : INSULARITY_I1;

    if (merged_communities)
        *merged_communities = NULL;
    if (merged_C)
        *merged_C = C;

    if (C <= 1) {
        partition_dbg_emit(dbg,
                         "\n--- Fase 4 debug: uma comunidade; fim do filtro neste passo. ---\n");
        return 0;
    }

    GraphStats s = graph_stats_for_partition(gc, edges_file, p);

    partition_dbg_emit(dbg, "\n========== Fase 4 — filtro de insularidade %s / lote disjunto ==========\n",
                       insularity_name(iv));
    partition_dbg_emit(dbg, "  comunidades K = %d\n", C);
    if (iv == INSULARITY_I1)
        partition_dbg_emit(dbg,
                           "  Par (k,j): nk nj | T_in(from) | T_cross(from,into) | fundir se T_in < T_cross\n");
    else if (iv == INSULARITY_I2)
        partition_dbg_emit(dbg,
                           "  Par (k,j): nk nj | E_in(from) | e(from,into) | fundir se E_in <= e\n");
    else
        partition_dbg_emit(dbg,
                           "  Par (k,j): nk nj | T_in(from) | E_tri(from,into) | fundir se T_in <= E_tri\n");

    size_t max_candidates = (size_t)C * (size_t)(C - 1) / 2;
    MergeCandidate *candidates = malloc(max_candidates * sizeof(MergeCandidate));
    size_t candidate_count = 0;

    for (int k = 0; k < C; k++) {
        for (int j = k + 1; j < C; j++) {

            int nk = s.community_size[k];
            int nj = s.community_size[j];
            long e_kj = s.inter_edges[k][j];
            int from;
            int into;

            if (nk < nj) {
                from = k;
                into = j;
            } else if (nj < nk) {
                from = j;
                into = k;
            } else {
                from = k;
                into = j;
            }

            long left = 0;
            long right = 0;
            int merge_ok = 0;
            long margin = 0;

            if (iv == INSULARITY_I1) {
                left = s.internal_triangles[from];
                right = s.cross_triangles[from][into];
                merge_ok = (e_kj > 0 && left < right);
                margin = right - left;
            } else if (iv == INSULARITY_I2) {
                left = s.internal_edges[from];
                right = s.inter_edges[from][into];
                merge_ok = (e_kj > 0 && left <= right);
                margin = right - left;
            } else {
                left = s.internal_triangles[from];
                right = s.cross_triangle_cut_edges[from][into];
                merge_ok = (e_kj > 0 && left <= right);
                margin = right - left;
            }

            partition_dbg_emit(dbg,
                             "    (%2d,%2d) | %3d %3d | %4ld | %4ld | %s\n",
                             k, j, nk, nj, left, right, merge_ok ? "SIM" : "não");

            if (merge_ok) {
                candidates[candidate_count].from = from;
                candidates[candidate_count].into = into;
                candidates[candidate_count].margin = margin;
                candidate_count++;
            }
        }
    }

    free_graph_stats(&s);

    if (candidate_count == 0) {
        free(candidates);
        partition_dbg_emit(dbg, "  >>> Paragem: nenhum par candidato sob %s.\n", insularity_name(iv));
        partition_dbg_emit(dbg, "\n--- Fim do filtro (0 fusões) ---\n");
        return 0;
    }

    qsort(candidates, candidate_count, sizeof(MergeCandidate), cmp_merge_candidate);

    unsigned char *touched = calloc((size_t)C, 1);
    unsigned char *survivor_old = calloc((size_t)C, 1);
    int merge_count = 0;

    partition_dbg_emit(dbg, "  Candidatos aprovados no snapshot: %zu\n", candidate_count);
    for (size_t i = 0; i < candidate_count; i++) {
        int from = candidates[i].from;
        int into = candidates[i].into;

        if (touched[from] || touched[into]) {
            partition_dbg_emit(dbg,
                             "  >>> Ignorar %d -> %d (margem %ld): comunidade já usada no lote\n",
                             from, into, candidates[i].margin);
            continue;
        }

        touched[from] = 1;
        touched[into] = 1;
        survivor_old[into] = 1;
        partition_dbg_emit(dbg,
                         "  >>> Fundir comunidade %d na %d (margem congelada = %ld)\n",
                         from, into, candidates[i].margin);
        merge_community_into(p, from, into);
        merge_count++;
    }

    int *old_to_new = malloc((size_t)C * sizeof(int));
    relabel_compact_map(p, old_to_new);

    if (merged_C)
        *merged_C = p->num_communities;
    if (merged_communities) {
        unsigned char *affected = calloc((size_t)p->num_communities, 1);
        for (int old = 0; old < C; old++) {
            if (survivor_old[old] && old_to_new[old] >= 0)
                affected[old_to_new[old]] = 1;
        }
        *merged_communities = affected;
    }

    free(old_to_new);
    free(survivor_old);
    free(touched);
    free(candidates);

    partition_dbg_emit(dbg, "\n--- Fim do filtro (%d fusão(ões) disjunta(s) aplicada(s)) ---\n", merge_count);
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

/* Tem pelo menos um vizinho noutra comunidade → candidato ao refinamento. */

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
static int refine_border_twins(GraphCache *gc, const char *edges_file, Partition *p, int n, int **adj, int *deg,
                               unsigned char *excluded_2core, unsigned char *affected_seed, FILE *dbg,
                               int outer_macro_cycle) {

    int C = p->num_communities;

    if (dbg)
        fprintf(dbg,
                "\n############ Etapa 3 — refino de bordas | ciclo externo #%d ############\n",
                outer_macro_cycle);

    unsigned char *sweep_affected = calloc((size_t)C, 1);
    unsigned char *next_sweep = calloc((size_t)C, 1);
    unsigned char *candidate_seen = calloc((size_t)C, 1);
    memcpy(sweep_affected, affected_seed, (size_t)C);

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

        if (dbg) {
            fprintf(dbg, "\n--- Varredura interna %d ---\n", guard);
            affected_dbg_list(dbg, sweep_affected, C);
        }

        memset(next_sweep, 0, (size_t)C);

        for (int v = 0; v < n; v++) {
            if (excluded_2core[v])
                continue;
            if (!is_border_vertex(v, adj, deg, p->community))
                continue;
            if (!touches_affected_community(v, adj, deg, p->community, sweep_affected, C))
                continue;

            border_count++;
            const int vid = v;

            int cur = p->community[v];
            if (!objective_valid) {
                eval_objective_all(gc, edges_file, p, &current_sig, &current_tau, &current_twins);
                objective_valid = 1;
            }
            double sig0 = current_sig;
            double tau0 = current_tau;
            double base = current_twins;
            int best = cur;
            double best_val = base;
            double best_sig = sig0;
            double best_tau = tau0;

            if (dbg) {
                fprintf(dbg, "\n  vértice %d | comunidade atual = %d\n", vid + 1, cur);
                fprintf(dbg,
                        "    ficar em %d: σ=%.4f τ=%.4f twins=%.4f\n",
                        cur, sig0, tau0, base);
            }

            memset(candidate_seen, 0, (size_t)C);
            for (int i = 0; i < deg[v]; i++) {
                int c = p->community[adj[v][i]];
                if (c < 0 || c >= C || c == cur || candidate_seen[c])
                    continue;
                candidate_seen[c] = 1;
                p->community[v] = c;
                double sigc, tauc, twc;
                eval_objective_all(gc, edges_file, p, &sigc, &tauc, &twc);
                if (dbg)
                    fprintf(dbg, "    mover para %d: σ=%.4f τ=%.4f twins=%.4f\n", c, sigc, tauc, twc);
                if (twc > best_val) {
                    best_val = twc;
                    best = c;
                    best_sig = sigc;
                    best_tau = tauc;
                }
            }

            p->community[v] = best;

            if (dbg && best != cur)
                fprintf(dbg, "    => [MIGRAÇÃO]\n");

            if (best != cur) {
                changed = 1;
                changed_any = 1;
                current_sig = best_sig;
                current_tau = best_tau;
                current_twins = best_val;
                if (cur >= 0 && cur < C)
                    next_sweep[cur] = 1;
            }
        }

        if (dbg && border_count == 0)
            fprintf(dbg,
                    "  nenhum candidato de borda na área afetada\n");

        memcpy(sweep_affected, next_sweep, (size_t)C);
    }

    free(next_sweep);
    free(sweep_affected);
    free(candidate_seen);

    if (dbg)
        fprintf(dbg,
                "\n--- Fim Etapa 3 neste ciclo externo — alguma migração ocorreu: %s ---\n",
                changed_any ? "sim" : "não");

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

static void join_path(char *out, size_t cap, const char *dir, const char *name) {

    size_t n = strlen(dir);
    if (n > 0 && dir[n - 1] == '/')
        snprintf(out, cap, "%s%s", dir, name);
    else
        snprintf(out, cap, "%s/%s", dir, name);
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
    print_partitioner_stage(stage_title, gc, edges_file, p, debug);
    try_run_partition_plot(edges_file, part_path, png_path, plot_title ? plot_title : stage_title);
}

/* Métricas no terminal (só com debug); ficheiros por fase são opcionais (output_dir + debug). */

static void print_partitioner_stage(const char *titulo, GraphCache *gc, const char *edges_file, Partition *p,
                                    int debug) {

    if (!debug)
        return;

    fprintf(stdout, "\n--- %s ---\n", titulo);
    if (gc)
        fprintf(stdout, "  variantes: %s × %s\n", attractivity_name(gc->attractivity),
                insularity_name(gc->insularity));

    GraphStats s = graph_stats_for_partition(gc, edges_file, p);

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
    build_adj(n, pairs, np, adj, deg);

    GraphCache gc;
    gc.valid = 1;
    gc.n = n;
    gc.pairs = pairs;
    gc.np = np;
    gc.adj = adj;
    gc.deg = deg;
    gc.attractivity = opts->attractivity;
    gc.insularity = opts->insularity;

    int *tri_count = malloc((size_t)n * sizeof(int));
    count_triangle_incidence(n, adj, deg, tri_count);

    NodeTri *order = malloc((size_t)n * sizeof(NodeTri));
    for (int i = 0; i < n; i++) {
        order[i].idx = i;
        order[i].tri = tri_count[i];
    }
    qsort(order, (size_t)n, sizeof(NodeTri), cmp_node_tri_desc);

    int *assigned = malloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++)
        assigned[i] = -1;

    unsigned char *mark = malloc((size_t)n);

    /*
     * Fase gulosa — sementes com absorção por vizinhança.
     * Candidato a absorção: ≥ GREEDY_ABSORB_MIN_NEIGHBORS vizinhos na comunidade dominante e
     * triângulo com essa comunidade; funde o fecho só se a maioria do fecho já estiver nela;
     * caso contrário abre nova comunidade pelo fecho triangular.
     */
    int num_comm = 0;
    for (int t = 0; t < n; t++) {
        int u = order[t].idx;
        if (assigned[u] >= 0)
            continue;
        if (tri_count[u] == 0)
            continue;

        int absorb = greedy_absorb_target(u, adj, deg, assigned, num_comm);
        mark_triangle_closure(u, n, adj, deg, mark);

        if (absorb >= 0) {
            int in_absorb = 0;
            int free_in_closure = 0;
            for (int v = 0; v < n; v++) {
                if (!mark[v])
                    continue;
                if (assigned[v] == absorb)
                    in_absorb++;
                else if (assigned[v] < 0)
                    free_in_closure++;
            }
            if (in_absorb >= GREEDY_ABSORB_MIN_NEIGHBORS && in_absorb > free_in_closure) {
                for (int v = 0; v < n; v++) {
                    if (!mark[v])
                        continue;
                    if (assigned[v] < 0)
                        assigned[v] = absorb;
                }
                continue;
            }
        }

        for (int v = 0; v < n; v++) {
            if (!mark[v])
                continue;
            if (assigned[v] < 0)
                assigned[v] = num_comm;
        }
        num_comm++;
    }

    free(mark);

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
        write_fase1_debug(output_dir, n, order, tri_count, &p, is_orphan, excluded_2core, num_comm);
        save_partition_in_dir(output_dir, "Fase1.txt", &p, vertex_orig_ids);
    } else if (output_dir) {
        ensure_output_dir(output_dir);
    }

    if (debug) {
        fprintf(stdout, "\n========== Particionador: diagnóstico por etapa ==========\n");
        print_partitioner_stage(
            "Etapa 1 — Pós gulosa (absorção) e 2-core (órfãos; fora 2-core = -1 até etapa final)",
            &gc, edges_file, &p, debug);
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

    assign_orphans_by_frontier(&gc, edges_file, &p, n, adj, deg, is_orphan, excluded_2core, f2_dbg);
    if (f2_dbg)
        fclose(f2_dbg);
    free(is_orphan);

    if (debug) {
        print_partitioner_stage("Etapa 2 — Após órfãos por twins", &gc, edges_file, &p, debug);
        if (output_dir)
            save_partition_in_dir(output_dir, "Fase2.txt", &p, vertex_orig_ids);
    }

    free(tri_count);
    free(order);

    /*
     * Etapas 3 e 4:
     *   Cada volta: Etapa 3 (refino de bordas) → Etapa 4 (lote de fusões disjuntas).
     *   Os candidatos do lote vêm de um único snapshot; novos candidatos só podem surgir
     *   depois do refino de borda da volta seguinte.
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
    int extra_rounds = 0;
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
            refine_border_twins(&gc, edges_file, &p, n, adj, deg, excluded_2core, affected_seed, f3_dbg, round);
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

        merged_count =
            refine_insularity_community_merges(&p, &gc, edges_file, f4_dbg, &merged_communities, &merged_C);
        if (merged_count > 0) {
            extra_rounds += merged_count;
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
                snprintf(st_title, sizeof(st_title), "Loop %d — Etapa 4 (%d fusões disjuntas)", fase4_round,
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
                round, extra_rounds);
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

        int n_out_core = assign_orphans_by_frontier(&gc, edges_file, &p, n, adj, deg, NULL, NULL, f5_dbg);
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
            &gc, edges_file, &p, debug);

    if (output_dir)
        save_partition_in_dir(output_dir, "partitions.txt", &p, vertex_orig_ids);

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(deg);
    free(pairs);
    free(vertex_orig_ids);

    return p;
}
