/*
 * Estatísticas do grafo condicionadas à partição atual.
 *
 * Uma única passagem pelas arestas (arquivo texto ou binário em memória) preenche:
 *   - grau por vértice;
 *   - por comunidade k: arestas internas, soma dos graus, arestas de corte;
 *   - dvk[v][k]: quantos vizinhos de v pertencem à comunidade k (base para τ em objective.c);
 *   - inter_edges[k][j]: arestas entre comunidades k e j (simétrico; para insularidade em triplete).
 *
 * Requer que p->community[i] ∈ [0, num_communities) para todo vértice i.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "graph_stats.h"

#define BYTES_PER_EDGE (2 * sizeof(int32_t))

static int is_binary_file(const char *path) {
    const char *dot = strrchr(path, '.');
    return dot && strcmp(dot, ".bin") == 0;
}

/* Parser leve para ficheiros de arestas em texto (inteiros separados por espaço/linha). */

static int parse_int(const char **pp, const char *end, int *out) {
    const char *p = *pp;

    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
        p++;

    if (p >= end || *p < '0' || *p > '9')
        return 0;

    int val = 0;

    while (p < end && *p >= '0' && *p <= '9') {
        val = val * 10 + (*p - '0');
        p++;
    }

    *pp = p;
    *out = val;

    return 1;
}

GraphStats compute_graph_stats(const char *edges_file, Partition *p) {

    /* --- Carregar ficheiro inteiro em memória (mmap) para leitura contínua --- */

    int fd = open(edges_file, O_RDONLY);
    if (fd == -1) {
        printf("Error opening edges file\n");
        exit(1);
    }

    struct stat st;

    if (fstat(fd, &st) == -1) {
        printf("Error stating edges file\n");
        close(fd);
        exit(1);
    }

    size_t file_size = (size_t) st.st_size;
    const char *buf = NULL;

    if (file_size > 0) {
        buf = (const char *) mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd, 0);

        if (buf == MAP_FAILED) {
            printf("Error mmap edges file\n");
            close(fd);
            exit(1);
        }
    }

    close(fd);

    int n = p->n;
    int C = p->num_communities;

    /* --- Alocar acumuladores: graus, contagens por comunidade, matriz dvk e inter_edges --- */

    int *degree = calloc(n, sizeof(int));
    long *internal_edges = calloc(C, sizeof(long));
    long *degree_sum = calloc(C, sizeof(long));
    long *cut_edges = calloc(C, sizeof(long));
    int *community_size = calloc(C, sizeof(int));

    /* Matriz dvk[v][k]: uma linha por vértice, uma coluna por comunidade. */

    int **dvk = malloc(n * sizeof(int*));
    for (int i = 0; i < n; i++)
        dvk[i] = calloc(C, sizeof(int));

    long **inter_edges = malloc(C * sizeof(long*));
    for (int i = 0; i < C; i++)
        inter_edges[i] = calloc(C, sizeof(long));

    /* Tamanho de cada comunidade (só leitura da partição; não percorre arestas). */

    for (int i = 0; i < n; i++)
        community_size[p->community[i]]++;

    long m = 0;
    const int is_bin = is_binary_file(edges_file);

    /*
     * --- Uma passagem por todas as arestas ---
     * Para cada (u,v): atualiza graus; dvk conta vizinhança por rótulo de comunidade;
     * se cu==cv conta aresta interna; senão, cortes e inter_edges entre pares de comunidades.
     * m = número de linhas/entradas (mesmo critério que em objective.c).
     */

    if (is_bin && file_size > 0) {

        size_t num_edges = file_size / BYTES_PER_EDGE;
        const int32_t *edges = (const int32_t *) buf;

        for (size_t k = 0; k < num_edges; k++) {

            int u = (int) edges[2 * k];
            int v = (int) edges[2 * k + 1];

            degree[u]++;
            degree[v]++;

            int cu = p->community[u];
            int cv = p->community[v];

            /* Vizinho de u na comunidade de v (e o simétrico para v). */

            dvk[u][cv]++;
            dvk[v][cu]++;

            if (cu == cv)
                internal_edges[cu]++;
            else {
                cut_edges[cu]++;
                cut_edges[cv]++;

                inter_edges[cu][cv]++;
                inter_edges[cv][cu]++;
            }

            m++;
        }
    }

    else {

        /* Mesma lógica que o ramo binário; formato texto. */

        const char *cur = buf;
        const char *end = buf + file_size;

        while (cur < end) {

            int u, v;

            if (!parse_int(&cur, end, &u) || !parse_int(&cur, end, &v))
                break;

            degree[u]++;
            degree[v]++;

            int cu = p->community[u];
            int cv = p->community[v];

            dvk[u][cv]++;
            dvk[v][cu]++;

            if (cu == cv)
                internal_edges[cu]++;
            else {
                cut_edges[cu]++;
                cut_edges[cv]++;

                inter_edges[cu][cv]++;
                inter_edges[cv][cu]++;
            }

            m++;
        }
    }

    if (buf != NULL && file_size > 0)
        munmap((void *) buf, file_size);

    /* Soma dos graus dos vértices por comunidade (para modularidade e σ). */

    for (int i = 0; i < n; i++)
        degree_sum[p->community[i]] += degree[i];

    GraphStats s;

    s.n = n;
    s.num_communities = C;
    s.m = m;
    s.degree = degree;
    s.internal_edges = internal_edges;
    s.degree_sum = degree_sum;
    s.cut_edges = cut_edges;
    s.community_size = community_size;
    s.dvk = dvk;
    s.inter_edges = inter_edges;

    return s;
}

void free_graph_stats(GraphStats *s) {

    /* Liberta dvk (n linhas), inter_edges (C×C alocada por linha) e vetores. */

    for (int i = 0; i < s->n; i++)
        free(s->dvk[i]);

    free(s->dvk);

    for (int i = 0; i < s->num_communities; i++)
        free(s->inter_edges[i]);

    free(s->inter_edges);

    free(s->degree);
    free(s->internal_edges);
    free(s->degree_sum);
    free(s->cut_edges);
    free(s->community_size);
}