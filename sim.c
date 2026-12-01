#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reader.h"
#include "graph_stats.h"
#include "objective.h"
#include "variants.h"
#include "tau_alt.h"

static void usage(const char *prog) {
    fprintf(stderr,
            "Usage: %s edges.txt communities.txt [--A1|--A2|--A3|--A4|--A5|--A6] [--S1|--S2|--S3] [--tau-alt]\n"
            "  Reavalia σ, τ, twins na partição dada (default --A1, --S1).\n",
            prog);
}

int main(int argc, char *argv[]) {

    if (argc < 3) {
        usage(argv[0]);
        return 1;
    }

    VariantSet v = VARIANT_SET_DEFAULT;
    unsigned seen = 0;

    int tau_alt = 0;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--tau-alt") == 0) {
            tau_alt = 1;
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
