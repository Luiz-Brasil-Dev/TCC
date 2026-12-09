/*
 * Estudo à parte (Prioridade 4 da ata, DEC-041): o algoritmo de Leiden com twins como função de
 * qualidade. Não faz parte do particionador; serve para comparar a busca do Leiden com a do nosso
 * pipeline sob o mesmo objetivo. Ver docs/prioridades/p4_leiden_twins.md.
 *
 * Estrutura (Traag, Waltman e van Eck, 2019, Algoritmo A.2):
 *   repetir
 *     1. movimento local rápido: fila de nós em ordem aleatória; cada nó vai para a comunidade
 *        vizinha (ou vazia) de maior ganho de twins, se o ganho for > 0; vizinhos que ficaram em
 *        outra comunidade voltam para a fila;
 *     2. se cada nó já é a sua comunidade, termina;
 *     3. refinamento: dentro de cada comunidade, os nós começam isolados e cada nó ainda isolado se
 *        junta a uma subcomunidade vizinha da mesma comunidade com ganho ≥ 0 (θ → 0: maior ganho,
 *        empates sorteados);
 *     4. agregação: as subcomunidades refinadas viram os nós do nível seguinte, e a partição inicial
 *        desse nível é a partição (não refinada) do passo 1.
 *   Iterações completas recomeçam dos vértices até o twins deixar de melhorar.
 *
 * Diferenças obrigatórias em relação ao Leiden com modularidade:
 *   - o twins não é uma soma por comunidade nem depende só do grafo agregado (τ olha os triângulos
 *     de cada vértice), então os nós agregados são conjuntos de vértices do grafo original e cada
 *     avaliação move os vértices do bloco no GraphStats incremental e desfaz;
 *   - o twins não tem parâmetro de resolução γ, então as condições de "bem conectado" do
 *     refinamento ficam com γ = 0 (o refinamento só junta nós ligados por aresta).
 * Filtro opcional (filter = 1): a partir do nível 1, um nó agregado só entra numa comunidade não
 * vazia se a insularidade aprovar o par (nó, comunidade): I4 2m·e − vol·vol > 0; I6 idem e com
 * triângulo cruzado entre os dois.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "leiden_twins.h"
#include "objective.h"

#define LT_EPS 1e-13

typedef struct {
    int n;
    int **adj;
    const int *deg;
    GraphStats *s;
    GraphStatsWorkspace *ws;
    Partition *p;
    const LeidenTwinsOptions *o;
    LeidenTwinsDiag *d;
    int level;

    /* Nós do nível atual: node_of[v] e membros em CSR (off[nn+1], mem[n]). */
    int nn;
    int *node_of;
    int *off;
    int *mem;

    /* Vetores indexados por rótulo (capacidade lcap ≥ K). */
    int lcap;
    double *term; /* n_k·σ_k (S3) */
    double sig_sum;
    unsigned *cmark;
    unsigned cgen;
    int *spare; /* rótulos vazios disponíveis (pilha) */
    int n_spare;

    int *cand;    /* [n + 1] */
    double *dbuf; /* [n + 1] */
    unsigned long long rng;
} LT;

static void *lt_alloc(size_t sz) {
    void *ptr = malloc(sz > 0 ? sz : 1);
    if (!ptr) {
        fprintf(stderr, "leiden_twins: falha ao alocar.\n");
        exit(1);
    }
    return ptr;
}

static void *lt_realloc(void *old, size_t sz) {
    void *ptr = realloc(old, sz > 0 ? sz : 1);
    if (!ptr) {
        fprintf(stderr, "leiden_twins: falha ao alocar.\n");
        exit(1);
    }
    return ptr;
}

/* xorshift64* (determinístico pela semente). */
static unsigned long long lt_rand(LT *t) {
    t->rng ^= t->rng >> 12;
    t->rng ^= t->rng << 25;
    t->rng ^= t->rng >> 27;
    return t->rng * 2685821657736338717ULL;
}

static int lt_randint(LT *t, int k) { return (int)(lt_rand(t) % (unsigned long long)k); }

