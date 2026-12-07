#!/bin/bash
# Estudo do chute inicial (DEC-047), 2026-12-07.
# Otimizador {Leiden-Q, Leiden-Ω, nosso pipeline} × início {vértices isolados, chute (fecho triangular)},
# mais o chute sozinho. Configuração do Ω: A3, S3 (a I só entra no nosso pipeline e no filtro).
cd /home/luiz_brasil/TCC
PEQ=Karate,Football,Dolphins,Polbooks,Polblogs,LFR1,LFR2,LFR3,LFR4
ANEIS=AnelST-A1,AnelST-A2,AnelST-A3,AnelST-E1,AnelST-E2,AnelST-E3,AnelST-E5,AnelST-G-A2,AnelST-G-E6,F1,F1b,F1d,F2
REAIS=Cora,AmazonPhoto,LastFMAsia,AmazonComputers,CoauthorCS,PubMed,CoauthorPhysics
run() { .venv/bin/python scripts/tcc.py run --continuar --timeout 7200 "$@"; }
echo "[$(date -Is)] início"
# 1. O chute sozinho (a Etapa 1 não usa A, I nem S; a variante só nomeia a pasta).
for G in pequenos:$PEQ aneis:$ANEIS reais:$REAIS; do
  run --rodada chute_${G%%:*} --grafos ${G#*:} --variantes P1A3I6S3 -j 4 --optim-args=--so-chute \
      --descricao "DEC-047: só o chute (Etapa 1 + 2-core)"
done
# 2. Leiden com modularidade: isolados × chute, 10 sementes.
for G in pequenos:$PEQ aneis:$ANEIS reais:$REAIS; do
  .venv/bin/python -I scripts/run_sota_baselines.py --chute chute_${G%%:*}:P1A3I6S3 --grafos ${G#*:} \
      --csv experiments/chute_leiden_q_${G%%:*}.csv
done
# 3. Leiden com Ω (sem filtro): isolados (P2) × chute (P1). Nos reais, o braço do chute reaproveita
#    p4_lt_reais (8 h; sem filtro a I não entra), e aqui roda só o dos isolados.
run --rodada chute_lt_pequenos --grafos $PEQ   --variantes P1A3I6S3,P2A3I6S3 -j 4 --optim-args=--leiden-twins \
    --descricao "DEC-047: Leiden-twins sem filtro, chute × isolados"
run --rodada chute_lt_aneis    --grafos $ANEIS --variantes P1A3I6S3,P2A3I6S3 -j 4 --optim-args=--leiden-twins \
    --descricao "DEC-047: Leiden-twins sem filtro, chute × isolados"
run --rodada chute_lt_reais    --grafos $REAIS --variantes P2A3I6S3 -j 2 --optim-args=--leiden-twins \
    --descricao "DEC-047: Leiden-twins sem filtro, isolados"
# 4. Nosso pipeline a partir de isolados (P2), principal e variante base, com a Etapa 5 (--refino).
#    Nos reais a P2 exige matrizes K×K com K ≈ n (inviável em memória no CoauthorPhysics; p3).
run --rodada chute_p2_pequenos --grafos $PEQ   --variantes P2A3I6S3,P2A3I4S3 -j 4 --optim-args=--refino \
    --descricao "DEC-047: pipeline a partir de isolados"
run --rodada chute_p2_aneis    --grafos $ANEIS --variantes P2A3I6S3,P2A3I4S3 -j 4 --optim-args=--refino \
    --descricao "DEC-047: pipeline a partir de isolados"
echo "[$(date -Is)] fim"
