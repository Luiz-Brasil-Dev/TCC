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
 *   6) Órfãos (triângulo): maximizar twins entre comunidades dos vizinhos.
 *   7–8) Ciclo até convergência: alterna Etapa 3 (bordas) e Etapa 4 (uma fusão por volta);
 *      continua enquanto houver migração de borda ou fusão (não exige ambas na mesma volta).
 *   9) Vértices fora do 2-core: atribuir comunidade por maximização de twins (como F2).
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
} GraphCache;

static void join_path(char *out, size_t cap, const char *dir, const char *name);

static void print_partitioner_stage(const char *titulo, GraphCache *gc, const char *edges_file, Partition *p,
                                    int debug);

static GraphStats graph_stats_for_partition(GraphCache *gc, const char *edges_file, Partition *p) {

    if (gc && gc->valid)
        return compute_graph_stats_from_graph(gc->n, gc->pairs, gc->np, gc->adj, gc->deg, p);
    return compute_graph_stats(edges_file, p);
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

/* σ, τ, ι e twins — usa grafo em memória quando GraphCache válido. */
static void eval_objective_all(GraphCache *gc, const char *edges_file, Partition *p, double *out_sigma,
                               double *out_tau, double *out_ins, double *out_twins) {

    GraphStats s = graph_stats_for_partition(gc, edges_file, p);
    objective_metrics(&s, p, out_sigma, out_tau, out_ins);
    if (out_twins)
        *out_twins = twins(&s, p);
    free_graph_stats(&s);
}

/* avalia twins (σ·τ). */

static double eval_twins(GraphCache *gc, const char *edges_file, Partition *p) {

    double sig, tau, ins, tw;
    eval_objective_all(gc, edges_file, p, &sig, &tau, &ins, &tw);
    return tw;
}

/* Comunidades distintas de vizinhos rotulados (cn >= 0), exceto cur se cur >= 0. Escreve em out[0..return-1]. */
static int neighbor_community_candidates(int v, int **adj, const int *deg, const int *community, int cur, int *out,
                                         int out_cap) {

    int nn = 0;
    for (int i = 0; i < deg[v]; i++) {
        int cn = community[adj[v][i]];
        if (cn >= 0 && cn != cur) {
            if (nn < out_cap)
                out[nn] = cn;
            nn++;
        }
    }
    if (nn == 0)
        return 0;

    int cap = nn < out_cap ? nn : out_cap;
    qsort(out, (size_t)cap, sizeof(int), cmp_int);

    int w = 0;
    for (int i = 0; i < cap; i++) {
        if (i == 0 || out[i] != out[i - 1])
            out[w++] = out[i];
    }
    return w;
}

/*
 * Coloca v na comunidade que maximiza twins(global).
 * neighbors_only: só comunidades de vizinhos rotulados; retorna 0 se não houver candidato.
 * Caso contrário testa todas as comunidades 0…K-1.
 */
static int assign_vertex_max_twins(GraphCache *gc, const char *edges_file, Partition *p, int v, int **adj,
                                   const int *deg, int neighbors_only) {

    int cur = p->community[v];
    int best_c = cur >= 0 ? cur : 0;
    double best_obj = -1.0;

    int du = deg[v];
    int *candidates = malloc((size_t)(du > 0 ? du : 1) * sizeof(int));
    int nc = 0;

    if (neighbors_only) {
        nc = neighbor_community_candidates(v, adj, deg, p->community, cur, candidates, du > 0 ? du : 1);
        if (nc == 0) {
            free(candidates);
            return 0;
        }
    } else {
        nc = p->num_communities;
        for (int c = 0; c < nc; c++)
            candidates[c] = c;
    }

    for (int i = 0; i < nc; i++) {
        int c = candidates[i];
        p->community[v] = c;
        double o = eval_twins(gc, edges_file, p);
        if (o > best_obj) {
            best_obj = o;
            best_c = c;
        }
    }
    free(candidates);

    p->community[v] = best_c;
    return 1;
}

static void partition_dbg_emit(FILE *dbg, const char *fmt, ...) {

    va_list ap;
    if (dbg) {
        va_start(ap, fmt);
        vfprintf(dbg, fmt, ap);
        va_end(ap);
    }
}

/* Renumera rótulos 0 … K-1 sem buracos (após fundir uma comunidade). */

static void relabel_compact(Partition *p) {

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
    }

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

/* Todos os vértices de `from` passam a `into`; não altera num_communities até compactar. */

static void merge_community_into(Partition *p, int from, int into) {

    if (from == into)
        return;

    for (int i = 0; i < p->n; i++) {
        if (p->community[i] == from)
            p->community[i] = into;
    }
}

/*
 * Fase 4 — insularidade:
 * Para cada par de comunidades com aresta entre si, compara-se T_in(from) e T_cross(from,into).
 * Se T_in(from) < T_cross(from,into), funde-se from em into.
 * No máximo uma fusão por chamada; o chamador intercala Etapa 3 entre fusões sucessivas.
 * Retorna 1 se fundiu um par, senão 0.
 * `dbg` é opcional; o chamador abre/fecha o ficheiro (vários ciclos externos).
 */
static int refine_insularity_community_merges(Partition *p, GraphCache *gc, const char *edges_file, FILE *dbg) {

    int C = p->num_communities;

    if (C <= 1) {
        partition_dbg_emit(dbg,
                         "\n--- Fase 4 debug: uma comunidade; fim das fusões neste passo. ---\n");
        return 0;
    }

    GraphStats s = graph_stats_for_partition(gc, edges_file, p);

    partition_dbg_emit(dbg, "\n========== Fase 4 — insularidade / fusões (uma fusão por chamada) ==========\n");
    partition_dbg_emit(dbg, "  comunidades K = %d\n", C);
    partition_dbg_emit(dbg,
                         "  Par (k,j): nk nj | T_in(from) | T_cross(from,into) | fundir se T_in < T_cross\n");

    long best_margin = -1;
    int best_from = -1;
    int best_into = -1;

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

            long tin = s.internal_triangles[from];
            long tcross = s.cross_triangles[from][into];
            int merge_ok = (e_kj > 0 && tin < tcross);
            long margin = tcross - tin;

            partition_dbg_emit(dbg,
                             "    (%2d,%2d) | %3d %3d | %4ld | %4ld | %s\n",
                             k, j, nk, nj, tin, tcross, merge_ok ? "SIM" : "não");

            if (merge_ok && margin > best_margin) {
                best_margin = margin;
                best_from = from;
                best_into = into;
            }
        }
    }

    free_graph_stats(&s);

    if (best_from >= 0) {
        partition_dbg_emit(dbg,
                         "  >>> Fundir comunidade %d na %d (T_cross - T_in = %ld)\n",
                         best_from, best_into, best_margin);
        merge_community_into(p, best_from, best_into);
        relabel_compact(p);
        partition_dbg_emit(dbg, "\n--- Fim passo insularidade (1 fusão aplicada) ---\n");
        return 1;
    }

    partition_dbg_emit(dbg,
                     "  >>> Paragem: nenhum par com aresta e T_in(from) < T_cross(from,into).\n");
    partition_dbg_emit(dbg, "\n--- Fim passo insularidade (0 fusões) ---\n");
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
 * Se dbg != NULL, escreve em Fase3_debug.txt (aberto pelo chamador): só nós de borda,
 * rótulo vértice = índice+1; por candidatura regista-se σ, τ, twins; migração só marca [MIGRAÇÃO].
 * outer_macro_cycle: índice do ciclo Etapa3↔Etapa4 (1-based) para separar secções no log.
 * Só experimenta mover v para comunidades de vizinhos (aresta direta), não todo 0…K−1.
 */