static void lt_shuffle(LT *t, int *a, int len) {
    for (int i = len - 1; i > 0; i--) {
        int j = lt_randint(t, i + 1);
        int x = a[i];
        a[i] = a[j];
        a[j] = x;
    }
}

/* n_k·σ_k com a fórmula de S3 ou de S2 (DEC-048), na mesma forma de objective.c. */
static double lt_term(const GraphStats *s, int k) {
    int nk = s->community_size[k];
    if (s->integrity == INTEGRITY_S2) {
        /* Densidade: n_k · 2m_k / (n_k(n_k−1)); 0 para comunidade de um vértice. */
        if (nk <= 1)
            return 0.0;
        return nk * ((2.0 * (double)s->internal_edges[k]) / ((double)nk * (double)(nk - 1)));
    }
    long vol = s->degree_sum[k];
    if (nk <= 0 || vol <= 0 || s->m_total <= 0)
        return 0.0;
    return nk * ((2.0 * (double)s->internal_edges[k]) / (double)vol - (double)vol / (2.0 * (double)s->m_total));
}

static double lt_twins_with(const LT *t, double sig_sum) {
    double sigma = sig_sum / (double)t->n;
    double tau = ldexp((double)t->s->eta_total, -ETA_FIXED_BITS) / (double)t->n;
    return sigma * tau;
}

static void lt_fit_labels(LT *t) {
    int K = t->p->num_communities;
    if (K <= t->lcap)
        return;
    t->term = lt_realloc(t->term, (size_t)K * sizeof(double));
    t->cmark = lt_realloc(t->cmark, (size_t)K * sizeof(unsigned));
    t->spare = lt_realloc(t->spare, (size_t)K * sizeof(int));
    for (int k = t->lcap; k < K; k++) {
        t->term[k] = 0.0;
        t->cmark[k] = 0;
    }
    t->lcap = K;
}

/* Recalcula Σ n_k σ_k do zero (na ordem de objective.c), sem deriva das somas incrementais. */
static void lt_sync_terms(LT *t) {
    lt_fit_labels(t);
    t->sig_sum = 0.0;
    for (int k = 0; k < t->p->num_communities; k++) {
        t->term[k] = lt_term(t->s, k);
        t->sig_sum += t->term[k];
    }
}

static inline int lt_label(const LT *t, int u) { return t->p->community[t->mem[t->off[u]]]; }
static inline int lt_node_size(const LT *t, int u) { return t->off[u + 1] - t->off[u]; }

static void lt_move_raw(LT *t, int u, int c) {
    for (int i = t->off[u]; i < t->off[u + 1]; i++)
        graph_stats_move_vertex_structural(t->s, t->ws, t->adj, t->deg, t->p, t->mem[i], c);
}

/* Twins se o nó u (hoje em a) fosse para c; desfaz o movimento. */
static double lt_trial(LT *t, int u, int a, int c) {
    lt_move_raw(t, u, c);
    double sig = t->sig_sum - t->term[a] - t->term[c] + lt_term(t->s, a) + lt_term(t->s, c);
    double tw = lt_twins_with(t, sig);
    lt_move_raw(t, u, a);
    t->d->trials++;
    return tw;
}

/* Movimento confirmado: atualiza os termos de σ; a comunidade de origem, se esvaziar, vira rótulo livre. */
static void lt_commit(LT *t, int u, int c) {
    int a = lt_label(t, u);
    lt_move_raw(t, u, c);
    double na = lt_term(t->s, a), nc = lt_term(t->s, c);
    t->sig_sum += (na - t->term[a]) + (nc - t->term[c]);
    t->term[a] = na;
    t->term[c] = nc;
    if (t->s->community_size[a] == 0)
        t->spare[t->n_spare++] = a;
}

