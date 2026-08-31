#ifndef GRAPH_STATS_H
#define GRAPH_STATS_H

#include <stddef.h>
#include "reader.h"
#include "variants.h"

typedef struct {
    int n;             /* |V| no ficheiro de arestas (0…n-1) */
    int n_labeled;     /* vértices com p->community[i] >= 0 (exclui -1) */
    int num_communities;
    long m;

    int *degree;

    long *internal_edges;
    long *degree_sum;
    long *cut_edges;

    int *community_size;

    /* E_k: eficiência global (Latora–Marchiori) do subgrafo induzido por C_k */
    double *community_efficiency;

    /* dvk[v][k] = número de vizinhos do nó v na comunidade k */
    int **dvk;

    /* tvk[v][k] = t_{v,k}: intensidade triangular (A1/A2: internos; A3: + wedges) */
    double **tvk;

    long **inter_edges;

    long *internal_triangles;
    long **cross_triangles;

    /* cross_triangle_cut_edges[k][j] = arestas de C_k para C_j com v ∈ C_j em triângulo interno de C_j */
    long **cross_triangle_cut_edges;

    /* Como tvk foi construído e como η deve ser calculada em objective.c */
    AttractivityVariant attractivity;

} GraphStats;

GraphStats compute_graph_stats(const char *edges_file, Partition *p, AttractivityVariant attractivity);

/* Mesmas estatísticas sem reler o ficheiro: grafo já materializado (pairs únicos, adj ordenado, deg). */
GraphStats compute_graph_stats_from_graph(int n, const int *pairs, size_t np, int **adj, const int *deg,
                                          Partition *p, AttractivityVariant attractivity);

void free_graph_stats(GraphStats *s);

#endif