#ifndef GRAPH_STATS_H
#define GRAPH_STATS_H

#include "reader.h"

typedef struct {
    int n;
    int num_communities;
    long m;

    int *degree;

    long *internal_edges;
    long *degree_sum;
    long *cut_edges;

    int *community_size;

    /* dvk[v][k] = número de vizinhos do nó v na comunidade k */
    int **dvk;

    long **inter_edges;

    long *internal_triangles;
    long **cross_triangles;

} GraphStats;

GraphStats compute_graph_stats(const char *edges_file, Partition *p);
void free_graph_stats(GraphStats *s);

#endif