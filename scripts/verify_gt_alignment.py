#!/usr/bin/env python3
"""Falha se communities.txt (denso) não tiver o mesmo n que o grafo/partição."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import run_sota_baselines as rs  # noqa: E402


def graph_n(edges: Path) -> int:
    g = rs.load_dense_graph(edges)
    return g.number_of_nodes()


def gt_n(comm: Path) -> int:
    return len(rs.load_membership(comm))


def main() -> int:
    errors = 0
    for name in ("Email-Eu-core", "Polblogs"):
        edges = ROOT / "Tests" / name / "edges.txt"
        comm = ROOT / "Tests" / name / "communities.txt"
        if not edges.is_file() or not comm.is_file():
            print(f"[skip] {name}", file=sys.stderr)
            continue
        n_g, n_c = graph_n(edges), gt_n(comm)
        if n_g != n_c:
            print(f"FAIL {name}: graph n={n_g} != communities n={n_c}", file=sys.stderr)
            errors += 1
            continue
        part = ROOT / "Tests" / name / "partitions.txt"
        if part.is_file():
            n_p = len(rs.load_membership(part))
            if n_p != n_g:
                print(f"FAIL {name}: partitions n={n_p} != graph n={n_g}", file=sys.stderr)
                errors += 1
        print(f"OK {name}: n={n_g}")
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
