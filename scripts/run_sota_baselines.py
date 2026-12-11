#!/usr/bin/env python3
"""SOTA baselines + twins comparison (NMI, AMI, multi-seed, CPM sweep).

As linhas do nosso método ("Twins_<variante>") leem as partições de uma rodada de scripts/tcc.py:
    run_sota_baselines.py [--rodada legado_fast_S1] [--variantes P1A1I1S1,P1A3I2S1]

Estudo do chute inicial (DEC-047): com --chute RODADA:VARIANTE, roda só o Leiden com modularidade em dois
braços com as mesmas sementes e a mesma chamada (cdlib/leidenalg, resolução 1): "Leiden_Q_isolados", a
partir de cada vértice isolado (o padrão do Leiden), e "Leiden_Q_chute", a partir da partição gravada em
results/RODADA/VARIANTE/<grafo>/partitions.txt (uma rodada do tcc.py com --optim-args=--so-chute):
    run_sota_baselines.py --chute chute_pequenos:P1A3I6S3 --grafos … --csv experiments/chute_leiden_q.csv
"""

from __future__ import annotations

import argparse
import csv
import random
import re
import statistics
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

import networkx as nx
from cdlib import algorithms
from sklearn.metrics import adjusted_mutual_info_score, adjusted_rand_score

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "Tests"
BENCH = ROOT / "Benchmarks"
CSV_OUT = ROOT / "experiments" / "sota_summary.csv"
TEX_NMI = ROOT / "experiments" / "comparacao_sota_table.tex"
TEX_AMI = ROOT / "experiments" / "comparacao_sota_table_ami.tex"

SEED = 42
N_STOCHASTIC = 10
WALKTRAP_MAX_NODES = 5000
GREEDY_MAX_NODES = 8000

MAIN_GRAPHS = (
    "Karate",
    "Football",
    "Dolphins",
    "Polbooks",
    "LFR1",
    "LFR2",
    "LFR3",
    "LFR4",
    "Email-Eu-core",
    "Polblogs",
)

CPM_GAMMAS = (0.01, 0.1, 1.0)

# Flags do sim nas partições dos baselines (Q e twins); --sim-baselines muda (ex. "--S2").
BASELINE_SIM_ARGS: list[str] = []

OBJECTIVES: dict[str, str] = {
    "Leiden_Q": "modularity (Leiden)",
    "Leiden_Q_10s": "modularity (Leiden, 10 seeds)",
    "Louvain": "modularity (Louvain)",
    "Louvain_10s": "modularity (Louvain, 10 seeds)",
    "Infomap": "map equation",
    "Walktrap": "random-walk distance",
    "LabelPropagation": "label propagation",
    "GreedyModularity": "greedy modularity (CNM)",
    "Leiden_Q_isolados": "modularity (Leiden, from singletons)",
    "Leiden_Q_chute": "modularity (Leiden, from the triangle-closure seed)",
}

# Rodada (results/<rodada>/) e variantes do nosso método incluídas na comparação (DEC-027).
DEFAULT_RODADA = "legado_fast_S1"
DEFAULT_OUR_VARIANTS = "P1A1I1S1,P1A3I2S1"

TABLE_METHODS = (
    "Louvain_10s",
    "Leiden_Q_10s",
    "GreedyModularity",
    "LabelPropagation",
    "Infomap",
    "Leiden_CPM_g0_01",
    "Leiden_CPM_g0_1",
    "Leiden_CPM_g1",
    "Walktrap",
)


@dataclass
class Row:
    method: str
    objective: str
    graph: str
    has_gt: bool
    nmi: str
    nmi_std: str
    ami: str
    ami_std: str
    ari: str
    Q: str
    twins: str
    K: str
    seconds: str
    status: str


def objective_for(method: str) -> str:
    if method in OBJECTIVES:
        return OBJECTIVES[method]
    if method.startswith("Leiden_CPM_g"):
        g = method.replace("Leiden_CPM_g", "").replace("_", ".")
        return f"CPM (γ={g})"
    if method.startswith("Twins"):
        return "twins σ·τ"
    return ""


