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
    /* R1 (DEC-040): Etapa 6, refino por twins com divisão de comunidades e movimento de blocos,
     * depois das Etapas 3↔4 e antes da Etapa 5. 0 = desligado (default; pipeline até DEC-039). */
    int refine;
    /* Estudo à parte (DEC-041, Prioridade 4 da ata): no lugar das Etapas 2–6, o algoritmo de Leiden com
     * twins como qualidade, a partir da partição da Etapa 1 (P1: fecho triangular; P2: singletons; os
     * vértices sem rótulo começam isolados). 0 = desligado; 1 = Leiden-twins; 2 = com filtro de
     * insularidade (I4/I6) nos movimentos de nós agregados. */
    int leiden;
    unsigned long long leiden_seed;
    /* Ablações (DEC-044; só para a monografia, todas desligadas por default):
     *   no_integrity     σ ≡ 1 na otimização (Ω = τ);
     *   no_attractivity  τ ≡ 1 na otimização (Ω = σ);
     *   no_2core         sem a poda do 2-core (todos os vértices entram nas Etapas 1–4; Etapa 5 vazia);
     *   no_insularity    Etapa 4 desligada (o ciclo 3↔4 vira só a Etapa 3).
     * As métricas impressas no fim (Q, Twins) continuam sendo as verdadeiras. */
    int no_integrity;
    int no_attractivity;
    int no_2core;
    int no_insularity;
    /* Estudo do chute inicial (DEC-047): devolve a partição da Etapa 1 (com a poda do 2-core) e para;
     * os vértices sem rótulo (órfãos e periferia) ficam isolados, como na entrada do Leiden-twins.
     * Serve para medir a qualidade do chute sozinho e para dar a partição inicial a outros métodos. */
    int only_seed;
} PartitionerOptions;

#define PARTITIONER_OPTIONS_DEFAULT                                                        \
    {                                                                                      \
        .output_dir = NULL, .debug = 0, .ground_truth_file = NULL,                        \
        .attractivity = ATTRACTIVITY_A1, .insularity = INSULARITY_I1,                       \
        .integrity = INTEGRITY_S1, .initial = INITIAL_P1, .neighbor_candidates = 1,         \
        .refine = 0, .leiden = 0, .leiden_seed = 0, .no_integrity = 0,                     \
        .no_attractivity = 0, .no_2core = 0, .no_insularity = 0, .only_seed = 0            \
    }

/*
 * Constrói uma partição a partir das arestas (pipeline completo em docs/algoritmo.md):
 *   Etapa 1  partição inicial (P1 gulosa por fecho triangular | P2 singletons) + 2-core;
 *            vértices fora do 2-core ficam -1 e são excluídos das Etapas 2–4;
 *   Etapa 2  órfãos de triângulo → comunidade que maximiza twins (ordem por fronteira dinâmica);
 *   Etapas 3↔4  refino de bordas (twins) e fusões pelo filtro de insularidade (I1/I2/I3),
 *            repetidos enquanto houver migração ou fusão (até 512 voltas);
 *   Etapa 6  (opcional, opts->refine) divisão e movimento de blocos por twins (DEC-040);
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
