#!/bin/bash
# OgbnArxiv com a variante econômica (P1A3I6S3 sem --refino), depois de a principal e a variante base com
# --refino estourarem 16 h (rodada arxiv_final). 2026-12-02.
cd /home/luiz_brasil/TCC
D=results; STOP=$D/arxiv_eco_acordado.stop
rm -f $STOP
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w $D/fila_i45/acordado.ps1)" \
  -Parada "$(wslpath -w $STOP)" -MaxHoras 13 >> $D/arxiv_eco_acordado.log 2>&1 &
echo "[$(date -Is)] início"
.venv/bin/python scripts/tcc.py run --rodada arxiv_eco --grafos OgbnArxiv --variantes P1A3I6S3 \
  -j 1 --timeout 43200 --continuar --descricao "OgbnArxiv: variante econômica (principal sem --refino)"
echo "[$(date -Is)] fim"
touch $STOP
wait
