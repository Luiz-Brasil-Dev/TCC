#!/bin/bash
# Regressão bit a bit da DEC-045 (soma da integridade em ponto fixo), 2026-11-28, contra as rodadas da monografia.
cd /home/luiz_brasil/TCC
V=P1A3I4S3,P1A3I6S3
PEQ=principais,Celegans
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
DID=F12,F13,F14,F15,F16,F17,F18,F19,F20,F21
REAIS=Cora,AmazonPhoto,LastFMAsia,AmazonComputers,CoauthorCS,PubMed,CoauthorPhysics
run() { .venv/bin/python scripts/tcc.py run --variantes $V --continuar --timeout 7200 "$@"; }
cmp() { echo "== $1 x $2"; .venv/bin/python scripts/tcc.py compare $1 $2 --max 5; }
run -j 4 --rodada reg045_pequenos    --grafos $PEQ   --descricao "DEC-045 regressão: pequenos"
run -j 4 --rodada reg045_pequenos_r1 --grafos $PEQ   --optim-args=--refino --descricao "DEC-045 regressão: pequenos, --refino"
run -j 4 --rodada reg045_aneis       --grafos $ANEIS --descricao "DEC-045 regressão: anéis"
run -j 4 --rodada reg045_aneis_r1    --grafos $ANEIS --optim-args=--refino --descricao "DEC-045 regressão: anéis, --refino"
run -j 4 --rodada reg045_didaticos    --grafos $DID --descricao "DEC-045 regressão: didáticos"
run -j 4 --rodada reg045_didaticos_r1 --grafos $DID --optim-args=--refino --descricao "DEC-045 regressão: didáticos, --refino"
for r in pequenos pequenos_r1 aneis aneis_r1; do cmp esc_$r reg045_$r; done
for r in didaticos didaticos_r1; do cmp fin_$r reg045_$r; done
run -j 2 --rodada reg045_ltf_pequenos --grafos principais --optim-args=--leiden-twins-filtro --descricao "DEC-045 regressão: Leiden-twins pequenos"
cmp fin_ltf_pequenos reg045_ltf_pequenos
run -j 2 --rodada reg045_reais    --grafos $REAIS --descricao "DEC-045 regressão: reais"
run -j 2 --rodada reg045_reais_r1 --grafos $REAIS --optim-args=--refino --descricao "DEC-045 regressão: reais, --refino"
for r in reais reais_r1; do cmp esc_$r reg045_$r; done
run -j 1 --rodada reg045_lfr_escala    --grafos lfr_escala --descricao "DEC-045 regressão: LFR escala"
run -j 1 --rodada reg045_lfr_escala_r1 --grafos lfr_escala --optim-args=--refino --descricao "DEC-045 regressão: LFR escala, --refino"
for r in lfr_escala lfr_escala_r1; do cmp fin_$r reg045_$r; done
echo FIM
