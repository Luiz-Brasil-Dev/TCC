#!/bin/bash
# OgbnArxiv com a configuração principal (P1A3I6S3) e a variante base (P1A3I4S3), ambas com --refino
# (Etapa 5 na monografia). 2026-12-01. Mantém o Windows acordado enquanto roda (results/fila_i45/acordado.ps1).
cd /home/luiz_brasil/TCC
D=results; STOP=$D/arxiv_acordado.stop
rm -f $STOP
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w $D/fila_i45/acordado.ps1)" \
  -Parada "$(wslpath -w $STOP)" -MaxHoras 16 >> $D/arxiv_acordado.log 2>&1 &
echo "[$(date -Is)] início"
.venv/bin/python scripts/tcc.py run --rodada arxiv_final --grafos OgbnArxiv \
  --variantes P1A3I6S3,P1A3I4S3 --optim-args=--refino -j 2 --timeout 57600 --continuar \
  --descricao "OgbnArxiv: principal e variante base com --refino (monografia)"
echo "[$(date -Is)] fim"
touch $STOP
wait
