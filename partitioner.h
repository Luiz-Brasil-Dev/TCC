#ifndef PARTITIONER_H
#define PARTITIONER_H

#include "reader.h"

/*
 * Constrói uma partição a partir das arestas.
 * A etapa de insularidade funde a comunidade menor na maior quando T_in(menor) < T_cross(menor, maior)
 * Imprime métricas e partição após cada etapa; com output_dir grava Fase1.txt … Fase4.txt, partitions.txt e Fase4_debug.txt.
 */
Partition partition_by_triangles(const char *edges_file, const char *output_dir);

void save_partition(const char *filename, const Partition *p);

#endif
