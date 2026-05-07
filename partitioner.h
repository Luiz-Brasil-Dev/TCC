#ifndef PARTITIONER_H
#define PARTITIONER_H

#include "reader.h"

/*
 * Constrói uma partição a partir das arestas.
 * Após a gulosa por triângulos, aplica-se o 2-core: vértices fora do núcleo ficam em -1 até à
 * atribuição final por twins (excluídos das etapas 2–4).
 * Refino de bordas (twins) e fusões por insularidade (T_in < T_cross): passagem inicial 3→4;
 * rondas extra só se a última Etapa 4 fundiu; cada ronda 3→4 para se não houver migração em 3.
 * Com output_dir grava Fase1.txt, Fase2.txt, checkpoints fase3_loopNN / fase4_loopNN (.txt + .png),
 * Fase3_debug.txt, Fase4_debug.txt e partitions.txt (após atribuir fora do 2-core).
 */
Partition partition_by_triangles(const char *edges_file, const char *output_dir);

/* Grava "índice_denso comunidade" por linha (ver load_partition em reader.c). */
void save_partition(const char *filename, const Partition *p);

#endif
