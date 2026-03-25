#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int u;
    int v;
} Edge;

int main(int argc, char *argv[]) {

    if (argc != 3) {
        printf("Uso: %s edges.txt edges.bin\n", argv[0]);
        return 1;
    }

    FILE *fin = fopen(argv[1], "r");
    if (!fin) {
        printf("Erro ao abrir arquivo de entrada\n");
        return 1;
    }

    FILE *fout = fopen(argv[2], "wb");
    if (!fout) {
        printf("Erro ao criar arquivo binario\n");
        return 1;
    }

    Edge e;
    long count = 0;

    while (fscanf(fin, "%d %d", &e.u, &e.v) == 2) {
        fwrite(&e, sizeof(Edge), 1, fout);
        count++;
    }

    fclose(fin);
    fclose(fout);

    printf("Conversao concluida\n");
    printf("Arestas: %ld\n", count);

    return 0;
}