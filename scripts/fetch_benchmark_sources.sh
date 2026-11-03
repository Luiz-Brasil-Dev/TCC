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
  wget -q -O "$out" "$url"
}

fetch "https://snap.stanford.edu/data/email-Eu-core.txt.gz" "$DST/email-Eu-core.txt.gz"
fetch "https://snap.stanford.edu/data/email-Eu-core-department-labels.txt.gz" \
  "$DST/email-Eu-core-department-labels.txt.gz"

PB="$DST/polblogs/polblogs.mtx"
if [[ ! -s "$PB" ]]; then
  fetch "https://suitesparse-collection-website.herokuapp.com/MM/Newman/polblogs.tar.gz" \
    "$DST/polblogs.tar.gz"
  tar -xzf "$DST/polblogs.tar.gz" -C "$DST"
fi

echo "Datasets em $DST"