static int refine_border_twins(GraphCache *gc, const char *edges_file, Partition *p, int n, int **adj, int *deg,
                               unsigned char *excluded_2core, FILE *dbg, int outer_macro_cycle) {

    if (dbg)
        fprintf(dbg,
                "\n############ Etapa 3 — refino de bordas | ciclo externo #%d ############\n",
                outer_macro_cycle);

    int changed_any = 0;
    int changed = 1;
    int guard = 0;

    while (changed && guard++ < n * 4) {
        changed = 0;

        int border_count = 0;

        for (int v = 0; v < n; v++) {
            if (excluded_2core[v])
                continue;
            if (!is_border_vertex(v, adj, deg, p->community))
                continue;

            border_count++;
            const int vid = v + 1;

            int cur = p->community[v];
            double sig0, tau0, ins0, base;
            eval_objective_all(gc, edges_file, p, &sig0, &tau0, &ins0, &base);
            int best = cur;
            double best_val = base;

            if (dbg) {
                if (border_count == 1)
                    fprintf(dbg,
                            "\n--- Varredura interna %d ---\n",
                            guard);
                fprintf(dbg, "\n  vértice %d | comunidade atual = %d\n", vid, cur);
                fprintf(dbg,
                        "    ficar em %d: σ=%.4f τ=%.4f twins=%.4f\n",
                        cur, sig0, tau0, base);
            }

            int du = deg[v];
            int *nbr_comm = malloc((size_t)(du > 0 ? du : 1) * sizeof(int));
            int nn = 0;
            for (int i = 0; i < du; i++) {
                int cn = p->community[adj[v][i]];
                if (cn >= 0 && cn != cur)
                    nbr_comm[nn++] = cn;
            }
            qsort(nbr_comm, (size_t)nn, sizeof(int), cmp_int);

            int ci = 0;
            while (ci < nn) {
                int c = nbr_comm[ci];
                p->community[v] = c;
                double sigc, tauc, insc, twc;
                eval_objective_all(gc, edges_file, p, &sigc, &tauc, &insc, &twc);
                if (dbg)
                    fprintf(dbg, "    mover para %d: σ=%.4f τ=%.4f twins=%.4f\n", c, sigc, tauc, twc);
                if (twc > best_val) {
                    best_val = twc;
                    best = c;
                }
                while (ci < nn && nbr_comm[ci] == c)
                    ci++;
            }
            free(nbr_comm);

            p->community[v] = best;

            if (dbg && best != cur)
                fprintf(dbg, "    => [MIGRAÇÃO]\n");

            if (best != cur) {
                changed = 1;
                changed_any = 1;
            }
        }

        if (dbg && border_count == 0)
            fprintf(dbg,
                    "\n--- Varredura interna %d — nenhum nó de borda (nada a listar) ---\n",
                    guard);
    }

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

    GraphStats s = graph_stats_for_partition(gc, edges_file, p);

    double sigma, tau, ins;
    objective_metrics(&s, p, &sigma, &tau, &ins);

    fprintf(stdout, "  integridade:      %.6f\n", sigma);
    fprintf(stdout, "  atratividade:     %.6f\n", tau);
    fprintf(stdout, "  insularidade:       %.6f\n", ins);
    fprintf(stdout, "  twins:        %.6f\n", sigma * tau);
    fprintf(stdout, "  triplete:   %.6f\n", sigma * tau * ins);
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

    /* Fase 2: órfãos (-1) — twins só entre comunidades dos vizinhos; várias passagens se necessário. */

    for (int pass = 0; pass < n; pass++) {
        int progress = 0;
        for (int v = 0; v < n; v++) {
            if (excluded_2core[v])
                continue;
            if (!is_orphan[v])
                continue;
            if (p.community[v] >= 0)
                continue;
            if (assign_vertex_max_twins(&gc, edges_file, &p, v, adj, deg, 1))
                progress = 1;
        }
        if (!progress)
            break;
    }

    for (int v = 0; v < n; v++) {
        if (excluded_2core[v])
            continue;
        if (!is_orphan[v])
            continue;
        if (p.community[v] >= 0)
            continue;
        assign_vertex_max_twins(&gc, edges_file, &p, v, adj, deg, 0);
    }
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
     *   Cada volta: Etapa 3 (refino de bordas) → Etapa 4 (no máximo uma fusão).
     *   Repete enquanto houver migração na Etapa 3 ou fusão na Etapa 4 — a Etapa 4 pode
     *   fundir várias vezes seguidas sem nova migração de borda (uma fusão por volta).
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
                    "Só nós de borda; rótulos 1…n (índice + 1). Migração: linha \"=> [MIGRAÇÃO]\".\n\n");
        }
        f4_dbg = fopen(path4, "w");
        if (!f4_dbg)
            perror("Fase4_debug.txt");
    }

    int round = 0;
    int fase4_round = 0;
    int extra_rounds = 0;
    int guard = 0;

    while (guard++ < 512) {
        int borders_changed;
        int merged;

        round++;
        borders_changed =
            refine_border_twins(&gc, edges_file, &p, n, adj, deg, excluded_2core, f3_dbg, round);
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

        merged = refine_insularity_community_merges(&p, &gc, edges_file, f4_dbg);
        if (merged) {
            extra_rounds++;
            if (output_dir && debug) {
                char part_name[128];
                char plot_name[128];
                char st_title[192];
                char pl_title[160];
                snprintf(part_name, sizeof(part_name), "fase4_loop%02d.txt", fase4_round);
                snprintf(plot_name, sizeof(plot_name), "fase4_loop%02d.png", fase4_round);
                snprintf(st_title, sizeof(st_title), "Loop %d — Etapa 4 (fusão única)", fase4_round);
                snprintf(pl_title, sizeof(pl_title), "fase4 loop %d", fase4_round);
                checkpoint_partition_and_plot(output_dir, edges_file, &gc, &p, part_name, plot_name, st_title,
                                                pl_title, vertex_orig_ids, debug);
            }
        }

        if (!borders_changed && !merged)
            break;
    }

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
     * Fora do 2-core: ainda com community == -1; escolher comunidade que maximiza twins (igual F2).
     */
    {
        int n_out_core = 0;
        for (int v = 0; v < n; v++) {
            if (p.community[v] >= 0)
                continue;
            if (!assign_vertex_max_twins(&gc, edges_file, &p, v, adj, deg, 1))
                assign_vertex_max_twins(&gc, edges_file, &p, v, adj, deg, 0);
            n_out_core++;
        }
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
