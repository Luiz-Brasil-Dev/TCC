#ifndef GRAPH_LOAD_H
#define GRAPH_LOAD_H

#include <stddef.h>

/*
 * Lê arestas (texto ou .bin), elimina laços/duplicatas, renumerará vértices para 0..n-1 (n = vértices distintos).
 * *out_orig_ids[i] é o ID original do vértice interno i (lista ordenada); o chamador deve dar free().
 * Sem arestas: *out_n = 0, *out_edges = NULL, *out_orig_ids = NULL, *out_num = 0.
 */
void graph_load_edges_dense(const char *path, int *out_n, int **out_edges, size_t *out_num, int **out_orig_ids);

void graph_save_vertex_ids(const char *path, const int *orig_ids, int n);

#endif
