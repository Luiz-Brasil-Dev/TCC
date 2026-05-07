#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "reader.h"

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (x < y)
        return -1;
    if (x > y)
        return 1;
    return 0;
}

/* Reetiqueta 0 .. K-1 preservando a partição. */
static int relabel_compact(const int *a, int n, int **out) {

    int *copy = malloc((size_t)n * sizeof(int));
    memcpy(copy, a, (size_t)n * sizeof(int));
    qsort(copy, (size_t)n, sizeof(int), cmp_int);

    int nuniq = 0;
    for (int i = 0; i < n; i++) {
        if (i == 0 || copy[i] != copy[i - 1])
            nuniq++;
    }

    int *uniq = malloc((size_t)nuniq * sizeof(int));
    int u = 0;
    for (int i = 0; i < n; i++) {
        if (i == 0 || copy[i] != copy[i - 1])
            uniq[u++] = copy[i];
    }
    free(copy);

    int *mapped = malloc((size_t)n * sizeof(int));
    for (int i = 0; i < n; i++) {
        int lo = 0, hi = nuniq - 1;
        int found = -1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            if (uniq[mid] == a[i]) {
                found = mid;
                break;
            }
            if (uniq[mid] < a[i])
                lo = mid + 1;
            else
                hi = mid - 1;
        }
        if (found < 0) {
            fprintf(stderr, "Erro interno: etiqueta não encontrada na compressão.\n");
            exit(1);
        }
        mapped[i] = found;
    }
    free(uniq);
    *out = mapped;
    return nuniq;
}

int main(int argc, char *argv[]) {

    if (argc != 3) {
        fprintf(stderr,
                "Uso: %s <ground_truth.txt> <particao.txt>\n"
                "  Cada ficheiro: uma linha por vértice no formato \"índice_denso comunidade\" "
                "(vértices 0..n-1, cada um uma vez).\n"
                "  NMI = 2 * I(X;Y) / (H(X) + H(Y))  (normalização pela média das entropias).\n",
                argv[0]);
        return 1;
    }

    Partition gt_p = load_partition(argv[1]);
    Partition pr_p = load_partition(argv[2]);

    if (gt_p.n != pr_p.n) {
        fprintf(stderr,
                "Erro: número de vértices difere (ground truth: %d, partição: %d).\n",
                gt_p.n, pr_p.n);
        free_partition(&gt_p);
        free_partition(&pr_p);
        return 1;
    }

    int n = gt_p.n;

    int *gt = NULL;
    int *pr = NULL;
    int K = relabel_compact(gt_p.community, n, &gt);
    int L = relabel_compact(pr_p.community, n, &pr);
    free_partition(&gt_p);
    free_partition(&pr_p);

    long **C = malloc((size_t)K * sizeof(long *));
    for (int k = 0; k < K; k++) {
        C[k] = calloc((size_t)L, sizeof(long));
    }

    for (int v = 0; v < n; v++)
        C[gt[v]][pr[v]]++;

    free(gt);
    free(pr);

    const double N = (double)n;
    double mi = 0.0;
    double hx = 0.0;
    double hy = 0.0;

    double *px = calloc((size_t)K, sizeof(double));
    double *py = calloc((size_t)L, sizeof(double));

    for (int k = 0; k < K; k++) {
        for (int l = 0; l < L; l++) {
            px[k] += (double)C[k][l];
            py[l] += (double)C[k][l];
        }
    }

    for (int k = 0; k < K; k++)
        px[k] /= N;
    for (int l = 0; l < L; l++)
        py[l] /= N;

    for (int k = 0; k < K; k++) {
        if (px[k] > 0.0)
            hx -= px[k] * log(px[k]);
    }
    for (int l = 0; l < L; l++) {
        if (py[l] > 0.0)
            hy -= py[l] * log(py[l]);
    }

    for (int k = 0; k < K; k++) {
        for (int l = 0; l < L; l++) {
            double pkl = (double)C[k][l] / N;
            if (pkl <= 0.0)
                continue;
            double denom = px[k] * py[l];
            if (denom <= 0.0)
                continue;
            mi += pkl * log(pkl / denom);
        }
    }

    for (int k = 0; k < K; k++)
        free(C[k]);
    free(C);
    free(px);
    free(py);

    double nmi;
    const double eps = 1e-15;

    if (hx + hy < eps) {
        /* Ambas constantes: convenção NMI = 1 (ausência de estrutura a comparar). */
        nmi = 1.0;
    } else {
        nmi = 2.0 * mi / (hx + hy);
    }

    printf("NMI: %.8f\n", nmi);

    return 0;
}
