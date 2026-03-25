#include "objective.h"

double modularity(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    long m = s->m; // arestas do grafo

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


double twins(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    int n = s->n; // vértices do grafo

    double sigma = 0.0;
    double tau = 0.0;

    /* =========================================================
       Cálculo da integridade σ
       =========================================================

       D_k = soma dos graus internos da comunidade k = 2mk
       n_k = número de nós da comunidade k
    */

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k]; 

        if (nk <= 1)
            continue;

        /* grau interno total da comunidade */
        long Dk = 2 * s->internal_edges[k];

        sigma += (double)Dk / (nk - 1);
    }

    sigma /= n;


    /* =========================================================
       Cálculo da atratividade τ
       =========================================================

       d_{v,k} = número de vizinhos de v dentro da comunidade k

       H_{v,k} = conjunto de comunidades que recebem
                 pelo menos tantas arestas de v quanto C_k
    */

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];
        long Dk = 2 * s->internal_edges[k];

        if (Dk == 0)
            continue;

        double sum = 0.0;

        /* percorre todos os nós do grafo */
        for (int v = 0; v < n; v++) {

            /* ignora nós que não pertencem à comunidade k */
            if (p->community[v] != k)
                continue;

            /* número de vizinhos de v na comunidade k */
            int dvk = s->dvk[v][k];

            int Hvk = 0;

            /*
                calcula |H_{v,k}|:

                número de comunidades que recebem
                pelo menos dvk arestas de v
            */
            for (int i = 0; i < num_communities; i++) {
                if (s->dvk[v][i] >= dvk)
                    Hvk++;
            }

            if (Hvk > 0)
                sum += (double)dvk / Hvk;
        }

        /* atratividade da comunidade k */
        double tau_k = sum / Dk;

        tau += nk * tau_k;
    }

    tau /= n;

    return sigma * tau;
}

double twinsI(GraphStats *s, Partition *p) {

    int num_communities = p->num_communities;
    int n = s->n;

    double sigma = 0.0;
    double tau = 0.0;
    double distinction = 0.0;
    int distinction_count = 0;

    /* =========================================================
       Cálculo da integridade σ
       ========================================================= */

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];

        if (nk <= 1)
            continue;

        long Dk = 2 * s->internal_edges[k];

        sigma += (double)Dk / (nk - 1);
    }

    sigma /= n;


    /* =========================================================
       Cálculo da atratividade τ
       ========================================================= */

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];
        long Dk = 2 * s->internal_edges[k];

        if (Dk == 0)
            continue;

        double sum = 0.0;

        for (int v = 0; v < n; v++) {

            if (p->community[v] != k)
                continue;

            int dvk = s->dvk[v][k];

            int Hvk = 0;

            for (int i = 0; i < num_communities; i++) {
                if (s->dvk[v][i] >= dvk)
                    Hvk++;
            }

            if (Hvk > 0)
                sum += (double)dvk / Hvk;
        }

        double tau_k = sum / Dk;

        tau += nk * tau_k;
    }

    tau /= n;


    /* =========================================================
       Penalização por insularidade (distinction)
       ========================================================= */

    for (int k = 0; k < num_communities; k++) {

        int nk = s->community_size[k];
        long mk = s->internal_edges[k];

        for (int j = 0; j < num_communities; j++) {

            if (k == j)
                continue;

            int nj = s->community_size[j];
            long mkj = s->inter_edges[k][j];

            double psi;

            if (nk > nj || mkj == 0) {
                psi = 1.0;
            } else {

                psi = (double)mk / mkj - 1.0;

                if (psi < 0) psi = 0;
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


    /* =========================================================
       Twins com penalização de insularidade
       ========================================================= */

    return sigma * tau * distinction;
}