def load_dense_graph(edges_path: Path) -> nx.Graph:
    raw_edges: set[tuple[int, int]] = set()
    verts: set[int] = set()
    with edges_path.open(encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            if len(parts) < 2:
                continue
            u, v = int(parts[0]), int(parts[1])
            if u == v:
                continue
            a, b = (u, v) if u < v else (v, u)
            raw_edges.add((a, b))
            verts.add(a)
            verts.add(b)
    if not verts:
        return nx.Graph()
    orig = sorted(verts)
    rank = {x: i for i, x in enumerate(orig)}
    g = nx.Graph()
    g.add_nodes_from(range(len(orig)))
    for u, v in raw_edges:
        g.add_edge(rank[u], rank[v])
    return g


def communities_to_membership(g: nx.Graph, communities: list[list]) -> list[int]:
    n = g.number_of_nodes()
    mem = [-1] * n
    for cid, comm in enumerate(communities):
        for v in comm:
            if 0 <= v < n:
                mem[v] = cid
    next_id = max(mem) + 1 if mem and max(mem) >= 0 else 0
    for i in range(n):
        if mem[i] < 0:
            mem[i] = next_id
            next_id += 1
    return mem


def write_partition(path: Path, membership: list[int]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as f:
        for i, c in enumerate(membership):
            f.write(f"{i} {c}\n")


def load_membership(path: Path) -> list[int]:
    legacy: list[int] = []
    pairs: dict[int, int] = {}
    mode: str | None = None
    with path.open(encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            ints = []
            for tok in line.split():
                if tok.startswith("#"):
                    break
                ints.append(int(tok))
            if not ints:
                continue
            if len(ints) >= 2:
                mode = "pair"
                pairs[ints[0]] = ints[1]
            elif mode != "pair":
                mode = "legacy"
                legacy.append(ints[0])
    if mode == "pair":
        n = max(pairs) + 1
        out = [0] * n
        for v, c in pairs.items():
            out[v] = c
        return out
    return legacy


def cpm_slug(gamma: float) -> str:
    s = f"{gamma:g}".replace(".", "_")
    return f"Leiden_CPM_g{s}"


def run_partition(
    method: str, g: nx.Graph, seed: int, gamma: float | None = None, initial: list[int] | None = None,
    seeded: bool = False,
) -> tuple[list[int], float]:
    """seeded=True (DEC-050, modo --multisementes): o Infomap recebe --seed e a LPA do igraph usa o
    gerador do módulo random semeado; nos demais modos, a chamada é a de sempre (Infomap com a semente
    padrão do pacote, LPA sem semente)."""
    if seeded and method == "Infomap":
        t0 = time.perf_counter()
        coms = algorithms.infomap(g, flags=f"--seed {seed}")
        return communities_to_membership(g, coms.communities), time.perf_counter() - t0
    if seeded and method == "LabelPropagation":
        random.seed(seed)
    t0 = time.perf_counter()
    if method in ("Leiden_Q", "Leiden_Q_10s", "Leiden_Q_isolados"):
        coms = algorithms.leiden(g, seed=seed, resolution_parameter=1.0)
    elif method == "Leiden_Q_chute":
        if initial is None or len(initial) != g.number_of_nodes():
            raise ValueError("Leiden_Q_chute exige a partição inicial com um rótulo por vértice")
        coms = algorithms.leiden(g, seed=seed, resolution_parameter=1.0, initial_membership=list(initial))
    elif method in ("Louvain", "Louvain_10s"):
        coms = algorithms.louvain(g, randomize=seed, resolution=1.0)
    elif method == "Infomap":
        coms = algorithms.infomap(g)
    elif method.startswith("Leiden_CPM"):
        res = gamma if gamma is not None else 1.0
        coms = algorithms.cpm(g, seed=seed, resolution_parameter=res)
    elif method == "Walktrap":
        coms = algorithms.walktrap(g)
    elif method == "LabelPropagation":
        coms = algorithms.label_propagation(g)
    elif method == "GreedyModularity":
        coms = algorithms.greedy_modularity(g)
    else:
        raise ValueError(method)
    elapsed = time.perf_counter() - t0
    mem = communities_to_membership(g, coms.communities)
    return mem, elapsed


def nmi_via_eval(gt_path: Path, part_path: Path) -> str:
    proc = subprocess.run(
        [str(ROOT / "eval_nmi"), str(gt_path), str(part_path)],
        capture_output=True,
        text=True,
        check=False,
        cwd=ROOT,
    )
    if proc.returncode != 0:
        return ""
    m = re.search(r"NMI:\s*([0-9.eE+-]+)", proc.stdout)
    return m.group(1) if m else ""


def ami_score(gt_mem: list[int], pred_mem: list[int]) -> float:
    return float(adjusted_mutual_info_score(gt_mem, pred_mem))


def parse_sim(stdout: str) -> tuple[str, str]:
    q = twins = ""
    m_q = re.search(r"Modularity:\s*([0-9.eE+-]+)", stdout)
    m_t = re.search(r"Twins:\s*([0-9.eE+-]+)", stdout)
    if m_q:
        q = m_q.group(1)
    if m_t:
        twins = m_t.group(1)
    return q, twins


def run_eval_part(
    graph: str, part_path: Path, sim_extra: list[str]
) -> tuple[str, str, str, str, str, str, str, str]:
    edges = TESTS / graph / "edges.txt"
    gt = TESTS / graph / "communities.txt"
    sim_out = subprocess.run(
        [str(ROOT / "sim"), str(edges), str(part_path), *sim_extra],
        capture_output=True,
        text=True,
        check=False,
        cwd=ROOT,
    )
    if sim_out.returncode != 0:
        raise RuntimeError(sim_out.stderr or sim_out.stdout)
    q, twins = parse_sim(sim_out.stdout)
    mem = load_membership(part_path)
    k = str(len(set(mem)))
    nmi = nmi_std = ami = ami_std = ari = ""
    if gt.is_file():
        nmi = nmi_via_eval(gt, part_path)
        gt_mem = load_membership(gt)
        if len(gt_mem) == len(mem):
            ami = f"{ami_score(gt_mem, mem):.8f}"
            ari = f"{adjusted_rand_score(gt_mem, mem):.8f}"
    return nmi, nmi_std, ami, ami_std, ari, q, twins, k


def eval_stochastic_metrics(graph: str, memberships: list[list[int]]) -> tuple[str, str, str, str]:
    gt = TESTS / graph / "communities.txt"
    if not gt.is_file():
        return "", "", "", ""
    gt_mem = load_membership(gt)
    nmis: list[float] = []
    amis: list[float] = []
    tmp = BENCH / "_tmp" / graph
    tmp.mkdir(parents=True, exist_ok=True)
    for i, mem in enumerate(memberships):
        if len(mem) != len(gt_mem):
            continue
        p = tmp / f"part_{i}.txt"
        write_partition(p, mem)
        ns = nmi_via_eval(gt, p)
        if ns:
            nmis.append(float(ns))
        amis.append(ami_score(gt_mem, mem))
    if not nmis:
        return "", "", "", ""
    nmi_m = statistics.mean(nmis)
    nmi_s = statistics.stdev(nmis) if len(nmis) > 1 else 0.0
    ami_m = statistics.mean(amis)
    ami_s = statistics.stdev(amis) if len(amis) > 1 else 0.0
    return f"{nmi_m:.8f}", f"{nmi_s:.8f}", f"{ami_m:.8f}", f"{ami_s:.8f}"


def discover_graphs() -> list[str]:
    out = []
    if not TESTS.is_dir():
        return out
    for p in sorted(TESTS.iterdir()):
        if p.is_dir() and (p / "edges.txt").is_file():
            out.append(p.name)
    return out


def row_from_part(
    method: str,
    graph: str,
    part_path: Path,
    sim_extra: list[str],
    elapsed: str,
    status: str,
    nmi_std: str = "",
    ami_std: str = "",
    override_nmi: str = "",
    override_ami: str = "",
) -> Row:
    gt = TESTS / graph / "communities.txt"
    has_gt = gt.is_file()
    try:
        nmi, _, ami, _, ari, q, twins, k = run_eval_part(graph, part_path, sim_extra)
        if override_nmi:
            nmi = override_nmi
        if override_ami:
            ami = override_ami
    except Exception as exc:
        return Row(
            method,
            objective_for(method),
            graph,
            has_gt,
            "",
            nmi_std,
            "",
            ami_std,
            "",
            "",
            "",
            "",
            elapsed,
            f"eval_error:{exc}",
        )
    return Row(
        method,
        objective_for(method),
        graph,
        has_gt,
        nmi,
        nmi_std,
        ami,
        ami_std,
        ari,
        q,
        twins,
        k,
        elapsed,
        status,
    )


def write_csv(rows: list[Row], path: Path = CSV_OUT) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(
            [
                "method",
                "objective",
                "graph",
                "has_gt",
                "nmi",
                "nmi_std",
                "ami",
                "ami_std",
                "ari",
                "Q",
                "twins",
                "K",
                "seconds",
                "status",
            ]
        )
        for r in rows:
            w.writerow(
                [
                    r.method,
                    r.objective,
                    r.graph,
                    int(r.has_gt),
                    r.nmi,
                    r.nmi_std,
                    r.ami,
                    r.ami_std,
                    r.ari,
                    r.Q,
                    r.twins,
                    r.K,
                    r.seconds,
                    r.status,
                ]
            )


def fmt_metric(r: Row | None, field: str) -> str:
    if not r:
        return ""
    val = getattr(r, field, "")
    std = getattr(r, f"{field}_std", "") if field in ("nmi", "ami") else ""
    if not val:
        if r.has_gt:
            return "---"
        return ""
    if std and float(std) > 1e-12:
        return f"{float(val):.3f}$\\pm${float(std):.3f}"
    return f"{float(val):.3f}"


def write_tex_table(rows: list[Row], path: Path, field: str, caption: str, label: str,
                    methods: tuple[str, ...] = TABLE_METHODS) -> None:
    by_key = {(r.method, r.graph): r for r in rows}
    lines = [
        f"% Auto-generated by scripts/run_sota_baselines.py ({field})",
        "\\begin{table}[htbp]",
        "  \\centering",
        f"  \\caption{{{caption}}}",
        f"  \\label{{{label}}}",
        "  \\footnotesize",
        "  \\begin{tabular}{l" + "r" * len(MAIN_GRAPHS) + "}",
        "    \\toprule",
        "    Método & "
        + " & ".join(g.replace("_", "\\_") for g in MAIN_GRAPHS)
        + " \\\\",
        "    \\midrule",
    ]
    for method in methods:
        cells = [method.replace("_", "\\_")]
        for g in MAIN_GRAPHS:
            cells.append(fmt_metric(by_key.get((method, g)), field))
        lines.append("    " + " & ".join(cells) + " \\\\")
    lines.extend(["    \\bottomrule", "  \\end{tabular}", "\\end{table}", ""])
    path.write_text("\n".join(lines), encoding="utf-8")


def should_skip(method: str, n: int) -> str | None:
    if method == "Walktrap" and n > WALKTRAP_MAX_NODES:
        return "skip_large"
    if method == "GreedyModularity" and n > GREEDY_MAX_NODES:
        return "skip_large"
    return None


def our_methods(rodada: str, variants: str) -> list[tuple[str, Path, list[str]]]:
    """(slug, pasta com <grafo>/partitions.txt, flags do sim) para cada variante do nosso método."""
    import tcc

    out = []
    for code in (c.strip().upper() for c in variants.split(",") if c.strip()):
        v = tcc.parse_code(code)
        out.append((f"Twins_{tcc.short_code(code)}", tcc.rodada_dir(rodada) / code, [f"--A{v['A']}", f"--S{v['S']}"]))
    return out


def run_chute_mode(spec: str, graphs: list[str], n_seeds: int, csv_path: Path) -> int:
    """DEC-047: Leiden com modularidade a partir de vértices isolados e a partir do chute, mesmas sementes."""
    import tcc

    rodada, _, code = spec.partition(":")
    if not code:
        print("--chute espera RODADA:VARIANTE", file=sys.stderr)
        return 1
    seed_dir = tcc.rodada_dir(rodada) / code.strip().upper()
    rows: list[Row] = []
    for graph in graphs:
        g = load_dense_graph(TESTS / graph / "edges.txt")
        has_gt = (TESTS / graph / "communities.txt").is_file()
        seed_path = seed_dir / graph / "partitions.txt"
        initial = load_membership(seed_path) if seed_path.is_file() else None
        for method in ("Leiden_Q_isolados", "Leiden_Q_chute"):
            if method == "Leiden_Q_chute" and initial is None:
                rows.append(Row(method, objective_for(method), graph, has_gt, *[""] * 9, "missing_seed"))
                continue
            part_path = BENCH / method / graph / "partitions.txt"
            try:
                memberships: list[list[int]] = []
                total_t = 0.0
                for s in range(SEED, SEED + n_seeds):
                    mem, elapsed = run_partition(method, g, s, initial=initial)
                    memberships.append(mem)
                    total_t += elapsed
                write_partition(part_path, memberships[0])
                nmi_m, nmi_s, ami_m, ami_s = eval_stochastic_metrics(graph, memberships)
                rows.append(
                    row_from_part(method, graph, part_path, BASELINE_SIM_ARGS, f"{total_t / n_seeds:.4f}", "ok",
                                  nmi_std=nmi_s, ami_std=ami_s, override_nmi=nmi_m, override_ami=ami_m)
                )
            except Exception as exc:
                rows.append(Row(method, objective_for(method), graph, has_gt, *[""] * 9, f"run_error:{exc}"))
        print(f"  {graph}: ok", flush=True)
    write_csv(rows, csv_path)
    print(f"Wrote {csv_path} ({len(rows)} rows; K, Q e Ω da semente {SEED}; NMI/AMI médios de {n_seeds} sementes;"
          " segundos = média por semente)")
    return 0


def run_cpm_mode(gammas: list[float], graphs: list[str], n_seeds: int, csv_path: Path) -> int:
    """DEC-049: Leiden com CPM (cdlib/leidenalg) para uma lista de γ, n_seeds sementes por γ."""
    rows: list[Row] = []
    for graph in graphs:
        g = load_dense_graph(TESTS / graph / "edges.txt")
        has_gt = (TESTS / graph / "communities.txt").is_file()
        for gamma in gammas:
            slug = cpm_slug(gamma)
            part_path = BENCH / slug / graph / "partitions.txt"
            try:
                memberships: list[list[int]] = []
                total_t = 0.0
                for s in range(SEED, SEED + n_seeds):
                    mem, elapsed = run_partition(slug, g, s, gamma=gamma)
                    memberships.append(mem)
                    total_t += elapsed
                write_partition(part_path, memberships[0])
                nmi_m, nmi_s, ami_m, ami_s = eval_stochastic_metrics(graph, memberships)
                rows.append(
                    row_from_part(slug, graph, part_path, BASELINE_SIM_ARGS, f"{total_t / n_seeds:.4f}", "ok",
                                  nmi_std=nmi_s, ami_std=ami_s, override_nmi=nmi_m, override_ami=ami_m)
                )
            except Exception as exc:
                rows.append(Row(slug, objective_for(slug), graph, has_gt, *[""] * 9, f"run_error:{exc}"))
        print(f"  {graph}: ok", flush=True)
    write_csv(rows, csv_path)
    print(f"Wrote {csv_path} ({len(rows)} rows; K, Q e Ω da semente {SEED}; NMI/AMI médios de {n_seeds} sementes;"
          " segundos = média por semente)")
    return 0


DETERMINISTIC_METHODS = ("Walktrap", "GreedyModularity")


def run_multiseed_mode(methods: list[str], graphs: list[str], n_seeds: int, csv_path: Path) -> int:
    """DEC-050: cada método estocástico com n_seeds sementes (Infomap e LPA também semeados); os
    determinísticos (Walktrap, CNM) uma vez. Linhas: AMI/NMI médios e desvio, K/Q/Ω da 1.ª semente."""
    rows: list[Row] = []
    for graph in graphs:
        g = load_dense_graph(TESTS / graph / "edges.txt")
        has_gt = (TESTS / graph / "communities.txt").is_file()
        n = g.number_of_nodes()
        for method in methods:
            slug = f"{method}_ms"
            skip = should_skip(method, n)
            if skip:
                rows.append(Row(slug, objective_for(method), graph, has_gt, *[""] * 9, skip))
                continue
            part_path = BENCH / slug / graph / "partitions.txt"
            try:
                seeds = [SEED] if method in DETERMINISTIC_METHODS else list(range(SEED, SEED + n_seeds))
                memberships: list[list[int]] = []
                total_t = 0.0
                for s in seeds:
                    mem, elapsed = run_partition(method, g, s, seeded=True)
                    memberships.append(mem)
                    total_t += elapsed
                write_partition(part_path, memberships[0])
                nmi_m, nmi_s, ami_m, ami_s = eval_stochastic_metrics(graph, memberships)
                rows.append(
                    row_from_part(slug, graph, part_path, BASELINE_SIM_ARGS, f"{total_t / len(seeds):.4f}", "ok",
                                  nmi_std=nmi_s, ami_std=ami_s, override_nmi=nmi_m, override_ami=ami_m)
                )
            except Exception as exc:
                rows.append(Row(slug, objective_for(method), graph, has_gt, *[""] * 9, f"run_error:{exc}"))
        print(f"  {graph}: ok", flush=True)
    write_csv(rows, csv_path)
    print(f"Wrote {csv_path} ({len(rows)} rows; NMI/AMI médios de {n_seeds} sementes nos estocásticos)")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rodada", default=DEFAULT_RODADA, help=f"rodada de results/ (default {DEFAULT_RODADA})")
    ap.add_argument("--variantes", default=DEFAULT_OUR_VARIANTS, help=f"default {DEFAULT_OUR_VARIANTS}")
    ap.add_argument("--grafos", help="nomes de Tests/ ou grupos do tcc.py, separados por vírgula (default: todos)")
    ap.add_argument("--csv", type=Path, default=CSV_OUT, help=f"CSV de saída (default {CSV_OUT})")
    ap.add_argument("--sem-tex", action="store_true", help="não regravar as tabelas .tex")
    ap.add_argument("--sim-baselines", default="", help='flags do sim para os baselines (ex. "--S2"; default: variante default)')
    ap.add_argument("--chute", help="RODADA:VARIANTE: só o estudo do chute inicial (DEC-047)")
    ap.add_argument("--cpm", help="lista de γ separados por vírgula: só o Leiden-CPM (DEC-049)")
    ap.add_argument("--sementes", type=int, default=N_STOCHASTIC, help=f"sementes no modo --chute (default {N_STOCHASTIC})")
    ap.add_argument("--multisementes", help="lista de métodos (Louvain,Leiden_Q,Infomap,LabelPropagation,"
                                            "Walktrap,GreedyModularity): todos com --sementes sementes (DEC-050)")
    args = ap.parse_args()
    BASELINE_SIM_ARGS.extend(args.sim_baselines.split())
    if args.multisementes:
        sys.path.insert(0, str(ROOT / "scripts"))
        import tcc
        if not args.grafos:
            print("--multisementes exige --grafos", file=sys.stderr)
            return 1
        methods = [x.strip() for x in args.multisementes.split(",") if x.strip()]
        return run_multiseed_mode(methods, [g.name for g in tcc.resolve_graphs(args.grafos)], args.sementes,
                                  args.csv)
    if args.chute:
        sys.path.insert(0, str(ROOT / "scripts"))
        import tcc
        if not args.grafos:
            print("--chute exige --grafos", file=sys.stderr)
            return 1
        return run_chute_mode(args.chute, [g.name for g in tcc.resolve_graphs(args.grafos)], args.sementes,
                              args.csv)
    if args.cpm:
        sys.path.insert(0, str(ROOT / "scripts"))
        import tcc
        if not args.grafos:
            print("--cpm exige --grafos", file=sys.stderr)
            return 1
        gammas = [float(x) for x in args.cpm.split(",") if x.strip()]
        return run_cpm_mode(gammas, [g.name for g in tcc.resolve_graphs(args.grafos)], args.sementes, args.csv)
    sys.path.insert(0, str(ROOT / "scripts"))
    ours = our_methods(args.rodada, args.variantes)
    table_methods = TABLE_METHODS + tuple(slug for slug, _, _ in ours)

    for exe in ("sim", "eval_nmi"):
        if not (ROOT / exe).is_file():
            print(f"Compile {exe} first: make", file=sys.stderr)
            return 1

    graphs = discover_graphs()
    if args.grafos:
        import tcc
        graphs = [g.name for g in tcc.resolve_graphs(args.grafos)]
    if not graphs:
        print("No graphs in Tests/", file=sys.stderr)
        return 1

    rows: list[Row] = []

    for graph in graphs:
        g = load_dense_graph(TESTS / graph / "edges.txt")
        n = g.number_of_nodes()
        in_main = graph in MAIN_GRAPHS

        # Single-seed baselines (full Tests/)
        for method in (
            "Louvain",
            "Leiden_Q",
            "Infomap",
            "LabelPropagation",
            "GreedyModularity",
            "Walktrap",
        ):
            skip = should_skip(method, n)
            if skip:
                rows.append(
                    Row(
                        method,
                        objective_for(method),
                        graph,
                        (TESTS / graph / "communities.txt").is_file(),
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        skip,
                    )
                )
                continue
            part_path = BENCH / method / graph / "partitions.txt"
            try:
                mem, elapsed = run_partition(method, g, SEED)
                write_partition(part_path, mem)
                rows.append(row_from_part(method, graph, part_path, BASELINE_SIM_ARGS, f"{elapsed:.4f}", "ok"))
            except Exception as exc:
                rows.append(
                    Row(
                        method,
                        objective_for(method),
                        graph,
                        (TESTS / graph / "communities.txt").is_file(),
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        f"run_error:{exc}",
                    )
                )

        # CPM sweep (main benchmarks only)
        if in_main:
            for gamma in CPM_GAMMAS:
                slug = cpm_slug(gamma)
                part_path = BENCH / slug / graph / "partitions.txt"
                try:
                    mem, elapsed = run_partition(slug, g, SEED, gamma=gamma)
                    write_partition(part_path, mem)
                    rows.append(row_from_part(slug, graph, part_path, BASELINE_SIM_ARGS, f"{elapsed:.4f}", "ok"))
                except Exception as exc:
                    rows.append(
                        Row(
                            slug,
                            objective_for(slug),
                            graph,
                            (TESTS / graph / "communities.txt").is_file(),
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            f"run_error:{exc}",
                        )
                    )

        # 10-seed Louvain / Leiden (main benchmarks only)
        if in_main:
            for base, out_name in (("Louvain", "Louvain_10s"), ("Leiden_Q", "Leiden_Q_10s")):
                part_path = BENCH / out_name / graph / "partitions.txt"
                try:
                    memberships: list[list[int]] = []
                    total_t = 0.0
                    rep_mem: list[int] | None = None
                    for s in range(SEED, SEED + N_STOCHASTIC):
                        mem, elapsed = run_partition(base, g, s)
                        memberships.append(mem)
                        total_t += elapsed
                        if s == SEED:
                            rep_mem = mem
                    assert rep_mem is not None
                    write_partition(part_path, rep_mem)
                    nmi_m, nmi_s, ami_m, ami_s = eval_stochastic_metrics(graph, memberships)
                    r = row_from_part(
                        out_name,
                        graph,
                        part_path,
                        BASELINE_SIM_ARGS,
                        f"{total_t:.4f}",
                        "ok",
                        nmi_std=nmi_s,
                        ami_std=ami_s,
                        override_nmi=nmi_m,
                        override_ami=ami_m,
                    )
                    rows.append(r)
                except Exception as exc:
                    rows.append(
                        Row(
                            out_name,
                            objective_for(out_name),
                            graph,
                            (TESTS / graph / "communities.txt").is_file(),
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            "",
                            f"run_error:{exc}",
                        )
                    )

        for slug, base_dir, sim_extra in ours:
            part_path = base_dir / graph / "partitions.txt"
            if not part_path.is_file():
                rows.append(
                    Row(
                        slug,
                        objective_for(slug),
                        graph,
                        (TESTS / graph / "communities.txt").is_file(),
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "",
                        "missing_partition",
                    )
                )
                continue
            rows.append(row_from_part(slug, graph, part_path, sim_extra, "", "ok"))

    write_csv(rows, args.csv)
    print(f"Wrote {args.csv} ({len(rows)} rows)")
    if args.sem_tex:
        return 0
    write_tex_table(
        rows,
        TEX_NMI,
        "nmi",
        "NMI ($2I/(H_X+H_Y)$, \\texttt{eval\\_nmi}) — Celegans omitido (GT pseudo-modularidade).",
        "tab:sota-nmi",
        table_methods,
    )
    write_tex_table(
        rows,
        TEX_AMI,
        "ami",
        "AMI (sklearn, ajustada ao acaso) — mesmos grafos.",
        "tab:sota-ami",
        table_methods,
    )
    print(f"Wrote {TEX_NMI} and {TEX_AMI}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