/* Acrescenta rótulos vazios no fim (mapa identidade; os rótulos existentes não mudam). */
static void lt_grow(LT *t, int need) {
    int C = t->p->num_communities;
    int add = C / 2;
    if (add < need)
        add = need;
    if (add < 16)
        add = 16;
    int *map = lt_alloc((size_t)C * sizeof(int));
    for (int c = 0; c < C; c++)
        map[c] = c;
    t->p->num_communities = C + add;
    graph_stats_compact_labels(t->s, t->ws, t->adj, t->deg, t->p, map, C + add, NULL);
    free(map);
    lt_fit_labels(t);
    for (int k = C + add - 1; k >= C; k--) {
        t->term[k] = 0.0;
        t->spare[t->n_spare++] = k;
    }
}

static void lt_ensure_spares(LT *t, int need) {
    if (t->n_spare < need)
        lt_grow(t, need - t->n_spare);
}

/* Remove os rótulos vazios (renumera na ordem) e recalcula σ. */
static void lt_compact(LT *t) {
    Partition *p = t->p;
    int C = p->num_communities;
    int *map = lt_alloc((size_t)C * sizeof(int));
    for (int c = 0; c < C; c++)
        map[c] = t->s->community_size[c] > 0 ? 1 : -1;
    int k = 0;
    for (int c = 0; c < C; c++)
        map[c] = map[c] > 0 ? k++ : -1;
    for (int v = 0; v < t->n; v++)
        p->community[v] = map[p->community[v]];
    p->num_communities = k;
    graph_stats_compact_labels(t->s, t->ws, t->adj, t->deg, p, map, k, NULL);
    free(map);
    t->n_spare = 0;
    lt_sync_terms(t);
}

static void lt_build_nodes(LT *t) {
    memset(t->off, 0, (size_t)(t->nn + 1) * sizeof(int));
    for (int v = 0; v < t->n; v++)
        t->off[t->node_of[v] + 1]++;
    for (int u = 0; u < t->nn; u++)
        t->off[u + 1] += t->off[u];
    int *pos = lt_alloc((size_t)t->nn * sizeof(int));
    memcpy(pos, t->off, (size_t)t->nn * sizeof(int));
    for (int v = 0; v < t->n; v++)
        t->mem[pos[t->node_of[v]]++] = v;
    free(pos);
}

static void lt_next_gen(LT *t) {
    if (++t->cgen == 0) {
        memset(t->cmark, 0, (size_t)t->lcap * sizeof(unsigned));
        t->cgen = 1;
    }
}

/* Comunidades (≠ a) dos vizinhos dos vértices de u, na ordem das adjacências. */
static int lt_neighbor_labels(LT *t, int u, int a, int *out) {
    lt_next_gen(t);
    int len = 0;
    for (int i = t->off[u]; i < t->off[u + 1]; i++) {
        int v = t->mem[i];
        for (int j = 0; j < t->deg[v]; j++) {
            int c = t->p->community[t->adj[v][j]];
            if (c != a && t->cmark[c] != t->cgen) {
                t->cmark[c] = t->cgen;
                out[len++] = c;
            }
        }
    }
    return len;
}

/* Filtro de insularidade para o par (nó u, comunidade c), com os critérios de I4/I6 (DEC-037). */
static int lt_insularity_ok(LT *t, int u, int c) {
    const GraphStats *s = t->s;
    long e = 0, vol_u = 0;
    for (int i = t->off[u]; i < t->off[u + 1]; i++) {
        int v = t->mem[i];
        vol_u += t->deg[v];
        for (int j = 0; j < t->deg[v]; j++)
            e += t->p->community[t->adj[v][j]] == c;
    }
    long long gain = 2LL * (long long)s->m_total * (long long)e - (long long)vol_u * (long long)s->degree_sum[c];
    if (gain <= 0)
        return 0;
    if (t->o->insularity != INSULARITY_I6)
        return 1;
    /* T_cross(u, c) > 0: triângulo só com vértices de u ∪ c, com pelo menos um de cada lado. */
    const long *toff = t->ws->tri_off;
    const int *tij = t->ws->tri_ij;
    for (int i = t->off[u]; i < t->off[u + 1]; i++) {
        int v = t->mem[i];
        for (long k = toff[v]; k < toff[v + 1]; k++) {
            int y = t->adj[v][tij[2 * k]], z = t->adj[v][tij[2 * k + 1]];
            int yu = t->node_of[y] == u, zu = t->node_of[z] == u;
            int yc = t->p->community[y] == c, zc = t->p->community[z] == c;
            if ((yu || yc) && (zu || zc) && (yc || zc))
                return 1;
        }
    }
    return 0;
}

