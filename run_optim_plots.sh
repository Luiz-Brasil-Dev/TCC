#!/usr/bin/env bash
# Corre ./optim, avalia NMI (eval_nmi) face ao ground truth, e gera figuras PNG.
# Uso (a partir da raiz do repositório ou com caminhos absolutos):
#   ./run_optim_plots.sh edges.txt diretorio_saida/ [ground_truth.txt] [--debug|-d]
#
# Se omitir o 3º argumento, usa <directório_de_edges>/communities.txt quando existir.
#
# Requisitos: optim e eval_nmi (make), Python 3 com networkx, matplotlib, numpy.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OPTIM="${SCRIPT_DIR}/optim"
EVAL_NMI="${SCRIPT_DIR}/eval_nmi"
PLOT="${SCRIPT_DIR}/plot_partition.py"
PYTHON="${PYTHON:-python3}"

usage() {
    echo "Uso: $0 edges.txt diretorio_saida/ [ground_truth.txt] [--debug|-d]" >&2
    echo "  1) optim  2) eval_nmi ground_truth vs partitions.txt (se possível)  3) figuras PNG." >&2
    echo "  Por defeito corre optim sem --debug (rápido; só partitions.txt)." >&2
    echo "  Com --debug: optim verboso + Fase1/2, loops, *_debug.txt e PNGs intermédios." >&2
    echo "  Ground truth: 3º argumento posicional ou <pasta_de_edges>/communities.txt se existir." >&2
}

DEBUG=0
POSITIONAL=()
for arg in "$@"; do
    case "$arg" in
        -h|--help)
            usage
            exit 0
            ;;
        --debug|-d)
            DEBUG=1
            ;;
        *)
            POSITIONAL+=("$arg")
            ;;
    esac
done
set -- "${POSITIONAL[@]}"

if [[ $# -lt 2 || $# -gt 3 ]]; then
    usage
    exit 1
fi

EDGES="$1"
OUT_DIR="$2"
GT="${3:-}"

if [[ ! -f "$OPTIM" ]]; then
    echo "Erro: não encontrado: $OPTIM (corre 'make' na raiz do projeto)." >&2
    exit 1
fi

if [[ ! -f "$PLOT" ]]; then
    echo "Erro: não encontrado: $PLOT" >&2
    exit 1
fi

if [[ ! -f "$EDGES" ]]; then
    echo "Erro: ficheiro de arestas não encontrado: $EDGES" >&2
    exit 1
fi

if [[ -n "$GT" && ! -f "$GT" ]]; then
    echo "Erro: ground truth não encontrado: $GT" >&2
    exit 1
fi

if [[ -z "$GT" ]]; then
    _edir="$(cd "$(dirname "$EDGES")" && pwd)"
    if [[ -f "$_edir/communities.txt" ]]; then
        GT="$_edir/communities.txt"
    fi
fi

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"

OPTIM_ARGS=("$EDGES" "$OUT_DIR")
if [[ "$DEBUG" -eq 1 ]]; then
    OPTIM_ARGS+=("--debug")
    echo "==> optim ${OPTIM_ARGS[*]}"
else
    echo "==> optim $EDGES $OUT_DIR/"
fi
"$OPTIM" "${OPTIM_ARGS[@]}"

if [[ -f "$OUT_DIR/partitions.txt" && -n "$GT" && -f "$GT" ]]; then
    if [[ ! -f "$EVAL_NMI" ]]; then
        echo "Aviso: não encontrado $EVAL_NMI — corre 'make'. NMI não calculado." >&2
    else
        "$EVAL_NMI" "$GT" "$OUT_DIR/partitions.txt"
    fi
elif [[ -z "$GT" ]]; then
    echo "Aviso: sem ground truth — NMI não calculado (3º arg ou communities.txt junto de edges)." >&2
fi

# Fase1, Fase2 — não gerar Fase3/Fase4.png (ciclo: fase3_loop*/fase4_loop*; final: partitions.png).
for i in 1 2; do
    part="${OUT_DIR}/Fase${i}.txt"
    if [[ ! -f "$part" ]]; then
        continue
    fi
    "$PYTHON" "$PLOT" "$EDGES" "$part" -o "${OUT_DIR}/Fase${i}.png" --title "Fase${i}"
done

if [[ -f "$OUT_DIR/partitions.txt" ]]; then
    "$PYTHON" "$PLOT" "$EDGES" "$OUT_DIR/partitions.txt" -o "$OUT_DIR/partitions.png" --title "partitions (final)"
fi

echo "Concluído."
