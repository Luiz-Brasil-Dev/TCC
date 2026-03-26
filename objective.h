#ifndef OBJECTIVE_FUNCTIONS_H
#define OBJECTIVE_FUNCTIONS_H

#include "graph_stats.h"

double modularity(GraphStats *s, Partition *p);
double twins(GraphStats *s, Partition *p);
double triplete(GraphStats *s, Partition *p);

void objective_metrics(GraphStats *s, Partition *p, double *out_sigma, double *out_tau, double *out_insularity);

#endif