/* Fase 1 — movimento local rápido. Devolve o número de movimentos aceitos. */
static long lt_move_nodes(LT *t) {
    int nn = t->nn;
    GraphStats *s = t->s;
    int *queue = lt_alloc((size_t)nn * sizeof(int));
    unsigned char *inq = lt_alloc((size_t)nn);
    for (int u = 0; u < nn; u++) {
        queue[u] = u;
        inq[u] = 1;
    }
    lt_shuffle(t, queue, nn);
    int head = 0, len = nn;
    long moved = 0;

    while (len > 0) {
        int u = queue[head];
        head = (head + 1) % nn;
        len--;
        inq[u] = 0;

        int a = lt_label(t, u);
        int nc = lt_neighbor_labels(t, u, a, t->cand);
        if (s->community_size[a] > lt_node_size(t, u)) {
            lt_ensure_spares(t, 1);
            t->cand[nc++] = t->spare[t->n_spare - 1]; /* comunidade vazia */
        }

        double best = lt_twins_with(t, t->sig_sum);
        int bc = -1;
        for (int j = 0; j < nc; j++) {
            int c = t->cand[j];
            if (t->o->filter && t->level >= 1 && s->community_size[c] > 0 && !lt_insularity_ok(t, u, c)) {
                t->d->filtered++;
                continue;
            }
            double tw = lt_trial(t, u, a, c);
            if (tw > best + LT_EPS) {
                best = tw;
                bc = c;
            }
        }
        if (bc < 0)
            continue;
        if (s->community_size[bc] == 0) {
            if (t->n_spare <= 0 || t->spare[t->n_spare - 1] != bc) {
                fprintf(stderr, "leiden_twins: rótulo vazio inconsistente.\n");
                exit(1);
            }
            t->n_spare--;
        }
        lt_commit(t, u, bc);
        moved++;

        for (int i = t->off[u]; i < t->off[u + 1]; i++) {
            int v = t->mem[i];
            for (int j = 0; j < t->deg[v]; j++) {
                int x = t->adj[v][j];
                int w = t->node_of[x];
                if (!inq[w] && t->p->community[x] != bc) {
                    inq[w] = 1;
                    queue[(head + len) % nn] = w;
                    len++;
                }
            }
        }
    }
    free(queue);
    free(inq);
    return moved;
}

/*
 * Fase 3 — refinamento. pc[u] recebe a comunidade (não refinada) de cada nó. No fim, os rótulos
 * dos vértices são os da partição refinada. Devolve o número de fusões de nós.
 */
