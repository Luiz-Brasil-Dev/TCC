#!/bin/bash
# Integridade original (S2, densidade) × S3: pedido do orientador, 2026-12-09 (DEC-048).
# Roda em paralelo com a rodada s2_reais (pipeline principal com S2 nos reais), nos 2 núcleos livres.
# A. Pequenos e anéis: formulação original completa (S2 + I2 = ψ do rascunho) e Leiden-twins com S2.
# B. Reais: Leiden-twins com S2 (filtro I4, o análogo do 0,525 com S3), sem filtro, e S2 + I2.
cd /home/luiz_brasil/TCC
PEQ=Karate,Football,Dolphins,Polbooks,Polblogs,LFR1,LFR2,LFR3,LFR4
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
REAIS=Cora,LastFMAsia,PubMed,CoauthorCS,AmazonPhoto,AmazonComputers,CoauthorPhysics
D=results; STOP=$D/s2_acordado.stop
rm -f $STOP
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w $D/fila_i45/acordado.ps1)" \
  -Parada "$(wslpath -w $STOP)" -MaxHoras 20 >> $D/s2_acordado.log 2>&1 &
run() { .venv/bin/python scripts/tcc.py run --continuar -j 2 "$@"; }
echo "[$(date -Is)] início"
# A1. Formulação original completa: S2 + I2, com a Etapa 5.
for G in pequenos:$PEQ aneis:$ANEIS; do
  run --timeout 7200 --rodada s2i2_${G%%:*} --grafos ${G#*:} --variantes P1A3I2S2 --optim-args=--refino \
      --descricao "DEC-048: formulação original (S2 + I2) com Etapa 5"
done
# A2. Leiden-twins com S2: sem filtro; e com filtro I4/I6 (S2 e, nos anéis, S3 com o binário atual).
for G in pequenos:$PEQ aneis:$ANEIS; do
  run --timeout 7200 --rodada s2_lt_${G%%:*} --grafos ${G#*:} --variantes P1A3I6S2 --optim-args=--leiden-twins \
      --descricao "DEC-048: Leiden-twins S2 sem filtro"
  run --timeout 7200 --rodada s2_ltf_${G%%:*} --grafos ${G#*:} --variantes P1A3I4S2,P1A3I6S2 --optim-args=--leiden-twins-filtro \
      --descricao "DEC-048: Leiden-twins S2 com filtro"
done
run --timeout 7200 --rodada s3_ltf_aneis --grafos $ANEIS --variantes P1A3I4S3,P1A3I6S3 --optim-args=--leiden-twins-filtro \
    --descricao "DEC-048: Leiden-twins S3 com filtro nos anéis (binário atual)"
echo "[$(date -Is)] fase A ok"
# B. Reais (limite de 4 h por grafo, como em p4_lt_reais).
run --timeout 14400 --rodada s2_ltf_reais --grafos $REAIS --variantes P1A3I4S2 --optim-args=--leiden-twins-filtro \
    --descricao "DEC-048: Leiden-twins S2 + filtro I4 nos reais"
run --timeout 7200 --rodada s2i2_reais --grafos $REAIS --variantes P1A3I2S2 --optim-args=--refino \
    --descricao "DEC-048: formulação original (S2 + I2) nos reais"
run --timeout 14400 --rodada s2_lt_reais --grafos $REAIS --variantes P1A3I6S2 --optim-args=--leiden-twins \
    --descricao "DEC-048: Leiden-twins S2 sem filtro nos reais"
echo "[$(date -Is)] fim"
touch $STOP
wait
