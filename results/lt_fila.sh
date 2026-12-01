#!/bin/bash
# Leiden-twins com filtro (I4 e I6) nos 10 pequenos da monografia, binário atual (2026-11-27).
# Nos 8 grafos em comum com p4_ltf_base, serve de regressão (tcc.py compare).
cd /home/luiz_brasil/TCC
.venv/bin/python scripts/tcc.py run --rodada fin_ltf_pequenos --grafos principais --variantes P1A3I4S3,P1A3I6S3 \
  --optim-args=--leiden-twins-filtro -j 2 --continuar --timeout 7200 --descricao "Leiden-twins + filtro, 10 pequenos"
.venv/bin/python scripts/tcc.py compare p4_ltf_base fin_ltf_pequenos --max 5
echo FIM
