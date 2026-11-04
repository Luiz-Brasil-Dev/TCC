/*
 * Atratividades candidatas com termo nulo (INV-004) — só avaliação, usado por `sim --tau-alt`.
 * Não é chamado pelo optim; não altera nenhum resultado existente.
 *
 * Para v em C_k, com a mesma t_{v,i} da variante de atratividade escolhida (A1 ou A3):
 *   share_v   = t_{v,k} / Σ_i t_{v,i}            (0 se Σ = 0)
 *   rival_v   = t_{v,k} / (t_{v,k} + t_max)      (η atual de A1/A3)
 * Candidatas (η_v; τ = média sobre todos os v):
 *   G1   share − vol_k / 2m                       termo nulo global (referência; modularidade)
 *   R1   share − vol_k / vol(R_k)                 termo nulo regional: R_k = C_k ∪ comunidades adjacentes
 *   R1t  share − T_k / T(R_k)                     idem com volume triangular (T_k = Σ_{u∈C_k} t(u))
 *   R1r  rival − vol_k / vol(R_k)                 mantém o η atual e subtrai o termo regional
 *   L1   share − (d_{v,k} / d_v)²                 termo nulo do próprio vértice (vizinhança de v)
 * Com triângulos próprios (o_{v,i} = triângulos que contêm v com os outros dois em C_i), sem o
 * alcance pela vizinhança fechada de t_{v,i}:
 *   O1   o_{v,k} / (o_{v,k} + o_max)              forma de rival de A1 só com triângulos próprios
 *   O2   o_{v,k} / Σ_i o_{v,i} − vol_k / vol(R_k) fração própria com termo nulo regional
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tau_alt.h"
#include "graph_load.h"
#include "util.h"

static int cmp_ll(const void *a, const void *b) {
    long long x = *(const long long *)a, y = *(const long long *)b;
    return (x > y) - (x < y);
}

static int sorted_has(const int *a, int n, int x) {
    int lo = 0, hi = n - 1;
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

void tau_alt_print(const char *edges_file, const GraphStats *s, const Partition *p, double sigma) {

    int n;
    int *pairs = NULL, *orig = NULL;
    size_t np = 0;
    graph_load_edges_dense(edges_file, &n, &pairs, &np, &orig);
    free(orig);
    int *deg = calloc((size_t)n, sizeof(int));
    degree_from_pairs(n, pairs, np, deg);
    int **adj = malloc((size_t)n * sizeof(int *));
    for (int i = 0; i < n; i++)
        adj[i] = deg[i] > 0 ? malloc((size_t)deg[i] * sizeof(int)) : NULL;
    build_sorted_adj(n, pairs, np, adj, deg);

    int K = p->num_communities;
    const int *c = p->community;

    /* triângulos por vértice (t(u)) e volume triangular por comunidade */
    long long *tri = calloc((size_t)n, sizeof(long long));
    for (int u = 0; u < n; u++)
        for (int i = 0; i < deg[u]; i++) {
            int v = adj[u][i];
            if (v <= u)
                continue;
            for (int j = i + 1; j < deg[u]; j++) {
                int w = adj[u][j];
                if (w > v && sorted_has(adj[v], deg[v], w)) {
                    tri[u]++;
                    tri[v]++;
                    tri[w]++;
                }
            }
        }
    double *vol = calloc((size_t)K, sizeof(double)), *tvol = calloc((size_t)K, sizeof(double));
    double two_m = 0.0, two_t = 0.0;
    for (int u = 0; u < n; u++) {
        vol[c[u]] += deg[u];
        tvol[c[u]] += (double)tri[u];
        two_m += deg[u];
        two_t += (double)tri[u];
    }

    /* adjacência entre comunidades (pares distintos, sem repetição) */
    long long *cp = malloc(np * sizeof(long long));
    size_t ncp = 0;
    for (size_t e = 0; e < np; e++) {
        int a = c[pairs[2 * e]], b = c[pairs[2 * e + 1]];
        if (a == b)
            continue;
        if (a > b) {
            int t = a;
            a = b;
            b = t;
        }
        cp[ncp++] = (long long)a * K + b;
    }
    qsort(cp, ncp, sizeof(long long), cmp_ll);
    double *rvol = malloc((size_t)K * sizeof(double)), *rtvol = malloc((size_t)K * sizeof(double));
    memcpy(rvol, vol, (size_t)K * sizeof(double));
    memcpy(rtvol, tvol, (size_t)K * sizeof(double));
    for (size_t i = 0; i < ncp; i++) {
        if (i > 0 && cp[i] == cp[i - 1])
            continue;
        int a = (int)(cp[i] / K), b = (int)(cp[i] % K);
        rvol[a] += vol[b];
        rvol[b] += vol[a];
        rtvol[a] += tvol[b];
        rtvol[b] += tvol[a];
    }

    enum { G1, R1, R1T, R1R, L1, O1, O2, NC };
    static const char *names[NC] = {"G1", "R1", "R1t", "R1r", "L1", "O1", "O2"};
    double *ocnt = calloc((size_t)K, sizeof(double));
    int *otouch = malloc((size_t)K * sizeof(int));
    double sum[NC] = {0};
    for (int v = 0; v < n; v++) {
        int k = c[v];
        const TvkRow *r = &s->tvk[v];
        double tk = 0.0, tot = 0.0, tmax = 0.0;
        for (int i = 0; i < r->nnz; i++) {
            tot += r->val[i];
            if (r->comm[i] == k)
                tk = r->val[i];
            else if (r->val[i] > tmax)
                tmax = r->val[i];
        }
        double share = tot > 0 ? tk / tot : 0.0;
        double rival = tk + tmax > 1e-15 ? tk / (tk + tmax) : 0.0;
        int dvk = 0;
        for (int i = 0; i < deg[v]; i++)
            dvk += c[adj[v][i]] == k;
        double fr = deg[v] > 0 ? (double)dvk / deg[v] : 0.0;
        sum[G1] += share - vol[k] / two_m;
        sum[R1] += share - vol[k] / rvol[k];
        sum[R1T] += share - (rtvol[k] > 0 ? tvol[k] / rtvol[k] : 1.0);
        sum[R1R] += rival - vol[k] / rvol[k];
        sum[L1] += share - fr * fr;

        /* triângulos próprios de v por comunidade (só pares de vizinhos com os dois na mesma C_i) */
        int nt = 0;
        double otot = 0.0;
        for (int i = 0; i < deg[v]; i++) {
            int a = adj[v][i];
            for (int j = i + 1; j < deg[v]; j++) {
                int b = adj[v][j];
                if (c[a] != c[b] || !sorted_has(adj[a], deg[a], b))
                    continue;
                if (ocnt[c[a]] == 0.0)
                    otouch[nt++] = c[a];
                ocnt[c[a]] += 1.0;
                otot += 1.0;
            }
        }
        double ok = ocnt[k], omax = 0.0;
        for (int i = 0; i < nt; i++) {
            if (otouch[i] != k && ocnt[otouch[i]] > omax)
                omax = ocnt[otouch[i]];
            ocnt[otouch[i]] = 0.0;
        }
        sum[O1] += ok + omax > 0 ? ok / (ok + omax) : 0.0;
        sum[O2] += (otot > 0 ? ok / otot : 0.0) - vol[k] / rvol[k];
    }
    free(ocnt);
    free(otouch);
    (void)two_t;
    for (int i = 0; i < NC; i++)
        printf("TauAlt %s: %.6f twins %.6f\n", names[i], sum[i] / n, sigma * sum[i] / n);

    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(deg);
    free(pairs);
    free(tri);
    free(vol);
    free(tvol);
    free(cp);
    free(rvol);
    free(rtvol);
}
