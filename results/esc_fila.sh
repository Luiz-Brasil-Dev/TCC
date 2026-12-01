#!/bin/bash
# Fila da escolha da configuração principal (A3I6 vs A1/A2/I4), 2026-11-27. Todas as variantes com o mesmo binário.
cd /home/luiz_brasil/TCC
V=P1A1I4S3,P1A1I6S3,P1A2I6S3,P1A3I4S3,P1A3I6S3
PEQ=principais,Celegans
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
REAIS=Cora,AmazonPhoto,LastFMAsia,AmazonComputers,CoauthorCS,PubMed,CoauthorPhysics
run() { .venv/bin/python scripts/tcc.py run --variantes $V -j 2 --continuar "$@"; }
run --rodada esc_pequenos     --grafos $PEQ   --descricao "Escolha da config: pequenos, sem refino"
run --rodada esc_pequenos_r1  --grafos $PEQ   --optim-args=--refino --descricao "Escolha da config: pequenos, --refino"
run --rodada esc_aneis   --grafos $ANEIS --descricao "Escolha da config: anéis, sem refino"
run --rodada esc_aneis_r1 --grafos $ANEIS --optim-args=--refino --descricao "Escolha da config: anéis, --refino"
run --rodada esc_reais   --grafos $REAIS --descricao "Escolha da config: 7 reais, sem refino"
run --rodada esc_reais_r1 --grafos $REAIS --optim-args=--refino --descricao "Escolha da config: 7 reais, --refino"
echo FIM
