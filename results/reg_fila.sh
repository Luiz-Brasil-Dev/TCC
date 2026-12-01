#!/bin/bash
# Regressão bit a bit das flags de ablação (DEC-044), flags desligadas, contra as rodadas esc_* (2026-11-27).
cd /home/luiz_brasil/TCC
V=P1A1I4S3,P1A1I6S3,P1A2I6S3,P1A3I4S3,P1A3I6S3
PEQ=principais,Celegans
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
run() { .venv/bin/python scripts/tcc.py run --variantes $V -j 4 --continuar "$@"; }
run --rodada reg044_pequenos    --grafos $PEQ   --descricao "DEC-044 regressão: pequenos"
run --rodada reg044_pequenos_r1 --grafos $PEQ   --optim-args=--refino --descricao "DEC-044 regressão: pequenos, --refino"
run --rodada reg044_aneis       --grafos $ANEIS --descricao "DEC-044 regressão: anéis"
run --rodada reg044_aneis_r1    --grafos $ANEIS --optim-args=--refino --descricao "DEC-044 regressão: anéis, --refino"
for r in pequenos pequenos_r1 aneis aneis_r1; do
  echo "== $r"; .venv/bin/python scripts/tcc.py compare esc_$r reg044_$r --max 5
done
echo FIM
