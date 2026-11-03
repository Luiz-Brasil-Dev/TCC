#!/usr/bin/env bash
# Pré-requisitos da comparação SOTA:
#   1) gera LFR3 (μ=0.3) e LFR4 (μ=0.5) em Tests/ se faltarem;
#   2) completa, na rodada usada pelas tabelas, as partições do nosso método que faltarem
#      (scripts/tcc.py run --continuar: só executa o que não existe).
# Variáveis: RODADA (default legado_fast_S1), VARIANTES (default P1A1I1S1,P1A3I2S1).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
PY="${ROOT}/.venv/bin/python"
[[ -x "$PY" ]] || PY=python3
RODADA="${RODADA:-legado_fast_S1}"
VARIANTES="${VARIANTES:-P1A1I1S1,P1A3I2S1}"

gen_lfr() {
  local dir=$1 mu=$2
  if [[ -f "Tests/${dir}/edges.txt" && -f "Tests/${dir}/communities.txt" ]]; then
    return 0
  fi
  mkdir -p "Tests/${dir}"
  "$PY" generate_lfr.py -n 100 --mu "$mu" --seed 7 \
    --edges "Tests/${dir}/edges.txt" \
    --ground-truth "Tests/${dir}/communities.txt"
}

gen_lfr LFR3 0.3
gen_lfr LFR4 0.5

make -q optim sim eval_nmi 2>/dev/null || make optim sim eval_nmi

continuar=()
[[ -f "results/${RODADA}/manifest.json" ]] && continuar=(--continuar)
"$PY" scripts/tcc.py run --rodada "$RODADA" --grafos principais --variantes "$VARIANTES" "${continuar[@]}"
