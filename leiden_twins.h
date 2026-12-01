#ifndef LEIDEN_TWINS_H
#define LEIDEN_TWINS_H

#include "graph_stats.h"
#include "reader.h"
#include "variants.h"

/*
 * Estudo à parte (Prioridade 4 da ata, DEC-041): algoritmo de Leiden (Traag, Waltman e van Eck, 2019)
 * com twins = σ·τ como função de qualidade, no lugar da modularidade. Não faz parte do método.
 */
typedef struct {
    int filter;                   /* 1: nível ≥ 1 só move um nó agregado para comunidade não vazia se
                                     a insularidade aprovar o par (nó, comunidade) */
    InsularityVariant insularity; /* I4 ou I6 (com filter = 1) */
    unsigned long long seed;      /* ordem aleatória dos nós e desempates do refinamento */
    int max_iterations;           /* iterações completas (cada uma recomeça dos vértices); para antes
                                     se o twins não melhorar */
} LeidenTwinsOptions;

typedef struct {
    int iterations;     /* iterações completas executadas */
    int levels;         /* níveis de agregação somados */
    long moves;         /* movimentos aceitos na fase de movimento local */
    long refine_merges; /* fusões de nós na fase de refinamento */
    long trials;        /* avaliações de twins */
    long filtered;      /* candidatos vetados pelo filtro de insularidade */
    double twins_start, twins_end;
} LeidenTwinsDiag;

/*
 * Otimiza twins a partir da partição p (todos os vértices rotulados, rótulos 0…K−1). s deve ter sido
 * construído sobre p (pode ser sem as matrizes K×K, graph_stats_set_pair_matrices(0)) e ws deve ter os
 * triângulos por vértice (graph_stats_workspace_build_triangles). Exige S3 e A1, A3 ou A4 (η sem K).
 * No fim, p fica compactada (sem rótulos vazios) e s coerente com p.
 */
void leiden_twins(int n, int **adj, const int *deg, const int *pairs, size_t np, GraphStats *s,
                  GraphStatsWorkspace *ws, Partition *p, const LeidenTwinsOptions *o, LeidenTwinsDiag *d);

#endif
