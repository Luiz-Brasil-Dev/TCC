#ifndef GRAPH_STATS_H
#define GRAPH_STATS_H

#include <stddef.h>
#include "reader.h"
#include "variants.h"

/*
 * Estatísticas de uma partição sobre o grafo denso. Vértices com rótulo -1 são ignorados
 * (as arestas/triângulos que os tocam não contam). Mantidas incrementalmente por
 * graph_stats_move_vertex* durante o particionador.
 */
typedef struct {
    int n;               /* |V| do grafo denso (0…n-1) */
    int num_communities; /* K */
    long m;              /* arestas com ambos os extremos rotulados */

    long *internal_edges; /* [K] m_k: arestas internas de C_k */
    long *degree_sum;     /* [K] soma dos graus (no grafo completo) dos membros de C_k */
    int *community_size;  /* [K] n_k */

    /* [K] E_k: eficiência global (Latora–Marchiori) do subgrafo induzido por C_k; só preenchido em S1 */
    double *community_efficiency;

    /* [n][K] t_{v,k}: intensidade triangular (A1/A2: triângulos internos; A3: + wedges) */
    double **tvk;

    long **inter_edges; /* [K][K] arestas entre C_k e C_j */

    long *internal_triangles; /* [K] T_in(k) */
    long **cross_triangles;   /* [K][K] T_cross(k,j): triângulos com 2 vértices numa e 1 na outra */

    /* cross_triangle_cut_edges[k][j] = arestas de C_k para C_j com v ∈ C_j em triângulo interno de C_j */
    long **cross_triangle_cut_edges;

    /* Como tvk foi construído e como η deve ser calculada em objective.c */
    AttractivityVariant attractivity;
    /* S1: σ_k = E_k; S2: σ_k = densidade interna (sem BFS em move) */
    IntegrityVariant integrity;

} GraphStats;

/* Buffers reutilizáveis para move/trial sem malloc por operação (obrigatório nas funções de move). */
typedef struct {
    int *tri_per_nbr; /* [max_deg] triângulos internos por vizinho no delta de um vértice */
    int *bfs_members;
    int *bfs_dist;
    int *bfs_queue;
    int n_cap;
    unsigned long bfs_calls;
} GraphStatsWorkspace;

GraphStats compute_graph_stats(const char *edges_file, Partition *p, AttractivityVariant attractivity,
                               IntegrityVariant integrity);

/* Mesmas estatísticas sem reler o ficheiro: grafo já materializado (pairs únicos, adj ordenado, deg). */
GraphStats compute_graph_stats_from_graph(int n, const int *pairs, size_t np, int **adj, const int *deg,
                                          Partition *p, AttractivityVariant attractivity,
                                          IntegrityVariant integrity);

void free_graph_stats(GraphStats *s);

/*
 * Actualiza s e p->community[v] de old para new_c (new_c == old: no-op).
 * old/new_c podem ser -1. Mantém coerência para σ/τ (tvk, E_k, tamanhos, arestas).
 * cross_triangle_cut_edges não é actualizado em move_vertex; usar graph_stats_refresh_cross_triangle_cut_edges.
 */
void graph_stats_move_vertex(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg, Partition *p, int v,
                             int new_c);

void graph_stats_workspace_init(GraphStatsWorkspace *w, int n, int max_deg);
void graph_stats_workspace_free(GraphStatsWorkspace *w);
void graph_stats_workspace_reset_diag(GraphStatsWorkspace *w);

/* Partição, arestas, triângulos e tvk; não recalcula community_efficiency. */
void graph_stats_move_vertex_structural(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg,
                                        Partition *p, int v, int new_c);

void graph_stats_recompute_efficiency(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg,
                                      Partition *p, int k);

/* Compara σ/τ com rebuild completo; aborta se |Δ| > tol. Só para diagnóstico. */
void graph_stats_self_check_objective(GraphStats *s, int **adj, const int *deg, const int *pairs, size_t np,
                                      Partition *p, double tol);

/* Como graph_stats_merge_communities mantém cross_triangle_cut_edges (só I3 lê esse campo). */
typedef enum {
    CUT_EDGES_SKIP,  /* não actualiza (I1/I2): o campo fica desactualizado */
    CUT_EDGES_FULL,  /* recontagem global */
    CUT_EDGES_LOCAL  /* delta local; exige a matriz correcta antes da fusão */
} CutEdgesUpdate;

/*
 * Move todos os vértices de from para into (rótulos + stats estruturais). E_k de from/into fica
 * desactualizado (recalcular depois, p.ex. em graph_stats_compact_labels).
 */
void graph_stats_merge_communities(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg, Partition *p,
                                   int from, int into, CutEdgesUpdate cut_update);

void graph_stats_refresh_cross_triangle_cut_edges(GraphStats *s, int **adj, const int *deg, Partition *p);

/*
 * Depois de relabel da partição (old_to_new[c] = novo rótulo, -1 = comunidade vazia removida):
 * reindexa todos os campos para new_C comunidades e recalcula E_k (S1) das comunidades com
 * recompute_efficiency[k] != 0. Equivale a reconstruir as stats, sem enumerar triângulos.
 */
void graph_stats_compact_labels(GraphStats *s, GraphStatsWorkspace *w, int **adj, const int *deg, Partition *p,
                                const int *old_to_new, int new_C, const unsigned char *recompute_efficiency);

#ifdef PARTITIONER_MERGE_SELF_CHECK
/* Compara (igualdade exacta) com um rebuild completo; aborta em divergência. */
void graph_stats_assert_matches_rebuild(GraphStats *s, int **adj, const int *deg, const int *pairs, size_t np,
                                        Partition *p, int check_cut_edges, int check_efficiency);
#endif

#endif
