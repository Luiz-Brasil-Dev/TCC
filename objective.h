#ifndef OBJECTIVE_FUNCTIONS_H
#define OBJECTIVE_FUNCTIONS_H

#include "graph_stats.h"

double modularity(GraphStats *s, Partition *p);
double twins(GraphStats *s, Partition *p);
double twinsI(GraphStats *s, Partition *p);

#endif