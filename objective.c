#include <math.h>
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

/*
 * S1: E_k (Latora–Marchiori); S2: ρ_k = 2m_k/(n_k(n_k-1)); 0 se n_k ≤ 1.
 * S3: 2m_k/vol_k − vol_k/2m (fração interna do grau menos a esperada ao acaso; 0 se vol_k = 0).
 */
static double community_integrity_k(GraphStats *s, int k) {

    int nk = s->community_size[k];
    if (s->integrity == INTEGRITY_S3) {
        long vol = s->degree_sum[k];
        if (nk <= 0 || vol <= 0 || s->m_total <= 0)
            return 0.0;
        return (2.0 * (double)s->internal_edges[k]) / (double)vol - (double)vol / (2.0 * (double)s->m_total);
    }
    if (nk <= 1)
        return 0.0;

    if (s->integrity == INTEGRITY_S2) {
        double denom = (double)nk * (double)(nk - 1);
        return (2.0 * (double)s->internal_edges[k]) / denom;
    }

    return s->community_efficiency[k];
}

/*
 * A1/A3/A4: η = t/(t+tmax); A2/A6: η = 1/|{i : t_i >= t_k}| (A6 com o tvk de triângulos próprios).
 * A5: só a parte do vértice, o_{v,k}/Σ_i o_{v,i}; o termo regional vol_k/vol(R_k) é da comunidade e
 * entra em attractivity() e community_attractivity_k() (DEC-038).
 */
double objective_engagement(const GraphStats *s, int v, int k, int num_communities) {

    /* Linha esparsa: colunas ausentes valem 0 (DEC-033). Mesmo resultado que a varredura densa. */
    const TvkRow *r = &s->tvk[v];
    double tvk_val = 0.0;
    for (int i = 0; i < r->nnz; i++) {
        if (r->comm[i] == k) {
            tvk_val = r->val[i];
            break;
        }
    }

    if (s->attractivity == ATTRACTIVITY_A5) {
        double tot = 0.0;
        for (int i = 0; i < r->nnz; i++)
            tot += r->val[i];
        return tot > 0.0 ? tvk_val / tot : 0.0;
    }

    if (s->attractivity == ATTRACTIVITY_A2 || s->attractivity == ATTRACTIVITY_A6) {
        /* Colunas ausentes (0) só contam quando t_k = 0, e então todas as K contam. */
        int n_ge = 0;
        if (tvk_val <= 0.0) {
            n_ge = num_communities;
        } else {
            for (int i = 0; i < r->nnz; i++) {
                if (r->val[i] >= tvk_val)
                    n_ge++;
            }
        }
        return n_ge > 0 ? 1.0 / (double)n_ge : 0.0;
    }

    double t_max = 0.0;
    for (int i = 0; i < r->nnz; i++) {
        if (r->comm[i] == k)
            continue;
        if (r->val[i] > t_max)
            t_max = r->val[i];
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

        sum_eta += objective_engagement(s, v, k, num_communities);
    }

    double tau_k = sum_eta / (double)nk;
    if (s->attractivity == ATTRACTIVITY_A5) {
        if (s->region_vol[k] > 0)
            tau_k -= (double)s->degree_sum[k] / (double)s->region_vol[k];
        if (tau_k < 0.0)
            tau_k = 0.0;
    }
    return tau_k;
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

    /*
     * Soma em ponto fixo (escala 2^-ETA_FIXED_BITS), como a dos engajamentos (DEC-045): cada parcela
     * n_k·σ_k é função só do conteúdo de C_k, e a soma inteira é exata e independente da ordem dos
     * rótulos. Assim σ, e portanto Ω, é função da partição, não da rotulagem (Proposição de terminação
     * da Etapa 6/refino na monografia). |Σ| ≤ n·2^40 cabe em long long para n < 8·10^6.
     */
    long long sigma_fixed = 0;

    for (int k = 0; k < num_communities; k++) {
        int nk = s->community_size[k];
        if (nk <= 0)
            continue;
        sigma_fixed += llround(ldexp((double)nk * community_integrity_k(s, k), ETA_FIXED_BITS));
    }

    return ldexp((double)sigma_fixed, -ETA_FIXED_BITS) / (double)n;
}

/*
 * τ = (1/n) Σ_v η(v, c(v)). Cada η é guardado em ponto fixo (eta_fixed, escala 2^-ETA_FIXED_BITS) e
 * eta_total é mantido incrementalmente pelos moves (DEC-031): O(1) por avaliação, soma exacta e
 * independente da ordem.
 */
static double attractivity(GraphStats *s) {

    int n = s->n;
    if (n <= 0)
        return 0.0;

    /*
     * A5: τ = (1/n) Σ_k n_k·max(0, τ̄_k − vol_k/vol(R_k)), τ̄_k = média da fração própria em C_k.
     * O truncamento em 0 mantém τ ≥ 0: com τ < 0, o produto σ·τ premiaria σ < 0 (DEC-038). O(K) por avaliação.
     */
    if (s->attractivity == ATTRACTIVITY_A5) {
        double tau = 0.0;
        for (int k = 0; k < s->num_communities; k++) {
            int nk = s->community_size[k];
            if (nk <= 0)
                continue;
            double part = ldexp((double)s->eta_comm[k], -ETA_FIXED_BITS);
            if (s->region_vol[k] > 0)
                part -= (double)nk * (double)s->degree_sum[k] / (double)s->region_vol[k];
            if (part > 0.0)
                tau += part;
        }
        return tau / (double)n;
    }
    return ldexp((double)s->eta_total, -ETA_FIXED_BITS) / (double)n;
}

void objective_metrics(GraphStats *s, Partition *p, double *out_sigma, double *out_tau) {

    double sigma = integrity(s, p);
    double tau = attractivity(s);

    if (out_sigma)
        *out_sigma = sigma;
    if (out_tau)
        *out_tau = tau;
}

double twins(GraphStats *s, Partition *p) {

    return integrity(s, p) * attractivity(s);
}