static long lt_refine(LT *t, int *pc) {
    int nn = t->nn;
    int K0 = t->p->num_communities;
    for (int u = 0; u < nn; u++)
        pc[u] = lt_label(t, u);

    int *loff = calloc((size_t)K0 + 1, sizeof(int));
    int *lnodes = lt_alloc((size_t)nn * sizeof(int));
    if (!loff) {
        fprintf(stderr, "leiden_twins: falha ao alocar.\n");
        exit(1);
    }
    for (int u = 0; u < nn; u++)
        loff[pc[u] + 1]++;
    int ncomm = 0;
    for (int c = 0; c < K0; c++) {
        ncomm += loff[c + 1] > 0;
        loff[c + 1] += loff[c];
    }
    {
        int *pos = lt_alloc((size_t)K0 * sizeof(int));
        memcpy(pos, loff, (size_t)K0 * sizeof(int));
        for (int u = 0; u < nn; u++)
            lnodes[pos[pc[u]]++] = u;
        free(pos);
    }

    /* Cada nó isolado: o primeiro nó de cada comunidade fica com o rótulo dela; os outros vão para rótulos livres. */
    lt_ensure_spares(t, nn - ncomm);
    for (int c = 0; c < K0; c++) {
        for (int i = loff[c] + 1; i < loff[c + 1]; i++)
            lt_move_raw(t, lnodes[i], t->spare[--t->n_spare]);
    }
    lt_sync_terms(t);

    int K = t->p->num_communities;
    int *ncnt = calloc((size_t)K, sizeof(int)); /* nós por subcomunidade */
    int *order = lt_alloc((size_t)nn * sizeof(int));
    if (!ncnt) {
        fprintf(stderr, "leiden_twins: falha ao alocar.\n");
        exit(1);
    }
    for (int u = 0; u < nn; u++)
        ncnt[lt_label(t, u)]++;

    long merges = 0;
    for (int c = 0; c < K0; c++) {
        int len = loff[c + 1] - loff[c];
        if (len <= 1)
            continue;
        memcpy(order, lnodes + loff[c], (size_t)len * sizeof(int));
        lt_shuffle(t, order, len);
        for (int idx = 0; idx < len; idx++) {
            int v = order[idx];
            int r = lt_label(t, v);
            if (ncnt[r] != 1)
                continue;
            /* Subcomunidades vizinhas dentro da mesma comunidade. */
            lt_next_gen(t);
            int nc = 0;
            for (int i = t->off[v]; i < t->off[v + 1]; i++) {
                int x = t->mem[i];
                for (int j = 0; j < t->deg[x]; j++) {
                    int y = t->adj[x][j];
                    if (pc[t->node_of[y]] != c)
                        continue;
                    int l = t->p->community[y];
                    if (l != r && t->cmark[l] != t->cgen) {
                        t->cmark[l] = t->cgen;
                        t->cand[nc++] = l;
                    }
                }
            }
            if (nc == 0)
                continue;
            double base = lt_twins_with(t, t->sig_sum);
            double maxd = -INFINITY;
            for (int j = 0; j < nc; j++) {
                t->dbuf[j] = lt_trial(t, v, r, t->cand[j]) - base;
                if (t->dbuf[j] > maxd)
                    maxd = t->dbuf[j];
            }
            if (maxd < -LT_EPS)
                continue;
            /* θ → 0: entre os de maior ganho (≥ 0), sorteio; ficar isolado (ganho 0) entra no empate. */
            int ties = 0;
            for (int j = 0; j < nc; j++)
                ties += t->dbuf[j] >= maxd - LT_EPS;
            int stay = maxd <= LT_EPS;
            int pick = lt_randint(t, ties + stay);
            if (pick == ties)
                continue;
            int chosen = -1;
            for (int j = 0; j < nc; j++) {
                if (t->dbuf[j] >= maxd - LT_EPS && pick-- == 0) {
                    chosen = t->cand[j];
                    break;
                }
            }
            lt_commit(t, v, chosen);
            ncnt[chosen]++;
            ncnt[r] = 0;
            merges++;
        }
    }
    free(ncnt);
    free(order);
    free(loff);
    free(lnodes);
    return merges;
}

