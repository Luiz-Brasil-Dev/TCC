#include "objective.h"

double modularity(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    long m = s->m; // arestas do grafo

    if (m <= 0)
        return 0.0;

    double Q = 0.0;

    for (int c = 0; c < num_communities; c++) {

        // fração de arestas internas da comunidade - mk/m
        double lc = (double)s->internal_edges[c] / m;

        // fração do grau total da comunidade - dk/2m
        double dc = (double)s->degree_sum[c] / (2.0 * m);

        Q += lc - dc * dc;
    }

    return Q;
}

static double integrity(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    int n = s->n;

    double sigma = 0.0;

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];

        if (nk <= 1)
            continue;

        long Dk = 2 * s->internal_edges[k];

        sigma += (double)Dk / (nk - 1);
    }

    {
        int denom = s->n_labeled > 0 ? s->n_labeled : n;
        if (denom > 0)
            sigma /= denom;
        else
            return 0.0;
    }

    return sigma;
}

static double attractivity(GraphStats *s, Partition *p) {

    const double eps = 1e-12;
    int num_communities = p->num_communities;
    int n = s->n;

    double tau = 0.0;

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];
        double Tk = 0.0;

        for (int v = 0; v < n; v++) {
            if (p->community[v] < 0)
                continue;
            if (p->community[v] != k)
                continue;
            Tk += s->tvk[v][k];
        }

        double sum = 0.0;

        if (Tk > 1e-15) {

            for (int v = 0; v < n; v++) {

                if (p->community[v] < 0)
                    continue;
                if (p->community[v] != k)
                    continue;

                double tvk_val = s->tvk[v][k];
                double sum_H = 0.0;

                for (int i = 0; i < num_communities; i++) {
                    if (s->tvk[v][i] >= tvk_val - eps)
                        sum_H += s->tvk[v][i];
                }

                if (sum_H > 1e-15) {
                    double eta = tvk_val / sum_H;
                    sum += eta * tvk_val;
                }
            }
        }

        double tau_k = (Tk > 1e-15) ? sum / Tk : 0.0;

        tau += nk * tau_k;
    }

    {
        int denom = n;
        if (denom > 0)
            tau /= denom;
        else
            return 0.0;
    }

    return tau;
}

static double insularity(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;

    double distinction = 0.0;
    int distinction_count = 0;

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];
        long tin_k = s->internal_triangles[k];

        for (int j = 0; j < num_communities; j++) {

            if (k == j)
                continue;

            int nj = s->community_size[j];
            long mkj = s->inter_edges[k][j];
            long ex_kj = s->cross_triangle_cut_edges[k][j];

            double psi;

            if (nk > nj || mkj == 0) {
                psi = 1.0;
            } else if (tin_k <= ex_kj) {
                psi = 0.0;
            } else if (ex_kj <= 0) {
                psi = 1.0;
            } else {

                psi = (double)tin_k / (double)ex_kj - 1.0;

                if (psi > 1) psi = 1;
            }

            distinction += psi;
            distinction_count++;
        }
    }

    if (distinction_count > 0)
        distinction /= distinction_count;
    else
        distinction = 1.0;

    return distinction;
}

void objective_metrics(GraphStats *s, Partition *p, double *out_sigma, double *out_tau, double *out_insularity) {

    double sigma = integrity(s, p);
    double tau = attractivity(s, p);
    double ins = insularity(s, p);

    if (out_sigma)
        *out_sigma = sigma;
    if (out_tau)
        *out_tau = tau;
    if (out_insularity)
        *out_insularity = ins;
}

double twins(GraphStats *s, Partition *p) {

    double sigma = integrity(s, p);
    double tau = attractivity(s, p);

    return sigma * tau;
}

double triplete(GraphStats *s, Partition *p) {

    double sigma = integrity(s, p);
    double tau = attractivity(s, p);
    double distinction = insularity(s, p);

    return sigma * tau * distinction;
}
