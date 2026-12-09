#!/bin/bash
# Leiden-twins com S2 nos reais (DEC-048). Espera a rodada s2_reais liberar os 2 núcleos.
cd /home/luiz_brasil/TCC
REAIS=Cora,LastFMAsia,PubMed,CoauthorCS,AmazonPhoto,AmazonComputers,CoauthorPhysics
while pgrep -f "rodada s2_reais " >/dev/null; do sleep 60; done
run() { .venv/bin/python scripts/tcc.py run --continuar -j 2 --timeout 14400 "$@"; }
echo "[$(date -Is)] início"
run --rodada s2_ltf_reais --grafos $REAIS --variantes P1A3I4S2 --optim-args=--leiden-twins-filtro \
    --descricao "DEC-048: Leiden-twins S2 + filtro I4 nos reais"
run --rodada s2_lt_reais --grafos $REAIS --variantes P1A3I6S2 --optim-args=--leiden-twins \
    --descricao "DEC-048: Leiden-twins S2 sem filtro nos reais"
echo "[$(date -Is)] fim"
