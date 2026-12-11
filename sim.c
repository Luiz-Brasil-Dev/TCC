#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reader.h"
#include "graph_stats.h"
#include "objective.h"
#include "variants.h"
#include "tau_alt.h"
#include "graph_load.h"
#include "util.h"

static void usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s edges.txt communities.txt [--A1|--A2|--A3|--A4|--A5|--A6] [--S1|--S2|--S3] [--tau-alt]\n"
            "          [--equilibrio]\n"
            "  Reavalia σ, τ, twins na partição dada (default --A1, --S1).\n"
            "  --equilibrio: verifica as duas condições do enunciado do problema na partição dada\n"
            "  (DEC-050): (1) nenhum vértice de borda melhora twins ao migrar para a comunidade de um\n"
            "  vizinho; (2) nenhum par de comunidades vizinhas satisfaz o critério de fusão I4 / I6.\n",
            prog);
}

/* 1 = vértice no 2-core (remoção iterativa dos vértices de grau < 2). */
static unsigned char *two_core(int n, int **adj, const int *deg) {
    unsigned char *in = malloc((size_t)n);
    int *d = malloc((size_t)n * sizeof(int));
    int *stack = malloc((size_t)n * sizeof(int));
    int top = 0;
    for (int i = 0; i < n; i++) {
        in[i] = 1;
        d[i] = deg[i];
        if (d[i] < 2) {
            in[i] = 0;
            stack[top++] = i;
        }
    }
    while (top > 0) {
        int u = stack[--top];
        for (int i = 0; i < deg[u]; i++) {
            int x = adj[u][i];
            if (in[x] && --d[x] < 2) {
                in[x] = 0;
                stack[top++] = x;
            }
        }
    }
    free(d);
    free(stack);
    return in;
}

/*
 * DEC-050: verifica na partição pronta as duas condições do enunciado (cap. 4 da monografia).
 * Condição 1: para cada vértice de borda v e cada comunidade c de um vizinho, move v para c,
 * recalcula twins com as mesmas rotinas incrementais do particionador e desfaz o movimento.
 * Condição 2: para cada par de comunidades com arestas entre si, g = 2m·e − vol·vol > 0 (I4) e,
 * além disso, T_cross > 0 (I6). Só lê a partição; não a altera.
 */
static int check_equilibrium(const char *edges_file, Partition *p, VariantSet v) {
    int n;
    int *pairs = NULL;
    size_t np = 0;
    int *orig = NULL;
    graph_load_edges_dense(edges_file, &n, &pairs, &np, &orig);
    free(orig);
    if (n != p->n) {
        fprintf(stderr, "equilibrio: partição com %d vértices, grafo com %d.\n", p->n, n);
        free(pairs);
        return 1;
    }
    int *deg = calloc((size_t)n, sizeof(int));
    degree_from_pairs(n, pairs, np, deg);
    int **adj = malloc((size_t)n * sizeof(int *));
    int max_deg = 0;
    for (int i = 0; i < n; i++) {
        adj[i] = malloc((size_t)(deg[i] > 0 ? deg[i] : 1) * sizeof(int));
        if (deg[i] > max_deg)
            max_deg = deg[i];
    }
    build_sorted_adj(n, pairs, np, adj, deg);
    unsigned char *core = two_core(n, adj, deg);

    GraphStats s = compute_graph_stats_from_graph(n, pairs, np, adj, deg, p, v.attractivity, v.integrity);
    GraphStatsWorkspace w;
    graph_stats_workspace_init(&w, n, max_deg);
    graph_stats_workspace_build_triangles(&w, n, adj, deg);

    double sig0, tau0;
    objective_metrics(&s, p, &sig0, &tau0);
    double tw0 = sig0 * tau0;

    int K = p->num_communities;
    unsigned *mark = calloc((size_t)(K > 0 ? K : 1), sizeof(unsigned));
    unsigned gen = 0;
    long border_core = 0, border_per = 0, bad_core = 0, bad_per = 0, trials = 0;
    double max_gain = 0.0;
    int max_v = -1, max_from = -1, max_to = -1;

    for (int u = 0; u < n; u++) {
        int cur = p->community[u];
        if (cur < 0)
            continue;
        gen++;
        int is_border = 0, improves = 0;
        for (int i = 0; i < deg[u]; i++) {
            int c = p->community[adj[u][i]];
            if (c < 0 || c == cur || mark[c] == gen)
                continue;
            mark[c] = gen;
            is_border = 1;
            trials++;
            graph_stats_move_vertex(&s, &w, adj, deg, p, u, c);
            double sg, ta;
            objective_metrics(&s, p, &sg, &ta);
            graph_stats_move_vertex(&s, &w, adj, deg, p, u, cur);
            double gain = sg * ta - tw0;
            if (gain > 0.0) {
                improves = 1;
                if (gain > max_gain) {
                    max_gain = gain;
                    max_v = u;
                    max_from = cur;
                    max_to = c;
                }
            }
        }
        if (!is_border)
            continue;
        if (core[u]) {
            border_core++;
            bad_core += improves;
        } else {
            border_per++;
            bad_per += improves;
        }
    }

    long pairs_adj = 0, viol_i4 = 0, viol_i6 = 0;
    for (int k = 0; k < K; k++) {
        if (s.community_size[k] <= 0)
            continue;
        for (int j = k + 1; j < K; j++) {
            if (s.community_size[j] <= 0 || s.inter_edges[k][j] <= 0)
                continue;
            pairs_adj++;
            long long g = 2LL * (long long)s.m_total * (long long)s.inter_edges[k][j] -
                          (long long)s.degree_sum[k] * (long long)s.degree_sum[j];
            if (g > 0) {
                viol_i4++;
                if (s.cross_triangles[k][j] > 0)
                    viol_i6++;
            }
        }
    }

    double sig1, tau1;
    objective_metrics(&s, p, &sig1, &tau1);
    printf("Twins: %.6f (σ=%.6f τ=%.6f); após os testes: %.6f\n", tw0, sig0, tau0, sig1 * tau1);
    printf("Condição 1 (migração de borda): %ld testes\n", trials);
    printf("  vértices de borda no 2-core: %ld, com migração que aumenta twins: %ld\n", border_core, bad_core);
    printf("  vértices de borda fora do 2-core: %ld, com migração que aumenta twins: %ld\n", border_per, bad_per);
    if (max_v >= 0)
        printf("  maior ganho: %.3e (vértice interno %d, de %d para %d)\n", max_gain, max_v, max_from, max_to);
    printf("Condição 2 (fusão): %ld pares vizinhos; satisfazem I4 (g > 0): %ld; I6 (g > 0 e T_cross > 0): %ld\n",
           pairs_adj, viol_i4, viol_i6);
    printf("EQUILIBRIO %ld %ld %ld %ld %ld %ld %ld %.6e\n", border_core, bad_core, border_per, bad_per, pairs_adj,
           viol_i4, viol_i6, max_gain);

    free(mark);
    graph_stats_workspace_free(&w);
    free_graph_stats(&s);
    free(core);
    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(deg);
    free(pairs);
    return 0;
}

