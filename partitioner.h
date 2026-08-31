#ifndef PARTITIONER_H
#define PARTITIONER_H

#include "reader.h"
#include "variants.h"

typedef struct {
    const char *output_dir;        /* NULL = não grava ficheiros */
    int debug;                     /* diagnóstico no terminal, debug, checkpoints e PNGs */
    const char *ground_truth_file; /* opcional: communities.txt para NMI em debug */
    AttractivityVariant attractivity;
    InsularityVariant insularity;
} PartitionerOptions;

#define PARTITIONER_OPTIONS_DEFAULT                                                        \
    {                                                                                      \
        .output_dir = NULL, .debug = 0, .ground_truth_file = NULL,                        \
        .attractivity = ATTRACTIVITY_A1, .insularity = INSULARITY_I1                       \
    }

/*
 * Constrói uma partição a partir das arestas.
 * Após a gulosa por triângulos (com absorção por vizinhança), aplica-se o 2-core: vértices fora do núcleo ficam em -1 até à
 * atribuição final por twins (excluídos das etapas 2–4).
 * Etapa 2 (órfãos): maximizar twins entre todas as comunidades; ordem por fronteira dinâmica.
 * Ciclo Etapas 3–4: em cada volta, refino de bordas (twins, destinos nas comunidades dos vizinhos e área restrita
 * a comunidades afetadas) e depois um lote de fusões disjuntas pelo filtro de insularidade (I1/I2/I3);
 * repete enquanto houver migração de borda ou fusão (até 512 voltas).
 * Sem debug: apenas computa a partição e grava partitions.txt (se output_dir != NULL).
 * Com debug: grava Fase1/2, Fase1_debug.txt, Fase2_debug.txt, checkpoints fase3_loopNN / fase4_loopNN (.txt + .png),
 * Fase3_debug.txt, Fase4_debug.txt, Fase5_debug.txt, imprime métricas por etapa (incl. NMI se ground_truth_file).
 */
Partition partition_by_triangles(const char *edges_file, const PartitionerOptions *opts);

/* Grava "índice_denso comunidade" por linha (ver load_partition em reader.c). */
void save_partition(const char *filename, const Partition *p);

#endif
