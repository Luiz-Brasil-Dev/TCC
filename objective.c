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

/* Integridade da comunidade k: 2·E_in[k] / (n_k − 1); 0 se n_k ≤ 1. */
static double community_integrity_k(GraphStats *s, int k) {

    int nk = s->community_size[k];

    if (nk <= 1)
        return 0.0;

    long Dk = 2 * s->internal_edges[k];
    return (double)Dk / (nk - 1);
}

/* Atratividade τ_k: média do engajamento η_{v,k} = t_{v,k} / Σ_i t_{v,i}. */
static double community_attractivity_k(GraphStats *s, Partition *p, int k) {

    int num_communities = p->num_communities;
    int n = s->n;
    int nk = s->community_size[k];

    if (nk <= 0)
        return 0.0;

    double sum_eta = 0.0;

    for (int v = 0; v < n; v++) {

        if (p->community[v] < 0)
            continue;
        if (p->community[v] != k)
            continue;

        double tvk_val = s->tvk[v][k];
        double sum_all = 0.0;

        for (int i = 0; i < num_communities; i++)
            sum_all += s->tvk[v][i];

        if (sum_all > 1e-15)
            sum_eta += tvk_val / sum_all;
    }

    return sum_eta / (double)nk;
}

void community_integrity_attractivity(GraphStats *s, Partition *p, double *out_sigma_k, double *out_tau_k) {

    int num_communities = p->num_communities;

    for (int k = 0; k < num_communities; k++) {
        if (out_sigma_k)
            out_sigma_k[k] = community_integrity_k(s, k);
        if (out_tau_k)
            out_tau_k[k] = community_attractivity_k(s, p, k);
    }
}

static double integrity(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    int n = s->n;

    double sigma = 0.0;

    for (int k = 0; k < num_communities; k++)
        sigma += community_integrity_k(s, k);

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

    int num_communities = p->num_communities;
    int n = s->n;

    double tau = 0.0;

    for (int k = 0; k < num_communities; k++) {
        int nk = s->community_size[k];
        tau += nk * community_attractivity_k(s, p, k);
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

void objective_metrics(GraphStats *s, Partition *p, double *out_sigma, double *out_tau) {

    double sigma = integrity(s, p);
    double tau = attractivity(s, p);

    if (out_sigma)
        *out_sigma = sigma;
    if (out_tau)
        *out_tau = tau;
}

double twins(GraphStats *s, Partition *p) {

    double sigma = integrity(s, p);
    double tau = attractivity(s, p);

    return sigma * tau;
}
