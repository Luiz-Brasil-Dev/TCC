/*
 * Particionamento por triângulos + duas fases objetivas.
 *
 * Fluxo principal (partition_by_triangles):
 *   1) Ler arestas → grafo simples (sem laços, sem arestas repetidas).
 *   2) Graus e listas de adjacência ordenadas (busca binária em vizinhança).
 *   3) Contar quantos triângulos cada vértice participa.
 *   4) Ordenar vértices por essa contagem (mais triângulos primeiro).
 *   5) Fase gulosa: sementes com triângulos formam comunidades pelo “fecho”
 *      dos vértices que aparecem em algum triângulo com a semente.
 *      Vértices sem triângulos ficam para depois (órfãos).
 *   6) Órfãos: maximizar twins.
 *   7) Refinamento nas bordas: idem — só twins.
 *   8) Insularidade (triplete): fusões entre pares de comunidades — a menor (por tamanho)
 *      funde-se na maior; alinhado à ψ que compara pares (k,j) em objective.c.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "partitioner.h"
#include "graph_stats.h"
#include "objective.h"

#define BYTES_PER_EDGE (2 * sizeof(int32_t))

static void join_path(char *out, size_t cap, const char *dir, const char *name);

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

/* Lê inteiros do buffer texto (uma aresta por linha ou fluxo contínuo). */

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

/*
 * Etapa 1 — Entrada do grafo
 * Lê texto ou .bin, normaliza cada aresta como (min(u,v), max(u,v)), ordena
 * e remove duplicatas. n = max_vértice + 1 (vértices 0 … n-1).
 */
