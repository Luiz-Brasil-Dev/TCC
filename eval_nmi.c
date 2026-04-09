#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    if (x < y)
        return -1;
    if (x > y)
        return 1;
    return 0;
}

static int *load_labels(const char *path, int *out_n) {

    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "Erro: não foi possível abrir \"%s\"\n", path);
        exit(1);
    }

    int cap = 1024;
    int *buf = malloc((size_t)cap * sizeof(int));
    int n = 0;
    int c;

    while (fscanf(f, "%d", &c) == 1) {
        if (n >= cap) {
            cap *= 2;
            buf = realloc(buf, (size_t)cap * sizeof(int));
        }
        buf[n++] = c;
    }

    fclose(f);

    if (n == 0) {
        fprintf(stderr, "Erro: ficheiro vazio ou sem inteiros: \"%s\"\n", path);
        free(buf);
        exit(1);
    }

    *out_n = n;
    return buf;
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
                "  Cada ficheiro: uma linha por vértice i com o inteiro da comunidade.\n"
                "  NMI = 2 * I(X;Y) / (H(X) + H(Y))  (normalização pela média das entropias).\n",
                argv[0]);
        return 1;
    }

    int n_gt, n_pr;
    int *gt_raw = load_labels(argv[1], &n_gt);
    int *pr_raw = load_labels(argv[2], &n_pr);

    if (n_gt != n_pr) {
        fprintf(stderr,
                "Erro: número de vértices difere (ground truth: %d, partição: %d).\n",
                n_gt, n_pr);
        free(gt_raw);
        free(pr_raw);
        return 1;
    }

    int n = n_gt;

    int *gt = NULL;
    int *pr = NULL;
    int K = relabel_compact(gt_raw, n, &gt);
    int L = relabel_compact(pr_raw, n, &pr);
    free(gt_raw);
    free(pr_raw);

    long **C = malloc((size_t)K * sizeof(long *));
    for (int k = 0; k < K; k++) {
        C[k] = calloc((size_t)L, sizeof(long));
    }

    for (int i = 0; i < n; i++)
        C[gt[i]][pr[i]]++;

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
