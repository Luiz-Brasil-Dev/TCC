#!/usr/bin/env bash
# Fontes oficiais para import_benchmarks.py (SNAP + SuiteSparse Newman/polblogs).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DST="${TCC_DATASETS:-/tmp/tcc_datasets}"
mkdir -p "$DST"

fetch() {
  local url="$1" out="$2"
  if [[ -s "$out" ]]; then
    echo "[ok] $out"
    return
  fi
  echo "==> $url"
  if ! wget -q -O "$out" "$url" || [[ ! -s "$out" ]]; then
    rm -f "$out"
    echo "[falhou] $url" >&2
    return 1
  fi
}

fetch "https://snap.stanford.edu/data/email-Eu-core.txt.gz" "$DST/email-Eu-core.txt.gz"
fetch "https://snap.stanford.edu/data/email-Eu-core-department-labels.txt.gz" \
  "$DST/email-Eu-core-department-labels.txt.gz"

PB="$DST/polblogs/polblogs.mtx"
if [[ ! -s "$PB" ]]; then
  fetch "https://sparse.tamu.edu/MM/Newman/polblogs.tar.gz" \
    "$DST/polblogs.tar.gz" && tar -xzf "$DST/polblogs.tar.gz" -C "$DST"
fi

# Grafos reais maiores (DEC-031). npz: Shchur et al. 2018 (github.com/shchur/gnn-benchmark).
NPZ="https://github.com/shchur/gnn-benchmark/raw/master/data/npz"
for f in cora amazon_electronics_photo amazon_electronics_computers ms_academic_cs pubmed ms_academic_phy; do
  fetch "$NPZ/$f.npz" "$DST/$f.npz" || true
done

if [[ ! -s "$DST/lasftm_asia/lastfm_asia_edges.csv" ]]; then
  fetch "https://snap.stanford.edu/data/lastfm_asia.zip" "$DST/lastfm_asia.zip" &&
    unzip -q -o "$DST/lastfm_asia.zip" -d "$DST"   # a pasta do zip chama-se "lasftm_asia"
fi

if [[ ! -s "$DST/arxiv/raw/edge.csv.gz" ]]; then
  fetch "http://snap.stanford.edu/ogb/data/nodeproppred/arxiv.zip" "$DST/arxiv.zip" &&
    unzip -q -o "$DST/arxiv.zip" -d "$DST"
fi

echo "Datasets em $DST"