static void read_unique_edges(const char *path, int *out_n, int **out_edges, size_t *out_num) {

    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("open edges");
        exit(1);
    }
    struct stat st;
    if (fstat(fd, &st) == -1) {
        perror("fstat edges");
        close(fd);
        exit(1);
    }
    size_t file_size = (size_t)st.st_size;
    const char *buf = NULL;
    if (file_size > 0) {
        buf = (const char *)mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (buf == MAP_FAILED) {
            perror("mmap edges");
            close(fd);
            exit(1);
        }
    }
    close(fd);

    int maxv = -1;
    size_t cap = 1024;
    int *pairs = malloc(cap * 2 * sizeof(int));
    size_t np = 0;

    const int is_bin = is_binary_file(path);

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
            if (u > maxv)
                maxv = u;
            if (v > maxv)
                maxv = v;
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
            if (u > maxv)
                maxv = u;
            if (v > maxv)
                maxv = v;
            if (np >= cap) {
                cap *= 2;
                pairs = realloc(pairs, cap * 2 * sizeof(int));
            }
            pairs[2 * np] = u;
            pairs[2 * np + 1] = v;
            np++;
        }
    }

    if (buf != NULL && file_size > 0)
        munmap((void *)buf, file_size);

    if (np == 0) {
        *out_n = maxv < 0 ? 0 : maxv + 1;
        *out_edges = NULL;
        *out_num = 0;
        free(pairs);
        return;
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

    *out_n = maxv + 1;
    *out_edges = pairs;
    *out_num = np;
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
 * Conjunto usado ao abrir uma comunidade a partir da semente u:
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

/* avalia twins. */

static double eval_twins(const char *edges_file, Partition *p) {
    GraphStats s = compute_graph_stats(edges_file, p);
    double val = twins(&s, p);
    free_graph_stats(&s);
    return val;
}

/* avalia triplete */

static double eval_triplete(const char *edges_file, Partition *p) {
    GraphStats s = compute_graph_stats(edges_file, p);
    double val = triplete(&s, p);
    free_graph_stats(&s);
    return val;
}

static double psi_pair_ordered(const GraphStats *s, int k, int j) {

    int nk = s->community_size[k];
    int nj = s->community_size[j];
    long mk = s->internal_edges[k];
    long mkj = s->inter_edges[k][j];

    double psi;

    if (nk > nj || mkj == 0)
        psi = 1.0;
    else {
        psi = (double)mk / mkj - 1.0;
        if (psi < 0) psi = 0;
        if (psi > 1) psi = 1;
    }

    return psi;
}

static void fase4_debug_emit(FILE *dbg, const char *fmt, ...) {

    va_list ap;

    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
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

    for (int i = 0; i < n; i++)
        p->community[i] = map[p->community[i]];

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

static Partition clone_partition(const Partition *src) {

    Partition q;

    q.n = src->n;
    q.num_communities = src->num_communities;
    q.community = malloc((size_t)src->n * sizeof(int));

    if (!q.community) {
        fprintf(stderr, "clone_partition: malloc\n");
        exit(1);
    }

    memcpy(q.community, src->community, (size_t)src->n * sizeof(int));

    return q;
}

static void free_clone_partition(Partition *q) {
    free(q->community);
    q->community = NULL;
}

/*
 * Insularidade ao nível de comunidade: para cada par (k,j), funde a menor na maior
 * (por |V|); escolhe a fusão que mais aumenta triplete e repete enquanto melhorar.
 * Debug em stdout e, se output_dir != NULL, em Fase4_debug.txt.
 */

static void refine_insularity_community_merges(Partition *p, const char *edges_file, const char *output_dir) {

    FILE *dbg = NULL;

    if (output_dir) {
        char path[4096];
        join_path(path, sizeof(path), output_dir, "Fase4_debug.txt");
        dbg = fopen(path, "w");
        if (!dbg)
            perror("Fase4_debug.txt");
    }

    int guard = 0;
    int changed = 1;

    while (changed && guard++ < 64) {

        changed = 0;
        int C = p->num_communities;

        if (C <= 1) {
            fase4_debug_emit(dbg,
                             "\n--- Fase 4 debug: uma comunidade; fim das fusões. ---\n");
            if (dbg)
                fclose(dbg);
            return;
        }

        GraphStats s = compute_graph_stats(edges_file, p);
        double base_cur = triplete(&s, p);
        double sigma0, tau0, ins0;
        objective_metrics(&s, p, &sigma0, &tau0, &ins0);

        fase4_debug_emit(dbg, "\n========== Fase 4 — debug fusões (passo %d) ==========\n", guard);
        fase4_debug_emit(dbg, "  comunidades K = %d | triplete atual = %.8f (σ=%.6f τ=%.6f ι=%.6f)\n", C,
                         base_cur, sigma0, tau0, ins0);
        fase4_debug_emit(dbg,
                         "  Candidatos: par (id_k,id_j) | nk nj | m_k m_j | arestas k–j | ψ(from→into) | "
                         "triplete após fundir menor→maior | Δ vs atual\n");

        double best_val = base_cur;
        int best_from = -1;
        int best_into = -1;

        for (int k = 0; k < C; k++) {
            for (int j = k + 1; j < C; j++) {

                int nk = s.community_size[k];
                int nj = s.community_size[j];
                long mk = s.internal_edges[k];
                long mj = s.internal_edges[j];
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

                double psi_fi = psi_pair_ordered(&s, from, into);

                Partition t = clone_partition(p);
                merge_community_into(&t, from, into);
                relabel_compact(&t);
                double o = eval_triplete(edges_file, &t);
                free_clone_partition(&t);

                fase4_debug_emit(dbg,
                                 "    (%2d,%2d) | %3d %3d | %4ld %4ld | %4ld | ψ=%.4f | triplete=%.8f | Δ=%+.8f\n",
                                 k, j, nk, nj, mk, mj, e_kj, psi_fi, o, o - base_cur);

                if (o > best_val) {
                    best_val = o;
                    best_from = from;
                    best_into = into;
                }
            }
        }

        free_graph_stats(&s);

        if (best_from >= 0 && best_val > base_cur) {
            fase4_debug_emit(dbg,
                             "  >>> Escolha: fundir comunidade %d na %d | triplete %.8f → %.8f (ganho %+.8f)\n",
                             best_from, best_into, base_cur, best_val, best_val - base_cur);
            merge_community_into(p, best_from, best_into);
            relabel_compact(p);
            changed = 1;
        } else {
            fase4_debug_emit(dbg,
                             "  >>> Paragem: nenhuma fusão aumenta triplete (melhor triplete=%.8f vs atual=%.8f).\n",
                             best_val, base_cur);
        }
    }

    fase4_debug_emit(dbg, "\n--- Fim Fase 4 debug (iterações de fusão: %d) ---\n", guard - 1);

    if (dbg)
        fclose(dbg);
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

/* Uma linha por vértice: comunidade do vértice i na linha i. */

void save_partition(const char *filename, const Partition *p) {

    FILE *f = fopen(filename, "w");
    if (!f) {
        perror("save_partition");
        exit(1);
    }
    for (int i = 0; i < p->n; i++)
        fprintf(f, "%d\n", p->community[i]);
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

static void save_partition_in_dir(const char *output_dir, const char *basename, Partition *p) {

    char path[4096];
    join_path(path, sizeof(path), output_dir, basename);
    save_partition(path, p);
}

/* Métricas no terminal (sempre); ficheiros por fase são opcionais (output_dir). */

static void print_partitioner_stage(const char *titulo, const char *edges_file, Partition *p) {

    fprintf(stdout, "\n--- %s ---\n", titulo);

    GraphStats s = compute_graph_stats(edges_file, p);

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

Partition partition_by_triangles(const char *edges_file, const char *output_dir) {

    int n_raw;
    int *pairs;
    size_t np;
    read_unique_edges(edges_file, &n_raw, &pairs, &np);

    /* Casos extremos: sem vértices ou sem arestas (só isolados implícitos). */

    if (n_raw <= 0) {
        Partition p;
        p.community = NULL;
        p.n = 0;
        p.num_communities = 0;
        if (pairs)
            free(pairs);
        return p;
    }

    if (np == 0 || pairs == NULL) {
        Partition p;
        p.n = n_raw;
        p.num_communities = 1;
        p.community = calloc((size_t)n_raw, sizeof(int));
        free(pairs);
        if (output_dir && p.n > 0) {
            ensure_output_dir(output_dir);
            save_partition_in_dir(output_dir, "partitions.txt", &p);
        }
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

    int *tri_count = malloc((size_t)n * sizeof(int));
    count_triangle_incidence(n, adj, deg, tri_count);

    /* Ordem decrescente por participação em triângulos. */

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
     * Fase gulosa — novas comunidades
     * Percorre a ordem; cada semente ainda livre com triângulos abre uma comunidade
     * e preenche com o fecho triangular. Vértices só com tri_count==0 são ignorados aqui.
     */

    int num_comm = 0;
    for (int t = 0; t < n; t++) {
        int u = order[t].idx;
        if (assigned[u] >= 0)
            continue;
        /* Sem triângulos incidentes: fica “não pintado” até a fase objetivo */
        if (tri_count[u] == 0)
            continue;

        mark_triangle_closure(u, n, adj, deg, mark);
        for (int v = 0; v < n; v++) {
            if (!mark[v])
                continue;
            if (assigned[v] < 0)
                assigned[v] = num_comm;
        }
        num_comm++;
    }

    free(mark);

    /* Garante pelo menos uma comunidade para a fase objetivo nos órfãos. */

    if (num_comm == 0)
        num_comm = 1;

    unsigned char *is_orphan = calloc((size_t)n, 1);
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
     * Fase1.txt: uma linha por vértice; órfãos ainda sem comunidade = -1.
     * Depois, rótulo provisório 0 para compute_graph_stats.
     */

    if (output_dir) {
        ensure_output_dir(output_dir);
        save_partition_in_dir(output_dir, "Fase1.txt", &p);
    }

    for (int v = 0; v < n; v++) {
        if (p.community[v] < 0)
            p.community[v] = 0;
    }

    fprintf(stdout, "\n========== Particionador: diagnóstico por etapa ==========\n");
    print_partitioner_stage(
        "Etapa 1 — Formação inicial pós triângulos (órfãos com label -1)",
        edges_file, &p);

    /* Fase objetivo — órfãos: maximiza twins. */

    for (int v = 0; v < n; v++) {
        if (!is_orphan[v])
            continue;
        int best_c = 0;
        double best_obj = -1.0;
        for (int c = 0; c < p.num_communities; c++) {
            p.community[v] = c;
            double o = eval_twins(edges_file, &p);
            if (o > best_obj) {
                best_obj = o;
                best_c = c;
            }
        }
        p.community[v] = best_c;
    }
    free(is_orphan);

    print_partitioner_stage(
        "Etapa 2 — Após atribuição dos casos isolados (órfãos por twins)",
        edges_file, &p);

    if (output_dir)
        save_partition_in_dir(output_dir, "Fase2.txt", &p);

    free(tri_count);
    free(order);

    /*
     * Refinamento — bordas (twins)
     * Migrações que aumentam twins global;
     */

    int changed = 1;
    int guard = 0;
    while (changed && guard++ < n * 4) {
        changed = 0;
        for (int v = 0; v < n; v++) {
            if (!is_border_vertex(v, adj, deg, p.community))
                continue;

            int cur = p.community[v];
            double base = eval_twins(edges_file, &p);
            int best = cur;
            double best_val = base;

            for (int c = 0; c < p.num_communities; c++) {
                if (c == cur)
                    continue;
                p.community[v] = c;
                double o = eval_twins(edges_file, &p);
                if (o > best_val) {
                    best_val = o;
                    best = c;
                }
            }
            p.community[v] = best;
            if (best != cur)
                changed = 1;
        }
    }

    print_partitioner_stage(
        "Etapa 3 — Após refinamento das bordas (objetivo twins, σ·τ)",
        edges_file, &p);

    if (output_dir)
        save_partition_in_dir(output_dir, "Fase3.txt", &p);

    /*
     * Verificação final — insularidade (triplete)
     * Opera ao nível de comunidades: fundir a menor na maior (por cardinalidade) se
     * triplete aumentar — coerente com a ψ por par (k,j) em objective.c.
     */

    refine_insularity_community_merges(&p, edges_file, output_dir);

    print_partitioner_stage(
        "Etapa 4 — Após insularidade (fusões comunidade menor → maior, triplete)",
        edges_file, &p);

    if (output_dir) {
        save_partition_in_dir(output_dir, "Fase4.txt", &p);
        save_partition_in_dir(output_dir, "partitions.txt", &p);
    }

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(deg);
    free(pairs);

    return p;
}
