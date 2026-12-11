#!/bin/bash
# Teste final pedido pelo orientador (2026-12-09 20:13): repetir a comparação S2 × S3 incluindo o Twins
# original com I1 (melhor insularidade com S2 nos pequenos), com os grafos reais. I3–I5 nos reais abortados.
# Ordem: S2+I1 nos reais (falta AmazonComputers e CoauthorPhysics) → S2+I2 (formulação original) nos reais.
# O Leiden-twins com S2 nos reais roda em paralelo por results/s2lt_fila.sh.
cd /home/luiz_brasil/TCC
REAIS=Cora,LastFMAsia,PubMed,AmazonPhoto,CoauthorCS,AmazonComputers,CoauthorPhysics
D=results; STOP=$D/s2final_acordado.stop
rm -f $STOP
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w $D/fila_i45/acordado.ps1)" \
  -Parada "$(wslpath -w $STOP)" -MaxHoras 24 >> $D/s2final_acordado.log 2>&1 &
run() { .venv/bin/python scripts/tcc.py run --continuar -j 2 --timeout 7200 --optim-args=--refino "$@"; }
echo "[$(date -Is)] início"
run --rodada s2ins_reais --grafos $REAIS --variantes P1A3I1S2 --descricao "DEC-048: S2 + I1 nos reais (teste final)"
echo "[$(date -Is)] I1 ok"
run --rodada s2ins_reais --grafos $REAIS --variantes P1A3I2S2 --descricao "DEC-048: S2 + I2 (formulação original) nos reais"
echo "[$(date -Is)] fim"
touch $STOP
wait
