#!/usr/bin/env python3
"""Import classic benchmark graphs into Tests/{name}/edges.txt + communities.txt."""

from __future__ import annotations

import gzip
import re
import sys
from collections import Counter
from pathlib import Path

import igraph as ig
import numpy as np
import scipy.sparse as sp
from scipy.io import mmread
from scipy.sparse.csgraph import connected_components

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "Tests"
SRC = Path("/tmp/tcc_datasets")

POLBOOKS_MAP = {"l": 0, "n": 1, "c": 2}


def write_edges(path: Path, edges: set[tuple[int, int]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as f:
        for u, v in sorted(edges):
            f.write(f"{u} {v}\n")


def write_communities_legacy(path: Path, labels: list[int], header: str = "") -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as f:
        if header:
            f.write(f"# {header}\n")
        for c in labels:
            f.write(f"{c}\n")


def vertices_from_edges(edges: set[tuple[int, int]]) -> list[int]:
    """IDs originais presentes em arestas u<v (mesma regra que graph_load_edges_dense)."""
    verts: set[int] = set()
    for u, v in edges:
        verts.add(u)
        verts.add(v)
    return sorted(verts)


def write_communities_dense_for_edges(
    edges_path: Path,
    label_for_orig: dict[int, int] | list[int],
    out_path: Path,
    header: str,
) -> int:
    """GT uma linha por vértice denso 0..n-1 (ordem = IDs originais sorted)."""
    edges: set[tuple[int, int]] = set()
    with edges_path.open(encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            u, v = map(int, line.split()[:2])
            if u == v:
                continue
            a, b = (u, v) if u < v else (v, u)
            edges.add((a, b))
    orig = vertices_from_edges(edges)
    dense: list[int] = []
    for oid in orig:
        if isinstance(label_for_orig, list):
            if oid < 0 or oid >= len(label_for_orig):
                raise SystemExit(f"{out_path}: sem rótulo para nó orig {oid}")
            dense.append(int(label_for_orig[oid]))
        else:
            if oid not in label_for_orig:
                raise SystemExit(f"{out_path}: sem rótulo para nó orig {oid}")
            dense.append(int(label_for_orig[oid]))
    write_communities_legacy(
        out_path,
        dense,
        header + f"; n={len(dense)} vértices com arestas; linha i = comunidade do vértice denso i",
    )
    return len(dense)


def edges_from_undirected_mtx(mtx_path: Path) -> tuple[int, set[tuple[int, int]]]:
    a = mmread(mtx_path)
    n = a.shape[0]
    edges: set[tuple[int, int]] = set()
    coo = a.tocoo()
    for r, c in zip(coo.row, coo.col):
        r, c = int(r), int(c)
        if r == c:
            continue
        u, v = (r, c) if r < c else (c, r)
        edges.add((u, v))
    return n, edges


def symmetrize_directed_mtx(mtx_path: Path) -> tuple[int, set[tuple[int, int]]]:
    a = mmread(mtx_path)
    n = a.shape[0]
    sym = a + a.T
    edges: set[tuple[int, int]] = set()
    coo = sym.tocoo()
    for r, c, val in zip(coo.row, coo.col, coo.data):
        if val <= 0 or int(r) == int(c):
            continue
        u, v = (int(r), int(c)) if r < c else (int(c), int(r))
        edges.add((u, v))
    return n, edges


def import_polbooks() -> None:
    n, edges = edges_from_undirected_mtx(SRC / "polbooks/polbooks.mtx")
    raw = (SRC / "polbooks/polbooks_nodevalue.txt").read_text().splitlines()
    if len(raw) != n:
        raise SystemExit(f"polbooks: {len(raw)} labels != {n} nodes")
    labels = [POLBOOKS_MAP[x.strip()] for x in raw]
    out = TESTS / "Polbooks"
    write_edges(out / "edges.txt", edges)
    write_communities_legacy(
        out / "communities.txt",
        labels,
        "Newman political books (l/n/c); SuiteSparse Newman/polbooks",
    )
    print(f"Polbooks: {n} nodes, {len(edges)} edges, {len(set(labels))} communities")


def import_polblogs() -> None:
    mtx = SRC / "polblogs/polblogs.mtx"
    if not mtx.is_file():
        raise SystemExit(f"missing {mtx} (SuiteSparse Newman/polblogs)")
    n, edges = symmetrize_directed_mtx(mtx)
    nv = mmread(SRC / "polblogs/polblogs_nodevalue.mtx")
    vals = nv.toarray().ravel() if hasattr(nv, "toarray") else nv.ravel()
    if len(vals) != n:
        raise SystemExit(f"polblogs: {len(vals)} labels != {n} nodes")
    labels_by_orig = [int(v) for v in vals]
    out = TESTS / "Polblogs"
    write_edges(out / "edges.txt", edges)
    nv_dense = write_communities_dense_for_edges(
        out / "edges.txt",
        labels_by_orig,
        out / "communities.txt",
        "Adamic-Glance liberal/conservative (0/1); Newman/polblogs symmetrized",
    )
    print(
        f"Polblogs: {nv_dense} nodes in graph ({n} matrix rows), "
        f"{len(edges)} edges, 2 communities"
    )


def import_email() -> None:
    edges: set[tuple[int, int]] = set()
    nodes: set[int] = set()
    with gzip.open(SRC / "email-Eu-core.txt.gz", "rt", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            u, v = map(int, line.split())
            if u == v:
                continue
            nodes.add(u)
            nodes.add(v)
            a, b = (u, v) if u < v else (v, u)
            edges.add((a, b))

    labels_map: dict[int, int] = {}
    with gzip.open(SRC / "email-Eu-core-department-labels.txt.gz", "rt", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            nid, dept = line.split()
            labels_map[int(nid)] = int(dept)

    missing = nodes - set(labels_map)
    if missing:
        raise SystemExit(f"email: missing labels for {len(missing)} active nodes")

    out = TESTS / "Email-Eu-core"
    write_edges(out / "edges.txt", edges)
    nv = write_communities_dense_for_edges(
        out / "edges.txt",
        labels_map,
        out / "communities.txt",
        "SNAP email-Eu-core department labels (42 departments)",
    )
    depts = len({labels_map[i] for i in vertices_from_edges(edges)})
    print(
        f"Email-Eu-core: {nv} nodes (SNAP 986 w/ edges; self-loops ignored), "
        f"{len(edges)} undirected edges, {depts} departments"
    )


def import_celegans() -> None:
    n, edges = edges_from_undirected_mtx(SRC / "celegans_metabolic/celegans_metabolic.mtx")
    g = ig.Graph(n=n, edges=sorted(edges), directed=False)
    clustering = g.community_fastgreedy().as_clustering()
    labels = clustering.membership
    out = TESTS / "Celegans"
    write_edges(out / "edges.txt", edges)
    write_communities_legacy(
        out / "communities.txt",
        labels,
        "Reference: Newman fast-greedy modularity (Duch & Arenas PRE 72, 027104, Table I)",
    )
    print(
        f"Celegans: {n} nodes, {len(edges)} edges, {len(set(labels))} communities "
        f"(Q={clustering.modularity:.4f})"
    )


def parse_dolphins_gml(path: Path) -> dict[str, int]:
    text = path.read_text(encoding="utf-8")
    name_to_gt: dict[str, int] = {}
    cur_label: str | None = None
    for line in text.splitlines():
        s = line.strip()
        m = re.match(r'label\s+"([^"]*)"', s)
        if m:
            cur_label = m.group(1)
        m = re.match(r"groundTruth\s+(\d+)", s)
        if m and cur_label is not None:
            name_to_gt[cur_label] = int(m.group(1))
            cur_label = None
    if len(name_to_gt) != 62:
        raise SystemExit(f"dolphins GML: expected 62 labels, got {len(name_to_gt)}")
    return name_to_gt


def import_dolphins_gt() -> None:
    gml = SRC / "dolphins_csdashes.gml"
    if not gml.is_file():
        raise SystemExit(f"missing {gml}")

    names = (SRC / "dolphins/dolphins_nodename.txt").read_text().splitlines()
    if len(names) != 62:
        raise SystemExit(f"dolphins nodenames: expected 62, got {len(names)}")

    name_to_gt = parse_dolphins_gml(gml)
    labels = [name_to_gt[name] for name in names]

    edges_path = TESTS / "Dolphins/edges.txt"
    if not edges_path.is_file():
        raise SystemExit(f"missing {edges_path}")

    verts: set[int] = set()
    for line in edges_path.read_text().splitlines():
        if not line.strip():
            continue
        a, b = map(int, line.split())
        verts.add(a)
        verts.add(b)
    if verts != set(range(1, 63)):
        raise SystemExit(f"Dolphins edges: expected vertex ids 1..62, got {min(verts)}..{max(verts)}")

    out_labels = [0] * 62
    for i, name in enumerate(names):
        out_labels[i] = name_to_gt[name]

    write_communities_legacy(
        TESTS / "Dolphins/communities.txt",
        out_labels,
        "Lusseau dolphin factions (groundTruth 0/1); GraphStreamCommunityDetection/data/dolphins.gml",
    )
    print(
        f"Dolphins: communities.txt added ({Counter(out_labels)}) "
        f"aligned to vertex ids 1..62 via SuiteSparse nodename order"
    )


# --------------------------------------------------------------------------- grafos reais maiores (DEC-031)

def write_lcc(name: str, n: int, rows, cols, labels, source: str) -> None:
    """Simetriza, remove laços/duplicatas, mantém a maior componente conexa e
    renumera 0..n'-1 (IDs contíguos, então vértice denso = ID)."""
    rows = np.asarray(rows, dtype=np.int64)
    cols = np.asarray(cols, dtype=np.int64)
    keep = rows != cols
    a = sp.coo_matrix((np.ones(int(keep.sum()), dtype=np.int8), (rows[keep], cols[keep])), shape=(n, n))
    a = ((a + a.T) > 0).tocsr()
    _, comp = connected_components(a, directed=False)
    big = np.bincount(comp).argmax()
    idx = np.flatnonzero(comp == big)
    a = sp.triu(a[idx][:, idx], k=1).tocoo()
    lab = np.asarray(labels)[idx]
    order = np.lexsort((a.col, a.row))
    out = TESTS / name
    out.mkdir(parents=True, exist_ok=True)
    np.savetxt(out / "edges.txt", np.column_stack((a.row[order], a.col[order])), fmt="%d")
    write_communities_legacy(
        out / "communities.txt",
        [int(c) for c in lab],
        f"{source}; maior componente conexa ({len(idx)} de {n} nós), simetrizado, sem laços",
    )
    print(f"{name}: {len(idx)}/{n} nós (LCC), {a.nnz} arestas, {len(set(lab.tolist()))} comunidades")


def import_npz(name: str, fname: str, source: str) -> None:
    # Formato Shchur et al.: adjacência CSR + rótulos densos (um por nó).
    with np.load(SRC / f"{fname}.npz", allow_pickle=False) as d:
        if "labels" not in d.files:
            raise SystemExit(f"{fname}.npz: sem chave 'labels' densa ({d.files})")
        adj = sp.csr_matrix((d["adj_data"], d["adj_indices"], d["adj_indptr"]), shape=tuple(d["adj_shape"]))
        labels = d["labels"]
    if labels.shape[0] != adj.shape[0]:
        raise SystemExit(f"{fname}: {labels.shape[0]} rótulos != {adj.shape[0]} nós")
    coo = adj.tocoo()
    write_lcc(name, adj.shape[0], coo.row, coo.col, labels, source)


def import_lastfm() -> None:
    base = SRC / "lasftm_asia"
    e = np.loadtxt(base / "lastfm_asia_edges.csv", delimiter=",", skiprows=1, dtype=np.int64)
    t = np.loadtxt(base / "lastfm_asia_target.csv", delimiter=",", skiprows=1, dtype=np.int64)
    n = int(t[:, 0].max()) + 1
    if not np.array_equal(t[:, 0], np.arange(n)) or e.max() >= n:
        raise SystemExit("lastfm_asia: ids de target não são 0..n-1 ou aresta fora do intervalo")
    write_lcc("LastFMAsia", n, e[:, 0], e[:, 1], t[:, 1], "SNAP feather-lastfm-social (país do usuário)")


def import_arxiv() -> None:
    raw = SRC / "arxiv/raw"
    e = np.loadtxt(raw / "edge.csv.gz", delimiter=",", dtype=np.int64)
    lab = np.loadtxt(raw / "node-label.csv.gz", delimiter=",", dtype=np.int64)
    if e.max() >= lab.shape[0]:
        raise SystemExit("ogbn-arxiv: aresta com id sem rótulo")
    write_lcc("OgbnArxiv", lab.shape[0], e[:, 0], e[:, 1], lab, "OGB ogbn-arxiv (área arXiv CS, 40 classes)")


NPZ_DATASETS = {
    "cora": ("Cora", "cora", "Shchur gnn-benchmark cora.npz (7 áreas)"),
    "amazon_photo": ("AmazonPhoto", "amazon_electronics_photo", "Shchur gnn-benchmark Amazon Photo (categoria)"),
    "amazon_computers": ("AmazonComputers", "amazon_electronics_computers",
                         "Shchur gnn-benchmark Amazon Computers (categoria)"),
    "coauthor_cs": ("CoauthorCS", "ms_academic_cs", "Shchur gnn-benchmark Coauthor CS (área de estudo)"),
    "pubmed": ("PubMed", "pubmed", "Shchur gnn-benchmark pubmed.npz (3 classes)"),
    "coauthor_physics": ("CoauthorPhysics", "ms_academic_phy",
                         "Shchur gnn-benchmark Coauthor Physics (área de estudo)"),
}
REAIS_GRANDES = [*NPZ_DATASETS, "lastfm", "arxiv"]


def main() -> None:
    tasks = sys.argv[1:] or ["polbooks", "polblogs", "email", "celegans", "dolphins"]
    if tasks == ["reais_grandes"]:
        tasks = REAIS_GRANDES
    dispatch = {
        "polbooks": import_polbooks,
        "polblogs": import_polblogs,
        "email": import_email,
        "celegans": import_celegans,
        "dolphins": import_dolphins_gt,
        "lastfm": import_lastfm,
        "arxiv": import_arxiv,
        **{k: (lambda a=args: import_npz(*a)) for k, args in NPZ_DATASETS.items()},
    }
    for name in tasks:
        if name not in dispatch:
            raise SystemExit(f"unknown dataset {name!r}; choose from {sorted(dispatch)}")
        dispatch[name]()


if __name__ == "__main__":
    main()