int main(int argc, char *argv[]) {

    if (argc < 3) {
        usage(argv[0]);
        return 1;
    }

    VariantSet v = VARIANT_SET_DEFAULT;
    unsigned seen = 0;

    int tau_alt = 0;
    int equilibrio = 0;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--tau-alt") == 0) {
            tau_alt = 1;
            continue;
        }
        if (strcmp(argv[i], "--equilibrio") == 0) {
            equilibrio = 1;
            continue;
        }
        int rc = parse_variant_flag(argv[i], "AS", &v, &seen);
        if (rc < 0)
            return 1;
        if (rc == 0) {
            fprintf(stderr, "Argumento desconhecido: %s\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    Partition p = load_partition(argv[2]);

    if (equilibrio) {
        int rc = check_equilibrium(argv[1], &p, v);
        free_partition(&p);
        return rc;
    }

    /* σ, τ, Q e métricas por comunidade não leem as matrizes K×K (A5 usa inter_edges para vol(R_k)). */
    if (v.attractivity != ATTRACTIVITY_A5)
        graph_stats_set_pair_matrices(0);
    GraphStats stats = compute_graph_stats(argv[1], &p, v.attractivity, v.integrity);

    double sigma, tau;
    objective_metrics(&stats, &p, &sigma, &tau);

    double Q = modularity(&stats, &p);

    printf("Attractivity variant: %s\n", attractivity_name(v.attractivity));
    printf("Integrity variant: %s\n", integrity_name(v.integrity));
    printf("Modularity: %.4f\n", Q);
    printf("Integrity: %.4f\n", sigma);
    printf("Attractivity: %.4f\n", tau);
    printf("Twins: %.4f\n", sigma * tau);
    if (tau_alt)
        tau_alt_print(argv[1], &stats, &p, sigma);

    int K = p.num_communities;
    double *sigma_k = (double *)malloc((size_t)K * sizeof(double));
    double *tau_k = (double *)malloc((size_t)K * sizeof(double));

    if (!sigma_k || !tau_k) {
        fprintf(stderr, "Erro: falha a alocar métricas por comunidade.\n");
        free(sigma_k);
        free(tau_k);
        free_graph_stats(&stats);
        free_partition(&p);
        return 1;
    }

    community_integrity_attractivity(&stats, &p, sigma_k, tau_k);

    printf("\nPor comunidade (k | n_k | integridade | atratividade):\n");
    for (int k = 0; k < K; k++) {
        int nk = stats.community_size[k];
        if (nk <= 0)
            continue;
        printf("  %d | %d | %.4f | %.4f\n", k, nk, sigma_k[k], tau_k[k]);
    }

    free(sigma_k);
    free(tau_k);
    free_graph_stats(&stats);
    free_partition(&p);

    return 0;
}
