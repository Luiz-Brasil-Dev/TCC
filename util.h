#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

/*
 * Utilitários partilhados (antes duplicados em partitioner.c, graph_stats.c, graph_load.c,
 * eval_nmi.c e optim.c). Ver docs/decisoes.md (DEC-012).
 */

/* Comparador de int para qsort (ordem crescente). */
int cmp_int(const void *a, const void *b);

/* Busca binária: 1 se x está no vetor ordenado a[0..len-1]. Usado como teste de aresta u–x em adj[u]. */
int sorted_contains(const int *a, int len, int x);

/* deg[i] = grau do vértice i a partir de pares únicos (u,v). */
void degree_from_pairs(int n, const int *pairs, size_t np, int *deg);

/* Preenche adj[i] (já alocado com deg[i] posições) e ordena cada lista. */
void build_sorted_adj(int n, const int *pairs, size_t np, int **adj, const int *deg);

/* out = dir + "/" + name (sem barra duplicada). */
void join_path(char *out, size_t cap, const char *dir, const char *name);

#endif
