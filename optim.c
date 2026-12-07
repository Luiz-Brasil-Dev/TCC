#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libgen.h>
#include <sys/stat.h>
#include "reader.h"
#include "graph_stats.h"
#include "objective.h"
#include "partitioner.h"
#include "util.h"
#include "variants.h"

static int file_is_readable(const char *path) {

    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* Mesma convenção que scripts/tcc.py: <pasta_de_edges>/communities.txt */
static int resolve_ground_truth(const char *edges_file, char *out, size_t cap) {

    char *copy = strdup(edges_file);
    if (!copy)
        return 0;
    char *dir = dirname(copy);
    if (snprintf(out, cap, "%s/communities.txt", dir) >= (int)cap) {
        free(copy);
        return 0;
    }
    free(copy);
    return file_is_readable(out);
}

/* Reutiliza o binário eval_nmi (correr optim a partir da raiz do repositório). */
static void try_eval_nmi(const char *ground_truth, const char *partition_file) {

    char cmd[8192];
    int n = snprintf(cmd, sizeof(cmd), "./eval_nmi \"%s\" \"%s\"", ground_truth, partition_file);
    if (n <= 0 || (size_t)n >= sizeof(cmd)) {
        fprintf(stderr, "try_eval_nmi: caminho demasiado longo\n");
        return;
    }

    fflush(stdout);
    FILE *fp = popen(cmd, "r");
    if (!fp) {
        fprintf(stderr, "  (aviso: NMI não calculado — popen falhou)\n");
        return;
    }

    char line[256];
    while (fgets(line, sizeof(line), fp) != NULL)
        fputs(line, stdout);

    int rc = pclose(fp);
    if (rc != 0)
        fprintf(stderr,
                "  (aviso: NMI não calculado — ./eval_nmi na cwd? código %d)\n", rc);
}

static void usage(const char *prog) {
    fprintf(stderr,
            "Uso: %s edges.txt [diretorio_saida/] [--debug|-d] [--P1|--P2] [--A1|--A2|--A3|--A4|--A5|--A6] [--I1|--I2|--I3|--I4|--I5|--I6] [--S1|--S2|--S3] [--cand-todas] [--refino|--refino-fusao] [--leiden-twins|--leiden-twins-filtro] [--semente=N] [--sem-integridade] [--sem-atratividade] [--sem-2core] [--sem-insularidade] [--so-chute]\n"
            "  Sem --debug: corre em silêncio; grava partitions.txt se diretório indicado.\n"
            "  Com --debug: diagnóstico no terminal, Fase1/2, loops, PNGs, *_debug.txt e NMI.\n"
            "  Partição inicial (default P1): --P1 | --P2\n"
            "  Atratividade (default A1): --A1 | --A2 | --A3 | --A4 (triângulos próprios) | --A5 (A4 + termo regional) | --A6 (A2 com triângulos próprios)\n"
            "  Insularidade (default I1): --I1 | --I2 | --I3 | --I4 | --I5 | --I6\n"
            "  Integridade (default S1): --S1 | --S2 | --S3\n"
            "  Etapas 2 e 5: --cand-vizinhos (default, M6, DEC-036) | --cand-todas (todas as K, até DEC-035)\n"
            "  Etapa 6 (R1, DEC-040): --refino (divisão e movimento de blocos por twins; default desligado)\n"
            "  Etapa 6 (R2): --refino-fusao (R1 + comunidade inteira para vizinha, se twins melhorar)\n"
            "  Estudo à parte (DEC-041): --leiden-twins (Leiden com twins no lugar das Etapas 2–6, partindo da\n"
            "    Etapa 1: P1 fecho triangular, P2 singletons); --leiden-twins-filtro (idem, com o filtro de\n"
            "    insularidade I4/I6 nos nós agregados); --semente=N (ordem aleatória do Leiden)\n"
            "  Ablações (DEC-044): --sem-integridade (σ ≡ 1, Ω = τ) | --sem-atratividade (τ ≡ 1, Ω = σ) |\n"
            "    --sem-2core (sem poda do 2-core) | --sem-insularidade (sem Etapa 4)\n"
            "  Estudo do chute (DEC-047): --so-chute (devolve só a partição da Etapa 1; sem rótulo → isolado)\n"
            "  Variantes documentadas em docs/variantes.md.\n",
            prog);
}

int main(int argc, char *argv[]) {

    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }

    const char *edges_file = argv[1];
    const char *output_dir = NULL;
    int debug = 0;
    int neighbor_candidates = 1; /* M6 default (DEC-036) */
    int refine = 0;              /* R1 (DEC-040) */
    int leiden = 0;              /* estudo Leiden-twins (DEC-041) */
    unsigned long long seed = 0;
    int no_integrity = 0, no_attractivity = 0, no_2core = 0, no_insularity = 0; /* DEC-044 */
    int only_seed = 0;                                                           /* DEC-047 */
    VariantSet v = VARIANT_SET_DEFAULT;
    unsigned seen = 0;

    for (int i = 2; i < argc; i++) {
        int rc = parse_variant_flag(argv[i], "PAIS", &v, &seen);
        if (rc < 0)
            return 1;
        if (rc > 0)
            continue;

        if (strcmp(argv[i], "--debug") == 0 || strcmp(argv[i], "-d") == 0) {
            debug = 1;
        } else if (strcmp(argv[i], "--cand-vizinhos") == 0) {
            neighbor_candidates = 1;
        } else if (strcmp(argv[i], "--cand-todas") == 0) {
            neighbor_candidates = 0;
        } else if (strcmp(argv[i], "--refino") == 0) {
            refine = 1;
        } else if (strcmp(argv[i], "--refino-fusao") == 0) {
            refine = 2;
        } else if (strcmp(argv[i], "--leiden-twins") == 0) {
            leiden = 1;
        } else if (strcmp(argv[i], "--leiden-twins-filtro") == 0) {
            leiden = 2;
        } else if (strcmp(argv[i], "--sem-integridade") == 0) {
            no_integrity = 1;
        } else if (strcmp(argv[i], "--sem-atratividade") == 0) {
            no_attractivity = 1;
        } else if (strcmp(argv[i], "--sem-2core") == 0) {
            no_2core = 1;
        } else if (strcmp(argv[i], "--sem-insularidade") == 0) {
            no_insularity = 1;
        } else if (strcmp(argv[i], "--so-chute") == 0) {
            only_seed = 1;
        } else if (strncmp(argv[i], "--semente=", 10) == 0) {
            seed = strtoull(argv[i] + 10, NULL, 10);
        } else if (output_dir == NULL && argv[i][0] != '-') {
            output_dir = argv[i];
        } else {
            fprintf(stderr, "Argumento desconhecido: %s\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    if (leiden && (no_integrity || no_attractivity || no_2core || no_insularity)) {
        fprintf(stderr, "As ablações (--sem-*) não se aplicam ao --leiden-twins.\n");
        return 1;
    }
    if (only_seed && (leiden || refine || no_integrity || no_attractivity || no_insularity)) {
        fprintf(stderr, "--so-chute só combina com --P1/--P2 e --sem-2core.\n");
        return 1;
    }
    if (no_integrity && no_attractivity) {
        fprintf(stderr, "--sem-integridade e --sem-atratividade juntas deixam Ω constante.\n");
        return 1;
    }

    PartitionerOptions opts = PARTITIONER_OPTIONS_DEFAULT;
    opts.output_dir = output_dir;
    opts.debug = debug;
    opts.attractivity = v.attractivity;
    opts.insularity = v.insularity;
    opts.integrity = v.integrity;
    opts.initial = v.initial;
    opts.neighbor_candidates = neighbor_candidates;
    opts.refine = refine;
    opts.leiden = leiden;
    opts.leiden_seed = seed;
    opts.no_integrity = no_integrity;
    opts.no_attractivity = no_attractivity;
    opts.no_2core = no_2core;
    opts.no_insularity = no_insularity;
    opts.only_seed = only_seed;

    if (debug)
        fprintf(stdout, "Variantes: %s × %s × %s × %s\n", initial_name(v.initial),
                attractivity_name(v.attractivity), insularity_name(v.insularity), integrity_name(v.integrity));

    Partition p = partition_by_triangles(edges_file, &opts);

    /* Só Q e twins: as matrizes K×K não são lidas (e com o Leiden-twins K pode ser n). */
    if (v.attractivity != ATTRACTIVITY_A5)
        graph_stats_set_pair_matrices(0);
    GraphStats s = compute_graph_stats(edges_file, &p, v.attractivity, v.integrity);
    printf("Modularity:%.4f\n", modularity(&s, &p));
    printf("Twins: %.4f\n", twins(&s, &p));

    if (debug && output_dir) {
        char gt_path[4096];
        char part_path[4096];
        join_path(part_path, sizeof(part_path), output_dir, "partitions.txt");
        if (resolve_ground_truth(edges_file, gt_path, sizeof(gt_path))) {
            if (file_is_readable(part_path))
                try_eval_nmi(gt_path, part_path);
            else
                fprintf(stderr, "Aviso: %s não encontrado — NMI não calculado.\n", part_path);
        } else {
            fprintf(stderr,
                    "Aviso: sem ground truth — NMI não calculado (communities.txt junto de edges).\n");
        }
    } else if (debug) {
        fprintf(stderr, "Aviso: NMI requer diretório de saída (para partitions.txt).\n");
    }

    free_graph_stats(&s);
    free_partition(&p);

    return 0;
}
