#!/usr/bin/env bash
# Comparação com o estado da arte: baselines cdlib + linhas "Twins_<variante>" do nosso método.
#   RODADA=legado_fast_S1 VARIANTES=P1A1I1S1,P1A3I2S1 ./run_sota_compare.sh
# Depois: .venv/bin/python scripts/generate_comparacao_sota_md.py --rodada "$RODADA"
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"
export RODADA="${RODADA:-legado_fast_S1}"
export VARIANTES="${VARIANTES:-P1A1I1S1,P1A3I2S1}"

if [[ ! -x "$ROOT/.venv/bin/python" ]]; then
  echo "Falta .venv — python3 -m venv .venv && .venv/bin/pip install -r requirements.txt" >&2
  exit 1
fi

make -q sim eval_nmi optim 2>/dev/null || make sim eval_nmi optim

"$ROOT/scripts/ensure_sota_extras.sh"

exec "$ROOT/.venv/bin/python" "$ROOT/scripts/run_sota_baselines.py" --rodada "$RODADA" --variantes "$VARIANTES"
