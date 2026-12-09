#!/bin/bash
# Twins original (S2, densidade) com cada insularidade I1–I6: pedido do orientador, 2026-12-09 (DEC-048).
# Pipeline completo (P1, A3, Etapa 5). I2/I4/I6 nos pequenos e anéis já estão em s2i2_*, s2_* (I4 e I6);
# I6 nos reais está em s2_reais. Prioridade sobre o Leiden-twins com S2 nos reais (results/s2lt_fila.sh).
cd /home/luiz_brasil/TCC
PEQ=Karate,Football,Dolphins,Polbooks,Polblogs,LFR1,LFR2,LFR3,LFR4
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
REAIS=Cora,LastFMAsia,PubMed,AmazonPhoto,CoauthorCS,AmazonComputers,CoauthorPhysics
D=results; STOP=$D/s2ins_acordado.stop
rm -f $STOP
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w $D/fila_i45/acordado.ps1)" \
  -Parada "$(wslpath -w $STOP)" -MaxHoras 24 >> $D/s2ins_acordado.log 2>&1 &
run() { .venv/bin/python scripts/tcc.py run --continuar -j 2 --timeout 7200 --optim-args=--refino "$@"; }
echo "[$(date -Is)] início"
run --rodada s2ins_pequenos --grafos $PEQ   --variantes P1A3I1S2,P1A3I3S2,P1A3I5S2 --descricao "DEC-048: S2 com I1, I3, I5"
run --rodada s2ins_aneis    --grafos $ANEIS --variantes P1A3I1S2,P1A3I3S2,P1A3I5S2 --descricao "DEC-048: S2 com I1, I3, I5"
echo "[$(date -Is)] pequenos e anéis ok"
run --rodada s2ins_reais --grafos $REAIS --variantes P1A3I1S2,P1A3I2S2,P1A3I3S2,P1A3I4S2,P1A3I5S2 \
    --descricao "DEC-048: S2 com I1–I5 nos reais (I6 em s2_reais)"
echo "[$(date -Is)] fim"
touch $STOP
wait
