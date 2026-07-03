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

static void join_path(char *out, size_t cap, const char *dir, const char *name) {

    size_t n = strlen(dir);
    if (n > 0 && dir[n - 1] == '/')
        snprintf(out, cap, "%s%s", dir, name);
    else
        snprintf(out, cap, "%s/%s", dir, name);
}

static int file_is_readable(const char *path) {

    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* Mesma convenção que run_optim_plots.sh: <pasta_de_edges>/communities.txt */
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

int main(int argc, char *argv[]) {

    if (argc < 2) {
        fprintf(stderr, "Uso: %s edges.txt [diretorio_saida/] [--debug|-d]\n", argv[0]);
        fprintf(stderr, "  Sem --debug: corre em silêncio; grava partitions.txt se diretório indicado.\n");
        fprintf(stderr, "  Com --debug: diagnóstico no terminal, Fase1/2, loops, PNGs, *_debug.txt e NMI.\n");
        return 1;
    }

    const char *edges_file = argv[1];
    const char *output_dir = NULL;
    int debug = 0;

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--debug") == 0 || strcmp(argv[i], "-d") == 0) {
            debug = 1;
        } else if (output_dir == NULL) {
            output_dir = argv[i];
        } else {
            fprintf(stderr, "Argumento desconhecido: %s\n", argv[i]);
            return 1;
        }
    }

    PartitionerOptions opts = PARTITIONER_OPTIONS_DEFAULT;
    opts.output_dir = output_dir;
    opts.debug = debug;

    Partition p = partition_by_triangles(edges_file, &opts);

    GraphStats s = compute_graph_stats(edges_file, &p);
    printf("Modularity:%.4f\n", modularity(&s, &p));
    printf("Twins: %.4f\n", twins(&s, &p));
    printf("Triplete: %.4f\n", triplete(&s, &p));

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
