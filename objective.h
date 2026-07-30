#ifndef OBJECTIVE_FUNCTIONS_H
#define OBJECTIVE_FUNCTIONS_H

#include "graph_stats.h"

double modularity(GraphStats *s, Partition *p);
double twins(GraphStats *s, Partition *p);
double triplete(GraphStats *s, Partition *p);

void objective_metrics(GraphStats *s, Partition *p, double *out_sigma, double *out_tau, double *out_insularity);

/* Preenche σ_k e τ_k por comunidade (índices 0 … num_communities−1).
 * σ_k = 2·E_in[k]/(n_k−1) se n_k>1, senão 0; τ_k = atratividade da comunidade k.
 * Ponteiros podem ser NULL para omitir um dos vetores. */
void community_integrity_attractivity(GraphStats *s, Partition *p, double *out_sigma_k, double *out_tau_k);

#endif