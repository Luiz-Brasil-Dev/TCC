#include <stdio.h>
#include "reader.h"
#include "graph_stats.h"
#include "objective.h"

int main(int argc, char *argv[]) {

    if (argc != 3) {
        printf("Usage: %s edges.txt communities.txt\n", argv[0]);
        return 1;
    }

    Partition p = load_partition(argv[2]);

    GraphStats stats = compute_graph_stats(argv[1], &p);

    double Q = modularity(&stats, &p);
    double Omega = twins(&stats, &p);
    double OmegaT = triplete(&stats, &p);

    printf("Modularity: %.4f\n", Q);
    printf("Twins: %.4f\n", Omega);
    printf("Triplete: %.4f\n", OmegaT);

    free_graph_stats(&stats);
    free_partition(&p);

    return 0;
}