#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reader.h"
#include "graph_stats.h"
#include "objective.h"
#include "variants.h"

static void usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s edges.txt communities.txt [--A1|--A2|--A3]\n"
            "  Reavalia σ, τ, twins na partição dada (default --A1).\n",
            prog);
}

int main(int argc, char *argv[]) {

    if (argc < 3) {
        usage(argv[0]);
        return 1;
    }

    AttractivityVariant attractivity = ATTRACTIVITY_A1;
    int seen_A = 0;

    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--A1") == 0 || strcmp(argv[i], "--A2") == 0 ||
            strcmp(argv[i], "--A3") == 0) {
            AttractivityVariant a;
            if (!parse_attractivity(argv[i] + 2, &a)) {
                fprintf(stderr, "Flag inválida: %s\n", argv[i]);
                return 1;
            }
            if (seen_A && a != attractivity) {
                fprintf(stderr, "Erro: só uma flag de atratividade.\n");
                return 1;
            }
            attractivity = a;
            seen_A = 1;
        } else {
            fprintf(stderr, "Argumento desconhecido: %s\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    Partition p = load_partition(argv[2]);

    GraphStats stats = compute_graph_stats(argv[1], &p, attractivity);

    double sigma, tau;
    objective_metrics(&stats, &p, &sigma, &tau);

    double Q = modularity(&stats, &p);
    double Omega = sigma * tau;

    printf("Attractivity variant: %s\n", attractivity_name(attractivity));
    printf("Modularity: %.4f\n", Q);
    printf("Integrity: %.4f\n", sigma);
    printf("Attractivity: %.4f\n", tau);
    printf("Twins: %.4f\n", Omega);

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
