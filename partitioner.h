#ifndef PARTITIONER_H
#define PARTITIONER_H

#include "reader.h"

typedef struct {
    const char *output_dir;        /* NULL = não grava ficheiros */
    int debug;                     /* diagnóstico no terminal, debug, checkpoints e PNGs */
    const char *ground_truth_file; /* opcional: communities.txt para NMI em debug */
} PartitionerOptions;

#define PARTITIONER_OPTIONS_DEFAULT \
    { .output_dir = NULL, .debug = 0, .ground_truth_file = NULL }

/*
 * Constrói uma partição a partir das arestas.
 * Após a gulosa por triângulos (com absorção por vizinhança), aplica-se o 2-core: vértices fora do núcleo ficam em -1 até à
 * atribuição final por twins (excluídos das etapas 2–4).
 * Refino de bordas (twins) e fusões por insularidade (T_in < T_cross): Etapa 3 inicial, depois
 * alterna uma fusão (Etapa 4) com Etapa 3 até não haver candidato de fusão.
 * Sem debug: apenas computa a partição e grava partitions.txt (se output_dir != NULL).
 * Com debug: grava Fase1/2, checkpoints fase3_loopNN / fase4_loopNN (.txt + .png),
 * Fase3_debug.txt, Fase4_debug.txt, imprime métricas por etapa (incl. NMI se ground_truth_file).
 */
Partition partition_by_triangles(const char *edges_file, const PartitionerOptions *opts);

/* Grava "índice_denso comunidade" por linha (ver load_partition em reader.c). */
void save_partition(const char *filename, const Partition *p);

#endif
