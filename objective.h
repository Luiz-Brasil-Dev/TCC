#ifndef OBJECTIVE_FUNCTIONS_H
#define OBJECTIVE_FUNCTIONS_H

#include "graph_stats.h"

/* Modularidade Q = Σ_k [m_k/m − (d_k/2m)²]. */
double modularity(GraphStats *s, Partition *p);

/* twins = σ · τ (integridade × atratividade globais). */
double twins(GraphStats *s, Partition *p);

/* σ e τ globais (ponderados por n_k/n); ponteiros podem ser NULL. */
void objective_metrics(GraphStats *s, Partition *p, double *out_sigma, double *out_tau);

/* Preenche σ_k e τ_k por comunidade (índices 0 … num_communities−1).
 * σ_k (0 se n_k ≤ 1): S1 = E_k (eficiência Latora–Marchiori); S2 = densidade 2m_k/(n_k(n_k-1)).
 * τ_k = média de η_{v,k} sobre v ∈ C_k (η conforme s->attractivity: A1/A3 razão, A2 1/N).
 * Ponteiros podem ser NULL para omitir um dos vetores. */
void community_integrity_attractivity(GraphStats *s, Partition *p, double *out_sigma_k, double *out_tau_k);

/* η(v, k) conforme s->attractivity, a partir da linha tvk[v][·] (num_communities colunas). */
double objective_engagement(const GraphStats *s, int v, int k, int num_communities);

#endif
