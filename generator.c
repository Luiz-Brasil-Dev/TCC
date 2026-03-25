#include <stdio.h>
#include <stdlib.h>

#define NUM_CLIQUES 24
#define SMALL_SIZE 5
#define BIG_CLIQUE_IDX 2
#define BIG_SIZE 2000

int main(int argc, char *argv[]) {

    (void)argc;
    (void)argv;

    /* Tamanho de cada clique: índice 2 tem 2000 nós, os outros 5. */
    int sizes[NUM_CLIQUES];
    for (int c = 0; c < NUM_CLIQUES; c++)
        sizes[c] = (c == BIG_CLIQUE_IDX) ? BIG_SIZE : SMALL_SIZE;

    /* base[c] = índice do primeiro vértice da clique c */
    int base[NUM_CLIQUES];
    base[0] = 0;
    for (int c = 1; c < NUM_CLIQUES; c++)
        base[c] = base[c - 1] + sizes[c - 1];

    int total_vertices = base[NUM_CLIQUES - 1] + sizes[NUM_CLIQUES - 1];

    FILE *edges = fopen("edges.txt", "w");
    FILE *comm = fopen("communities.txt", "w");

    if (!edges || !comm) {
        printf("Error creating output files\n");
        return 1;
    }

    /* ---------- comunidades: um inteiro por vértice (índice da clique, 0 a 23) ---------- */

    for (int c = 0; c < NUM_CLIQUES; c++) {
        for (int i = 0; i < sizes[c]; i++)
            fprintf(comm, "%d\n", c);
    }

    /* ---------- arestas dentro de cada clique (grafo completo) ---------- */

    for (int c = 0; c < NUM_CLIQUES; c++) {
        int n = sizes[c];
        int b = base[c];
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++)
                fprintf(edges, "%d %d\n", b + i, b + j);
        }
    }

    /* ---------- ligações do anel: última vértice da clique c → primeira da clique (c+1) % 24 ---------- */

    for (int c = 0; c < NUM_CLIQUES; c++) {
        int last = base[c] + sizes[c] - 1;
        int next_c = (c + 1) % NUM_CLIQUES;
        int first_next = base[next_c];
        fprintf(edges, "%d %d\n", last, first_next);
    }

    fclose(edges);
    fclose(comm);

    printf("Graph generated (ring of cliques)\n");
    printf("Vertices: %d\n", total_vertices);
    printf("Cliques: %d (clique %d has %d nodes, others have %d)\n",
           NUM_CLIQUES, BIG_CLIQUE_IDX, BIG_SIZE, SMALL_SIZE);

    return 0;
}
