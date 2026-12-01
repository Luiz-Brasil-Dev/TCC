#!/bin/bash
# Ablações do modelo (DEC-044) sobre a configuração principal P1A3I6S3 + Etapa 6, 2026-11-27.
# Referências já rodadas com o mesmo binário (regressão reg044_*): esc_*_r1 (completo) e esc_* (sem refino).
cd /home/luiz_brasil/TCC
V=P1A3I6S3
PEQ=principais,Celegans
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
REAIS=Cora,AmazonPhoto,LastFMAsia,AmazonComputers,CoauthorCS,PubMed,CoauthorPhysics
FLAGS="sem-integridade sem-atratividade sem-2core sem-insularidade"
run() { .venv/bin/python scripts/tcc.py run --variantes $V --continuar --timeout 7200 "$@"; }
for f in $FLAGS; do
  n=${f//-/_}
  run -j 4 --rodada abl_${n}_pequenos --grafos $PEQ   --optim-args="--refino --$f" --descricao "Ablação $f: pequenos"
  run -j 4 --rodada abl_${n}_aneis    --grafos $ANEIS --optim-args="--refino --$f" --descricao "Ablação $f: anéis"
done
for f in $FLAGS; do
  n=${f//-/_}
  run -j 2 --rodada abl_${n}_reais    --grafos $REAIS --optim-args="--refino --$f" --descricao "Ablação $f: 7 reais"
done
echo FIM
