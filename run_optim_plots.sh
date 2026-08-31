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
export MPLBACKEND=Agg

plot_partition_file() {
    local part="$1"
    local png="$2"
    local title="$3"
    if [[ ! -f "$part" ]]; then
        return 1
    fi
    if ! "$PYTHON" "$PLOT" "$EDGES_ABS" "$part" -o "$png" --title "$title"; then
        echo "Erro: plot falhou — $part -> $png" >&2
        return 1
    fi
    echo "  PNG: $png"
    return 0
}

usage() {
    echo "Uso: $0 edges.txt diretorio_saida/ [ground_truth.txt] [--debug|-d] [--A1|--A2|--A3] [--I1|--I2|--I3]" >&2
    echo "  1) optim  2) eval_nmi ground_truth vs partitions.txt (se possível)  3) figuras PNG." >&2
    echo "  Por defeito corre optim sem --debug (rápido; só partitions.txt)." >&2
    echo "  Com --debug: optim verboso + Fase1/2, loops, *_debug.txt e PNGs intermédios." >&2
    echo "  Variantes: --A1|--A2|--A3 (default A1) e --I1|--I2|--I3 (default I1)." >&2
    echo "  Ground truth: 3º argumento posicional ou <pasta_de_edges>/communities.txt se existir." >&2
}

DEBUG=0
VARIANT_FLAGS=()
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
        --A1|--A2|--A3|--I1|--I2|--I3)
            VARIANT_FLAGS+=("$arg")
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
EDGES_ABS="$(cd "$(dirname "$EDGES")" && pwd)/$(basename "$EDGES")"

OPTIM_ARGS=("$EDGES" "$OUT_DIR")
OPTIM_ARGS+=("${VARIANT_FLAGS[@]}")
if [[ "$DEBUG" -eq 1 ]]; then
    OPTIM_ARGS+=("--debug")
    echo "==> optim ${OPTIM_ARGS[*]}"
else
    echo "==> optim ${OPTIM_ARGS[*]}"
fi
"$OPTIM" "${OPTIM_ARGS[@]}"

echo "==> figuras PNG"
PLOT_COUNT=0

# Fase1, Fase2 — checkpoints fase3_loop / fase4_loop — partitions (final).
for i in 1 2; do
    part="${OUT_DIR}/Fase${i}.txt"
    if [[ ! -f "$part" ]]; then
        echo "  (omitido Fase${i}.png — ${part} inexistente; use --debug no optim)" >&2
        continue
    fi
    if plot_partition_file "$part" "${OUT_DIR}/Fase${i}.png" "Fase${i}"; then
        PLOT_COUNT=$((PLOT_COUNT + 1))
    fi
done

shopt -s nullglob
for part in "$OUT_DIR"/fase3_loop*.txt "$OUT_DIR"/fase4_loop*.txt; do
    base="$(basename "$part" .txt)"
    if plot_partition_file "$part" "${OUT_DIR}/${base}.png" "$base"; then
        PLOT_COUNT=$((PLOT_COUNT + 1))
    fi
done
shopt -u nullglob

if [[ -f "$OUT_DIR/partitions.txt" ]]; then
    if plot_partition_file "$OUT_DIR/partitions.txt" "$OUT_DIR/partitions.png" "partitions (final)"; then
        PLOT_COUNT=$((PLOT_COUNT + 1))
    fi
else
    echo "  (omitido partitions.png — partitions.txt inexistente)" >&2
fi

if [[ -n "$GT" && -f "$GT" ]]; then
    if plot_partition_file "$GT" "${OUT_DIR}/communities.png" "communities (GT)"; then
        PLOT_COUNT=$((PLOT_COUNT + 1))
    fi
fi

if [[ -f "$OUT_DIR/partitions.txt" && -n "$GT" && -f "$GT" ]]; then
    if [[ ! -f "$EVAL_NMI" ]]; then
        echo "Aviso: não encontrado $EVAL_NMI — corre 'make'. NMI não calculado." >&2
    else
        "$EVAL_NMI" "$GT" "$OUT_DIR/partitions.txt" || echo "Aviso: eval_nmi falhou (código $?)" >&2
    fi
elif [[ -z "$GT" ]]; then
    echo "Aviso: sem ground truth — NMI não calculado (3º arg ou communities.txt junto de edges)." >&2
fi

if [[ ! -f "${OUT_DIR}/fase4_loop01.txt" && ! -f "${OUT_DIR}/fase4_loop01.png" ]]; then
    echo "  (sem fase4_loop*.png — nenhuma fusão na Etapa 4 nesta execução)" >&2
fi

echo "Concluído ($PLOT_COUNT figura(s) PNG)."
