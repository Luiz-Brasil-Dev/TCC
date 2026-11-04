#ifndef TAU_ALT_H
#define TAU_ALT_H

#include "graph_stats.h"
#include "reader.h"

/* Imprime τ e twins das atratividades candidatas da INV-004 (só avaliação; `sim --tau-alt`). */
void tau_alt_print(const char *edges_file, const GraphStats *s, const Partition *p, double sigma);

#endif
