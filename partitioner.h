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
    IntegrityVariant integrity;
    InitialPartitionVariant initial;
    /* M6 (DEC-034; default desde DEC-036): nas Etapas 2 e 5, testar só as comunidades dos vizinhos
     * rotulados (todas se não houver). 0 = todas as K comunidades (comportamento até DEC-035). */
    int neighbor_candidates;
} PartitionerOptions;

#define PARTITIONER_OPTIONS_DEFAULT                                                        \
    {                                                                                      \
        .output_dir = NULL, .debug = 0, .ground_truth_file = NULL,                        \
        .attractivity = ATTRACTIVITY_A1, .insularity = INSULARITY_I1,                       \
        .integrity = INTEGRITY_S1, .initial = INITIAL_P1, .neighbor_candidates = 1          \
    }

/*
 * Constrói uma partição a partir das arestas (pipeline completo em docs/algoritmo.md):
 *   Etapa 1  partição inicial (P1 gulosa por fecho triangular | P2 singletons) + 2-core;
 *            vértices fora do 2-core ficam -1 e são excluídos das Etapas 2–4;
 *   Etapa 2  órfãos de triângulo → comunidade que maximiza twins (ordem por fronteira dinâmica);
 *   Etapas 3↔4  refino de bordas (twins) e fusões pelo filtro de insularidade (I1/I2/I3),
 *            repetidos enquanto houver migração ou fusão (até 512 voltas);
 *   Etapa 5  (final) vértices fora do 2-core → comunidade que maximiza twins.
 * Sem debug: só calcula a partição e grava partitions.txt + vertex_ids.txt (se output_dir != NULL).
 * Com debug: grava também Fase1/2.txt, Fase{1..5}_debug.txt, checkpoints fase3_loopNN / fase4_loopNN
 * (.txt + .png via plot_partition.py) e imprime métricas por etapa.
 * O chamador liberta o resultado com free_partition().
 */
Partition partition_by_triangles(const char *edges_file, const PartitionerOptions *opts);

/* Grava "índice_denso comunidade" por linha (ver load_partition em reader.c). */
void save_partition(const char *filename, const Partition *p);

#endif
