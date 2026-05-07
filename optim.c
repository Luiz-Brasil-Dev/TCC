#include <stdio.h>
#include "reader.h"
#include "graph_stats.h"
#include "objective.h"
#include "partitioner.h"

int main(int argc, char *argv[]) {

    if (argc != 3) {
        fprintf(stderr, "Uso: %s edges.txt diretorio_saida/\n", argv[0]);
        fprintf(stderr, "  Escreve Fase1/2, fase3_loop*/fase4_loop* e partitions.txt no diretório.\n");
        return 1;
    }

    Partition p = partition_by_triangles(argv[1], argv[2]);

    GraphStats s = compute_graph_stats(argv[1], &p);
    printf("Modularity:%.4f\n", modularity(&s, &p));
    printf("Twins: %.4f\n", twins(&s, &p));
    printf("Triplete: %.4f\n", triplete(&s, &p));

    free_graph_stats(&s);
    free_partition(&p);

    return 0;
}