void leiden_twins(int n, int **adj, const int *deg, const int *pairs, size_t np, GraphStats *s,
                  GraphStatsWorkspace *ws, Partition *p, const LeidenTwinsOptions *o, LeidenTwinsDiag *d) {

    if (s->integrity != INTEGRITY_S3 && s->integrity != INTEGRITY_S2) {
        fprintf(stderr, "leiden_twins: exige S2 ou S3.\n");
        exit(1);
    }
    if (s->attractivity != ATTRACTIVITY_A1 && s->attractivity != ATTRACTIVITY_A3 &&
        s->attractivity != ATTRACTIVITY_A4) {
        fprintf(stderr, "leiden_twins: exige A1, A3 ou A4 (η sem dependência de K).\n");
        exit(1);
    }
    if (o->filter && o->insularity != INSULARITY_I4 && o->insularity != INSULARITY_I6) {
        fprintf(stderr, "leiden_twins: o filtro exige I4 ou I6.\n");
        exit(1);
    }
    if (!ws->tri_off) {
        fprintf(stderr, "leiden_twins: workspace sem triângulos (graph_stats_workspace_build_triangles).\n");
        exit(1);
    }

    memset(d, 0, sizeof(*d));
    LT t;
    memset(&t, 0, sizeof(t));
    t.n = n;
    t.adj = adj;
    t.deg = deg;
    t.s = s;
    t.ws = ws;
    t.p = p;
    t.o = o;
    t.d = d;
    t.rng = o->seed ? o->seed : 0x9E3779B97F4A7C15ULL;
    t.node_of = lt_alloc((size_t)n * sizeof(int));
    t.off = lt_alloc((size_t)(n + 1) * sizeof(int));
    t.mem = lt_alloc((size_t)n * sizeof(int));
    t.cand = lt_alloc((size_t)(n + 1) * sizeof(int));
    t.dbuf = lt_alloc((size_t)(n + 1) * sizeof(double));
    int *pc = lt_alloc((size_t)n * sizeof(int));
    int *lmap = NULL;
    int lmap_cap = 0;
    int *new_of_node = lt_alloc((size_t)n * sizeof(int));

    lt_compact(&t);
    d->twins_start = lt_twins_with(&t, t.sig_sum);
    int max_it = o->max_iterations > 0 ? o->max_iterations : 50;

    for (int it = 0; it < max_it; it++) {
        double before = lt_twins_with(&t, t.sig_sum);
        for (int v = 0; v < n; v++)
            t.node_of[v] = v;
        t.nn = n;
        lt_build_nodes(&t);
        t.level = 0;

        for (;;) {
            d->moves += lt_move_nodes(&t);
            int nonempty = 0;
            for (int c = 0; c < p->num_communities; c++)
                nonempty += s->community_size[c] > 0;
            if (nonempty == t.nn)
                break;

            d->refine_merges += lt_refine(&t, pc);

            /* Nós do nível seguinte = subcomunidades refinadas (na ordem dos nós atuais). */
            if (p->num_communities > lmap_cap) {
                lmap_cap = p->num_communities;
                lmap = lt_realloc(lmap, (size_t)lmap_cap * sizeof(int));
            }
            for (int c = 0; c < p->num_communities; c++)
                lmap[c] = -1;
            int new_nn = 0;
            for (int u = 0; u < t.nn; u++) {
                int l = lt_label(&t, u);
                if (lmap[l] < 0)
                    lmap[l] = new_nn++;
                new_of_node[u] = lmap[l];
            }

            /* A partição inicial do nível seguinte é a não refinada. */
            for (int u = 0; u < t.nn; u++) {
                if (lt_label(&t, u) != pc[u])
                    lt_move_raw(&t, u, pc[u]);
            }
            int progress = new_nn < t.nn;
            if (progress) {
                for (int v = 0; v < n; v++)
                    t.node_of[v] = new_of_node[t.node_of[v]];
                t.nn = new_nn;
                lt_build_nodes(&t);
            }
            lt_compact(&t);
            if (!progress)
                break;
            t.level++;
            d->levels++;
        }
        lt_compact(&t);
        d->iterations++;
        if (getenv("GRAPH_STATS_SELF_CHECK")) {
            double sig_ref;
            graph_stats_self_check_objective(s, adj, deg, pairs, np, p, 1e-9);
            objective_metrics(s, p, &sig_ref, NULL);
            if (fabs(sig_ref - t.sig_sum / (double)n) > 1e-9) {
                fprintf(stderr, "leiden_twins: σ incremental %.12f × %.12f\n", t.sig_sum / (double)n, sig_ref);
                exit(1);
            }
        }
        if (!(lt_twins_with(&t, t.sig_sum) > before + LT_EPS))
            break;
    }
    d->twins_end = lt_twins_with(&t, t.sig_sum);

    free(t.node_of);
    free(t.off);
    free(t.mem);
    free(t.cand);
    free(t.dbuf);
    free(t.term);
    free(t.cmark);
    free(t.spare);
    free(pc);
    free(lmap);
    free(new_of_node);
}
