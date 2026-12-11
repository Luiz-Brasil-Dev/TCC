#!/bin/bash
# DEC-050 (2026-12-10): experimentos pedidos na revisão da monografia.
set -u
cd "$(dirname "$0")/.."
T=scripts/tcc.py
PY=.venv/bin/python
PERM=$(for g in Karate Dolphins Polbooks Football LFR1 LFR2 LFR3 LFR4 Polblogs; do for i in $(seq 1 10); do printf "%s-p%d," $g $i; done; done | sed 's/,$//')
python3 $T run --rodada eq050_lfr_mu --grafos lfr_mu --variantes P1A3I6S3,P1A3I4S3 -j 2 --optim-args=--refino --descricao "DEC-050: curva AMI x mu (n=1000, 5 realizações), principal e variante base"
python3 $T run --rodada eq050_lfr_mu_eco --grafos lfr_mu --variantes P1A3I6S3 -j 2 --descricao "DEC-050: curva AMI x mu, variante econômica"
python3 $T run --rodada eq050_aneis_t --grafos aneis_t --variantes P1A3I6S3,P1A3I4S3 -j 2 --optim-args=--refino --descricao "DEC-050: anéis com pontes triangulares"
python3 $T run --rodada eq050_perm --grafos "$PERM" --variantes P1A3I6S3 -j 2 --optim-args=--refino --descricao "DEC-050: sensibilidade à numeração (10 permutações por grafo)"
$PY scripts/run_sota_baselines.py --multisementes Louvain,Leiden_Q,Infomap,LabelPropagation,Walktrap,GreedyModularity --grafos lfr_mu --csv experiments/ms_lfr_mu.csv
$PY scripts/run_sota_baselines.py --multisementes Louvain,Leiden_Q,Infomap,LabelPropagation,Walktrap,GreedyModularity --grafos aneis_t --csv experiments/ms_aneis_t.csv
$PY scripts/run_sota_baselines.py --multisementes Infomap,LabelPropagation --grafos Karate,Dolphins,Polbooks,Football,LFR1,LFR2,LFR3,LFR4,Polblogs,aneis_st,F1,F1b,F1d,F2 --csv experiments/ms_pequenos_aneis.csv
$PY scripts/run_sota_baselines.py --multisementes Louvain,Leiden_Q,Infomap,LabelPropagation --grafos Cora,LastFMAsia,PubMed,CoauthorCS,AmazonPhoto,CoauthorPhysics,AmazonComputers --csv experiments/ms_reais.csv
echo FIM
