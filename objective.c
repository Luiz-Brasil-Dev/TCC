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

/* S1: E_k (Latora–Marchiori); S2: ρ_k = 2m_k/(n_k(n_k-1)); 0 se n_k ≤ 1. */
static double community_integrity_k(GraphStats *s, int k) {

    int nk = s->community_size[k];
    if (nk <= 1)
        return 0.0;

    if (s->integrity == INTEGRITY_S2) {
        double denom = (double)nk * (double)(nk - 1);
        return (2.0 * (double)s->internal_edges[k]) / denom;
    }

    return s->community_efficiency[k];
}

/* A1/A3: η = t/(t+tmax); A2: η = 1/|{i : t_i >= t_k}|. */
static double engagement_eta(GraphStats *s, int v, int k, int num_communities) {

    double tvk_val = s->tvk[v][k];

    if (s->attractivity == ATTRACTIVITY_A2) {
        int n_ge = 0;
        for (int i = 0; i < num_communities; i++) {
            if (s->tvk[v][i] >= tvk_val)
                n_ge++;
        }
        return n_ge > 0 ? 1.0 / (double)n_ge : 0.0;
    }

    double t_max = 0.0;
    for (int i = 0; i < num_communities; i++) {
        if (i == k)
            continue;
        if (s->tvk[v][i] > t_max)
            t_max = s->tvk[v][i];
    }

    if (tvk_val + t_max > 1e-15)
        return tvk_val / (tvk_val + t_max);
    return 0.0;
}

static double community_attractivity_k(GraphStats *s, Partition *p, int k) {

    int num_communities = p->num_communities;
    int n = s->n;
    int nk = s->community_size[k];

    if (nk <= 0)
        return 0.0;

    double sum_eta = 0.0;

    for (int v = 0; v < n; v++) {

        if (p->community[v] != k)
            continue;

        sum_eta += engagement_eta(s, v, k, num_communities);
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

    if (n <= 0)
        return 0.0;

    double sigma = 0.0;

    for (int k = 0; k < num_communities; k++) {
        int nk = s->community_size[k];
        sigma += nk * community_integrity_k(s, k);
    }

    return sigma / (double)n;
}

static double attractivity(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    int n = s->n;

    double tau = 0.0;

    if (n <= 0)
        return 0.0;

    for (int k = 0; k < num_communities; k++) {
        int nk = s->community_size[k];
        tau += nk * community_attractivity_k(s, p, k);
    }

    return tau / n;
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

    return integrity(s, p) * attractivity(s, p);
}
