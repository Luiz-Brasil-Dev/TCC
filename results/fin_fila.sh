#!/bin/bash
# Rodadas finais da monografia (2026-11-27): casos didáticos e curva de escala LFR com a configuração
# principal (P1A3I6S3 + Etapa 6) e a variante econômica (sem Etapa 6); a variante I4 junto para comparação.
cd /home/luiz_brasil/TCC
V=P1A3I6S3,P1A3I4S3
DID=F12,F13,F14,F15,F16,F17,F18,F19,F20,F21
run() { .venv/bin/python scripts/tcc.py run --variantes $V --continuar --timeout 7200 "$@"; }
run -j 4 --rodada fin_didaticos_r1 --grafos $DID --optim-args=--refino --descricao "Casos didáticos F12–F21, --refino"
run -j 4 --rodada fin_didaticos    --grafos $DID --descricao "Casos didáticos F12–F21, sem refino"
run -j 1 --rodada fin_lfr_escala   --grafos lfr_escala --descricao "Curva de escala LFR (mu=0,1), sem refino, sequencial"
run -j 1 --rodada fin_lfr_escala_r1 --grafos lfr_escala --optim-args=--refino --descricao "Curva de escala LFR (mu=0,1), --refino, sequencial"
echo FIM
