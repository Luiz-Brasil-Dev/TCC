#!/usr/bin/env python3
"""Ferramenta única de execução e comparação de experimentos do particionador.

Uma *rodada* é um conjunto de execuções do ./optim gravado em results/<rodada>/:

    results/<rodada>/
        manifest.json            parâmetros, modo (fast/debug), commit, histórico de invocações
        summary.csv              uma linha por (variante, grafo) — gerado a partir dos metrics.json
        <P1A1I1S1>/<grafo>/      partitions.txt, vertex_ids.txt, metrics.json, optim_stdout.txt, …

Comandos:
    tcc.py run      --rodada R [--grafos …] [--P 1,2 --A 1,2,3 --I 1,2,3 --S 1,2 | --variantes … |
                    --todas-variantes] [--debug] [--plots] [-j N] [--continuar] [--timeout S]
    tcc.py compare  R1 R2 [--out diff.csv]    partições bit a bit + métricas; exit 1 se diferir
    tcc.py list                               rodadas existentes
    tcc.py resumo   R                         regenera summary.csv a partir dos metrics.json
    tcc.py gerar-anel --nome X --cliques N --tamanho s (--emparelhado k | --aleatorio e | --triangulos t)
                                              [--semente S]
    tcc.py permutar --grafo X [--copias 10]   cópias com rótulos permutados (Tests/X-p1…)
                                              anel de cliques sem triângulos entre cliques (Tests/X/)
    tcc.py gerar-lfr  --nome X --n N [--mu …]  LFR do networkx (parâmetros da curva de escala) em Tests/X/

Só usa a biblioteca padrão; AMI/ARI são calculados se scikit-learn estiver instalado.
Documentação: docs/experimentos.md. Decisões: docs/decisoes.md (DEC-024 a DEC-027).
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import hashlib
import itertools
import json
import os
import random
import re
import shlex
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "Tests"
RESULTS = ROOT / "results"
OPTIM = ROOT / "optim"
SIM = ROOT / "sim"
EVAL_NMI = ROOT / "eval_nmi"
PLOT = ROOT / "plot_partition.py"

AXES = {"P": (1, 2), "A": (1, 2, 3, 4, 5, 6), "I": (1, 2, 3, 4, 5, 6), "S": (1, 2, 3)}
DEFAULT_VARIANT = "P1A1I1S1"
CODE_RE = re.compile(r"^P([12])A([1-6])I([1-6])S([123])$")

# Grupos de grafos (nomes de pastas em Tests/).
GROUPS: dict[str, list[str]] = {
    # Os 10 benchmarks das tabelas SOTA.
    "principais": ["Karate", "Football", "Dolphins", "Polbooks", "LFR1", "LFR2", "LFR3", "LFR4",
                   "Email-Eu-core", "Polblogs"],
    # Regressão rápida (~10 s para as 36 variantes).
    "rapido": ["Karate", "Dolphins", "LFR1", "LFR3", "LFR4", "F1", "F3", "F10", "F11", "F12", "F17",
               "F20", "F22", "F24", "Polbooks", "Football"],
    # Grafos reais maiores, em ordem crescente de n (DEC-031).
    "reais_grandes": ["Cora", "AmazonPhoto", "LastFMAsia", "AmazonComputers", "CoauthorCS", "PubMed",
                      "CoauthorPhysics", "OgbnArxiv"],
    # Anéis de cliques com ligações entre cliques que não formam triângulo (Prioridade 5 da ata;
    # gerados com `tcc.py gerar-anel`, parâmetros em docs/prioridades/p5_aneis_sem_triangulo.md).
    # Curva de escala em LFR (Prioridade 2 da ata; `tcc.py gerar-lfr`, μ = 0,1).
    "lfr_escala": ["LFR-E1k", "LFR-E2k", "LFR-E4k", "LFR-E8k", "LFR-E16k", "LFR-E32k", "LFR-E64k"],
    # DEC-050: anéis com pontes triangulares entre cliques vizinhas (`tcc.py gerar-anel --triangulos`).
    "aneis_t": ["AnelT-K5-t1", "AnelT-K5-t2", "AnelT-K6-t1", "AnelT-K6-t2", "AnelT-K6-t3"],
    # DEC-050: curva AMI × μ (n = 1.000, parâmetros da curva de escala, 5 realizações por μ).
    "lfr_mu": [f"LFR-M{m}-s{r}" for m in range(1, 9) for r in range(1, 6)],
    "aneis_st": ["AnelST-E1", "AnelST-E2", "AnelST-E3", "AnelST-E5", "AnelST-A1", "AnelST-A2", "AnelST-A3",
                 "AnelST-G-E6", "AnelST-G-A2"],
}

SUMMARY_FIELDS = ["variante", "P", "A", "I", "S", "grafo", "modo", "status", "segundos", "n", "K",
                  "Q", "integridade", "atratividade", "twins", "nmi", "ami", "ari", "data"]


# --------------------------------------------------------------------------- variantes / grafos

def parse_code(code: str) -> dict[str, int]:
    m = CODE_RE.match(code)
    if not m:
        raise ValueError(f"código de variante inválido: {code!r} (esperado ex. P1A1I1S1)")
    return dict(zip("PAIS", (int(x) for x in m.groups())))


def code_flags(code: str) -> list[str]:
    v = parse_code(code)
    return [f"--{axis}{v[axis]}" for axis in "PAIS"]


def short_code(code: str) -> str:
    """P1A1I1S1 → A1I1 (omite P e S quando default); usado nos rótulos das tabelas SOTA."""
    v = parse_code(code)
    s = f"A{v['A']}I{v['I']}"
    if v["P"] != 1:
        s = f"P{v['P']}" + s
    if v["S"] != 1:
        s += f"S{v['S']}"
    return s


def expand_variants(args: argparse.Namespace) -> list[str]:
    if args.variantes:
        codes = [c.strip().upper() for c in args.variantes.split(",") if c.strip()]
        for c in codes:
            try:
                parse_code(c)
            except ValueError as exc:
                raise SystemExit(str(exc)) from None
        return codes
    choices = {}
    for axis in "PAIS":
        raw = getattr(args, axis)
        if args.todas_variantes and raw is None:
            choices[axis] = AXES[axis]
        elif raw is None:
            choices[axis] = (int(DEFAULT_VARIANT[DEFAULT_VARIANT.index(axis) + 1]),)
        else:
            vals = tuple(int(x) for x in raw.split(","))
            bad = [x for x in vals if x not in AXES[axis]]
            if bad:
                raise SystemExit(f"--{axis}: valores inválidos {bad}; permitidos {AXES[axis]}")
            choices[axis] = vals
    return [f"P{p}A{a}I{i}S{s}" for p, a, i, s in
            itertools.product(choices["P"], choices["A"], choices["I"], choices["S"])]


@dataclass(frozen=True)
class Graph:
    name: str
    edges: Path
    gt: Path | None


def all_test_graphs() -> list[str]:
    return sorted(p.name for p in TESTS.iterdir() if (p / "edges.txt").is_file()) if TESTS.is_dir() else []


def resolve_graphs(spec: str) -> list[Graph]:
    names: list[str] = []
    out: list[Graph] = []
    for tok in (t.strip() for t in spec.split(",") if t.strip()):
        if tok == "todos":
            names += all_test_graphs()
        elif tok == "sinteticos":
            names += [g for g in all_test_graphs() if re.match(r"^F\d", g)]
        elif tok in GROUPS:
            names += GROUPS[tok]
        elif "/" in tok:
            d = Path(tok).resolve()
            if d.is_file():
                d = d.parent
            if not (d / "edges.txt").is_file():
                raise SystemExit(f"Sem edges.txt em {d}")
            gt = d / "communities.txt"
            out.append(Graph(d.name, d / "edges.txt", gt if gt.is_file() else None))
        else:
            names.append(tok)
    for name in dict.fromkeys(names):
        d = TESTS / name
        if not (d / "edges.txt").is_file():
            raise SystemExit(f"Grafo desconhecido: {name} (sem Tests/{name}/edges.txt)")
        gt = d / "communities.txt"
        out.append(Graph(name, d / "edges.txt", gt if gt.is_file() else None))
    if not out:
        raise SystemExit("Nenhum grafo selecionado.")
    return out


# --------------------------------------------------------------------------- métricas

def read_membership(path: Path) -> list[int]:
    """Mesma regra de reader.c: 2 colunas `índice comunidade` ou legado (1 coluna)."""
    pairs: dict[int, int] = {}
    legacy: list[int] = []
    for line in path.read_text(encoding="utf-8").splitlines():
        s = line.split("#", 1)[0].split()
        if not s:
            continue
        if len(s) >= 2:
            pairs[int(s[0])] = int(s[1])
        else:
            legacy.append(int(s[0]))
    if pairs:
        return [pairs[i] for i in range(max(pairs) + 1)]
    return legacy


def _num(pattern: str, text: str) -> str:
    m = re.search(pattern, text)
    return m.group(1) if m else ""


_AVISO_SKLEARN = False


def evaluate_partition(graph: Graph, part: Path, code: str) -> dict[str, str]:
    """Q, σ, τ, twins (sim), NMI (eval_nmi), AMI/ARI (sklearn, se disponível), K e n."""
    v = parse_code(code)
    out: dict[str, str] = {}
    proc = subprocess.run([str(SIM), str(graph.edges), str(part), f"--A{v['A']}", f"--S{v['S']}"],
                          capture_output=True, text=True, cwd=ROOT)
    if proc.returncode == 0:
        out["Q"] = _num(r"Modularity:\s*(\S+)", proc.stdout)
        out["integridade"] = _num(r"Integrity:\s*(\S+)", proc.stdout)
        out["atratividade"] = _num(r"Attractivity:\s*(\S+)", proc.stdout)
        out["twins"] = _num(r"Twins:\s*(\S+)", proc.stdout)
    mem = read_membership(part)
    out["n"] = str(len(mem))
    out["K"] = str(len(set(mem)))
    if graph.gt:
        nmi = subprocess.run([str(EVAL_NMI), str(graph.gt), str(part)], capture_output=True, text=True, cwd=ROOT)
        out["nmi"] = _num(r"NMI:\s*(\S+)", nmi.stdout) if nmi.returncode == 0 else ""
        try:
            from sklearn.metrics import adjusted_mutual_info_score, adjusted_rand_score
        except ImportError:
            global _AVISO_SKLEARN
            if not _AVISO_SKLEARN:
                print("AVISO: sklearn ausente — AMI/ARI não calculados (use .venv/bin/python).", file=sys.stderr)
                _AVISO_SKLEARN = True
        else:
            gt_mem = read_membership(graph.gt)
            if len(gt_mem) == len(mem):
                out["ami"] = f"{adjusted_mutual_info_score(gt_mem, mem):.8f}"
                out["ari"] = f"{adjusted_rand_score(gt_mem, mem):.8f}"
    return out


# --------------------------------------------------------------------------- rodadas

def rodada_dir(name: str) -> Path:
    if not re.match(r"^[A-Za-z0-9_.-]+$", name):
        raise SystemExit(f"Nome de rodada inválido: {name!r} (use letras, números, _ . -)")
    return RESULTS / name


def git_info() -> dict[str, str]:
    def git(*a: str) -> str:
        p = subprocess.run(["git", *a], capture_output=True, text=True, cwd=ROOT)
        return p.stdout.strip() if p.returncode == 0 else ""
    dirty = subprocess.run(["git", "diff", "--quiet", "HEAD", "--", "*.c", "*.h", "Makefile"], cwd=ROOT).returncode != 0
    return {"commit": git("rev-parse", "--short", "HEAD"), "codigo_alterado_sem_commit": dirty}


def file_sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()[:16] if path.is_file() else ""


def load_manifest(d: Path) -> dict:
    p = d / "manifest.json"
    return json.loads(p.read_text(encoding="utf-8")) if p.is_file() else {}


def save_manifest(d: Path, manifest: dict) -> None:
    (d / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def now_iso() -> str:
    return dt.datetime.now().astimezone().isoformat(timespec="seconds")


def write_metrics(run_dir: Path, metrics: dict) -> None:
    (run_dir / "metrics.json").write_text(json.dumps(metrics, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def rebuild_summary(d: Path) -> int:
    rows = []
    for mpath in sorted(d.glob("*/*/metrics.json")):
        m = json.loads(mpath.read_text(encoding="utf-8"))
        rows.append({k: m.get(k, "") for k in SUMMARY_FIELDS})
    rows.sort(key=lambda r: (r["variante"], r["grafo"]))
    with (d / "summary.csv").open("w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=SUMMARY_FIELDS)
        w.writeheader()
        w.writerows(rows)
    return len(rows)


def load_summary(rodada: str) -> dict[tuple[str, str], dict]:
    """(variante, grafo) → linha do summary.csv. Usado também pelos scripts SOTA."""
    p = rodada_dir(rodada) / "summary.csv"
    if not p.is_file():
        raise SystemExit(f"Rodada sem summary.csv: {p}")
    with p.open(encoding="utf-8") as f:
        return {(r["variante"], r["grafo"]): r for r in csv.DictReader(f)}


def partition_path(rodada: str, code: str, graph: str) -> Path:
    return rodada_dir(rodada) / code / graph / "partitions.txt"


def plot(edges: Path, part: Path, png: Path, title: str) -> None:
    py = ROOT / ".venv/bin/python"
    exe = str(py) if py.is_file() else "python3"
    subprocess.run([exe, str(PLOT), str(edges), str(part), "-o", str(png), "--title", title],
                   cwd=ROOT, capture_output=True, env={**os.environ, "MPLBACKEND": "Agg"})


def run_one(graph: Graph, code: str, d: Path, mode: str, plots: bool, timeout: float | None,
            optim_args: list[str] | None = None) -> dict:
    run_dir = d / code / graph.name
    run_dir.mkdir(parents=True, exist_ok=True)
    cmd = [str(OPTIM), str(graph.edges), str(run_dir), *code_flags(code), *(optim_args or [])]
    if mode == "debug":
        cmd.append("--debug")
    v = parse_code(code)
    metrics = {"variante": code, **{k: str(v[k]) for k in "PAIS"}, "grafo": graph.name, "modo": mode,
               "data": now_iso(), "comando": " ".join(cmd), "edges": str(graph.edges),
               "ground_truth": str(graph.gt) if graph.gt else ""}
    t0 = time.perf_counter()
    try:
        # cwd = raiz: o optim --debug chama ./eval_nmi e plot_partition.py relativos à cwd.
        proc = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT, timeout=timeout)
        metrics["status"] = "ok" if proc.returncode == 0 else f"erro:{proc.returncode}"
        (run_dir / "optim_stdout.txt").write_text(proc.stdout, encoding="utf-8")
        if proc.stderr:
            (run_dir / "optim_stderr.txt").write_text(proc.stderr, encoding="utf-8")
    except subprocess.TimeoutExpired:
        metrics["status"] = "timeout"
    metrics["segundos"] = f"{time.perf_counter() - t0:.3f}"
    part = run_dir / "partitions.txt"
    if metrics["status"] == "ok" and part.is_file():
        metrics.update(evaluate_partition(graph, part, code))
        if plots:
            plot(graph.edges, part, run_dir / "partitions.png", f"{graph.name} {code}")
            if graph.gt:
                plot(graph.edges, graph.gt, run_dir / "communities.png", f"{graph.name} (GT)")
    write_metrics(run_dir, metrics)
    return metrics


# --------------------------------------------------------------------------- comandos

def cmd_run(args: argparse.Namespace) -> int:
    for exe in (OPTIM, SIM, EVAL_NMI):
        if not exe.is_file():
            raise SystemExit(f"Falta {exe.name}: rode `make` na raiz.")
    codes = expand_variants(args)
    graphs = resolve_graphs(args.grafos)
    mode = "debug" if args.debug else "fast"
    d = rodada_dir(args.rodada)
    optim_args = shlex.split(args.optim_args) if args.optim_args else []

    manifest = load_manifest(d)
    if manifest and manifest.get("invocacoes") and manifest["invocacoes"][0].get("optim_args", []) != optim_args:
        raise SystemExit(f"A rodada {args.rodada} usou --optim-args diferentes; não misturar.")
    if manifest and not args.continuar:
        raise SystemExit(f"A rodada {args.rodada} já existe. Use --continuar para acrescentar/retomar, "
                         "ou escolha outro nome.")
    if manifest and manifest.get("modo") != mode:
        raise SystemExit(f"A rodada {args.rodada} é modo {manifest.get('modo')}; não misturar com {mode}.")
    d.mkdir(parents=True, exist_ok=True)
    if not manifest:
        manifest = {"rodada": args.rodada, "modo": mode, "criada": now_iso(), "legado": False,
                    "descricao": args.descricao or "", "invocacoes": []}
    manifest["invocacoes"].append({
        "data": now_iso(), "comando": " ".join(sys.argv), **git_info(),
        "optim_sha256": file_sha256(OPTIM), "variantes": codes, "grafos": [g.name for g in graphs],
        "optim_args": optim_args,
    })
    save_manifest(d, manifest)

    todo = []
    for code in codes:
        for g in graphs:
            if args.continuar and (d / code / g.name / "metrics.json").is_file():
                continue
            todo.append((g, code))
    total = len(codes) * len(graphs)
    print(f"Rodada {args.rodada} ({mode}): {len(codes)} variante(s) × {len(graphs)} grafo(s) = {total}; "
          f"a executar {len(todo)}.")

    failures = 0
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futures = {pool.submit(run_one, g, c, d, mode, args.plots, args.timeout, optim_args): (g, c) for g, c in todo}
        for i, fut in enumerate(as_completed(futures), 1):
            m = fut.result()
            ok = m["status"] == "ok"
            failures += not ok
            nmi = f" NMI={float(m['nmi']):.3f}" if m.get("nmi") else ""
            print(f"[{i}/{len(todo)}] {m['variante']} {m['grafo']}: {m['status']} "
                  f"{float(m['segundos']):.1f}s K={m.get('K', '?')} Q={m.get('Q', '?')}{nmi}", flush=True)

    n = rebuild_summary(d)
    print(f"summary.csv: {n} linha(s) — {d / 'summary.csv'}")
    return 1 if failures else 0


def cmd_compare(args: argparse.Namespace) -> int:
    a, b = load_summary(args.a), load_summary(args.b)
    common = sorted(set(a) & set(b))
    only_a, only_b = sorted(set(a) - set(b)), sorted(set(b) - set(a))
    diff_rows = []
    same = 0
    for key in common:
        pa, pb = partition_path(args.a, *key), partition_path(args.b, *key)
        identical = pa.is_file() and pb.is_file() and pa.read_bytes() == pb.read_bytes()
        same += identical
        if not identical:
            ra, rb = a[key], b[key]
            row = {"variante": key[0], "grafo": key[1]}
            for f in ("status", "K", "nmi", "Q", "twins"):
                row[f"{f}_a"], row[f"{f}_b"] = ra.get(f, ""), rb.get(f, "")
            diff_rows.append(row)

    print(f"{args.a} × {args.b}: {len(common)} pares em comum, {same} partições idênticas, "
          f"{len(diff_rows)} diferentes; só em {args.a}: {len(only_a)}, só em {args.b}: {len(only_b)}.")
    for r in diff_rows[: args.max]:
        print(f"  ≠ {r['variante']} {r['grafo']}: K {r['K_a']}→{r['K_b']}  NMI {r['nmi_a']}→{r['nmi_b']}  "
              f"Q {r['Q_a']}→{r['Q_b']}  twins {r['twins_a']}→{r['twins_b']}")
    if len(diff_rows) > args.max:
        print(f"  … mais {len(diff_rows) - args.max} (use --out para a lista completa)")
    if args.out and diff_rows:
        with open(args.out, "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fieldnames=list(diff_rows[0]))
            w.writeheader()
            w.writerows(diff_rows)
        print(f"Diferenças: {args.out}")
    return 1 if diff_rows else 0


def cmd_list(_: argparse.Namespace) -> int:
    if not RESULTS.is_dir():
        print("Nenhuma rodada (results/ não existe).")
        return 0
    for d in sorted(p for p in RESULTS.iterdir() if p.is_dir()):
        m = load_manifest(d)
        if not m:
            continue
        n = sum(1 for _ in d.glob("*/*/metrics.json"))
        codes = sorted({p.parent.parent.name for p in d.glob("*/*/metrics.json")})
        tag = " [legado]" if m.get("legado") else ""
        print(f"{d.name:28s} {m.get('modo', '?'):5s} {n:5d} execuções  {len(codes)} variante(s)  "
              f"criada {m.get('criada', '?')[:10]}{tag}")
        if m.get("descricao"):
            print(f"{'':28s} {m['descricao']}")
    return 0


def cmd_resumo(args: argparse.Namespace) -> int:
    d = rodada_dir(args.rodada)
    if args.recalcular:
        n = 0
        for mpath in sorted(d.glob("*/*/metrics.json")):
            m = json.loads(mpath.read_text(encoding="utf-8"))
            part = mpath.parent / "partitions.txt"
            if m.get("status") != "ok" or not part.is_file() or not m.get("edges"):
                continue
            gt = Path(m["ground_truth"]) if m.get("ground_truth") else None
            m.update(evaluate_partition(Graph(m["grafo"], Path(m["edges"]), gt), part, m["variante"]))
            write_metrics(mpath.parent, m)
            n += 1
        print(f"{n} partição(ões) reavaliada(s) (Q, σ, τ, Ω, NMI, AMI, ARI)")
    print(f"{rebuild_summary(d)} linha(s) em {d / 'summary.csv'}")
    return 0


def cmd_gerar_anel(args: argparse.Namespace) -> int:
    """N cliques K_s; arestas extras só entre cliques diferentes e só se não criarem triângulo
    (os extremos não podem ter vizinho em comum). GT = a clique de cada vértice."""
    rng = random.Random(args.semente)
    N, s = args.cliques, args.tamanho
    n = N * s
    adj: list[set[int]] = [set() for _ in range(n)]
    edges: list[tuple[int, int]] = []

    def add(u: int, v: int) -> None:
        adj[u].add(v)
        adj[v].add(u)
        edges.append((min(u, v), max(u, v)))

    def livre(u: int, v: int) -> bool:
        return u // s != v // s and v not in adj[u] and not (adj[u] & adj[v])

    for c in range(N):
        for i in range(s):
            for j in range(i + 1, s):
                add(c * s + i, c * s + j)
    n_int = len(edges)
    if args.triangulos is not None:
        # DEC-050: t pontes triangulares entre cada clique c e a seguinte: o vértice j de c liga-se aos
        # vértices 2j e 2j+1 de c+1, formando exatamente um triângulo cruzado por ponte.
        t = args.triangulos
        if N < 4 or not 1 <= t or 2 * t > s:
            raise SystemExit("--triangulos exige N ≥ 4 e 1 ≤ t ≤ s/2")
        for c in range(N):
            d_ = (c + 1) % N
            for j in range(t):
                add(c * s + j, d_ * s + 2 * j)
                add(c * s + j, d_ * s + 2 * j + 1)
    elif args.emparelhado is not None:
        if N < 4 or not 1 <= args.emparelhado <= s:
            raise SystemExit("--emparelhado exige N ≥ 4 e 1 ≤ k ≤ s")
        for c in range(N):
            dest = rng.sample(range(s), s)
            for j in range(args.emparelhado):
                u, v = c * s + j, ((c + 1) % N) * s + dest[j]
                if not livre(u, v):
                    raise SystemExit(f"ligação {u}-{v} formaria triângulo")
                add(u, v)
    else:
        ordem = list(range(n))
        for _ in range(args.aleatorio):
            rng.shuffle(ordem)
            for u in ordem:
                for _tent in range(1000):
                    v = rng.randrange(n)
                    if livre(u, v):
                        add(u, v)
                        break
    # Conferência: os únicos triângulos são os de dentro das cliques.
    tri = sum(len(adj[u] & adj[v]) for u, v in edges) // 3
    esperado = N * s * (s - 1) * (s - 2) // 6 + (N * args.triangulos if args.triangulos else 0)
    if tri != esperado:
        raise SystemExit(f"triângulos {tri} != {esperado} (há triângulo entre cliques)")
    d = TESTS / args.nome
    d.mkdir(parents=True, exist_ok=True)
    (d / "edges.txt").write_text("".join(f"{u} {v}\n" for u, v in sorted(edges)), encoding="utf-8")
    (d / "communities.txt").write_text("".join(f"{v // s}\n" for v in range(n)), encoding="utf-8")
    ext = len(edges) - n_int
    params = {"cliques": N, "tamanho": s, "emparelhado": args.emparelhado, "aleatorio": args.aleatorio,
              "triangulos": args.triangulos,
              "semente": args.semente, "n": n, "m": len(edges), "m_entre_cliques": ext,
              "mu": round(2 * ext / (2 * len(edges)), 4), "triangulos_total": tri}
    (d / "gerador.json").write_text(json.dumps(params, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"{args.nome}: n={n} m={len(edges)} entre cliques={ext} μ={params['mu']} triângulos={tri} → {d}")
    return 0


def cmd_permutar(args: argparse.Namespace) -> int:
    """DEC-050: cópias de um grafo com os rótulos dos vértices permutados ao acaso (Tests/<grafo>-p<i>/).
    O particionador renumera os vértices pela ordem dos rótulos, e os desempates dependem dessa ordem;
    as cópias medem a sensibilidade do método determinístico à numeração."""
    src = TESTS / args.grafo
    pairs = []
    for line in (src / "edges.txt").read_text(encoding="utf-8").split("\n"):
        tok = line.split()
        if len(tok) >= 2:
            pairs.append((int(tok[0]), int(tok[1])))
    ids = sorted({u for e in pairs for u in e})
    rank = {v: i for i, v in enumerate(ids)}
    gt = read_membership(src / "communities.txt")  # rótulo por índice denso (ordem dos rótulos)
    if len(gt) != len(ids):
        raise SystemExit(f"communities.txt com {len(gt)} rótulos, grafo com {len(ids)} vértices")
    for i in range(1, args.copias + 1):
        rng = random.Random(args.semente + i)
        perm = list(range(len(ids)))
        rng.shuffle(perm)
        d = TESTS / f"{args.grafo}-p{i}"
        d.mkdir(parents=True, exist_ok=True)
        edges = sorted((min(perm[rank[u]], perm[rank[v]]), max(perm[rank[u]], perm[rank[v]])) for u, v in pairs)
        (d / "edges.txt").write_text("".join(f"{u} {v}\n" for u, v in edges), encoding="utf-8")
        new_gt = [""] * len(ids)
        for old_i, lab in enumerate(gt):
            new_gt[perm[old_i]] = lab
        (d / "communities.txt").write_text("".join(f"{x}\n" for x in new_gt), encoding="utf-8")
        (d / "gerador.json").write_text(json.dumps({"origem": args.grafo, "permutacao": i,
                                                    "semente": args.semente + i}, ensure_ascii=False) + "\n",
                                        encoding="utf-8")
    print(f"{args.grafo}: {args.copias} cópias permutadas em Tests/{args.grafo}-p1…p{args.copias}")
    return 0


def cmd_gerar_lfr(args: argparse.Namespace) -> int:
    """LFR (networkx) com os parâmetros da curva de escala de docs/desempenho.md; GT no espaço denso."""
    import networkx as nx
    t0 = time.perf_counter()
    g = nx.LFR_benchmark_graph(args.n, args.tau1, args.tau2, args.mu, average_degree=args.grau,
                               max_degree=args.grau_max, min_community=args.com_min,
                               max_community=args.com_max, seed=args.semente)
    g.remove_edges_from(nx.selfloop_edges(g))
    nodes = sorted(v for v in g.nodes if g.degree(v) > 0)
    rank = {v: i for i, v in enumerate(nodes)}
    label: dict[frozenset, int] = {}
    memb = []
    for v in nodes:
        c = frozenset(g.nodes[v]["community"])
        memb.append(label.setdefault(c, len(label)))
    d = TESTS / args.nome
    d.mkdir(parents=True, exist_ok=True)
    edges = sorted((min(rank[u], rank[v]), max(rank[u], rank[v])) for u, v in g.edges if u in rank and v in rank)
    (d / "edges.txt").write_text("".join(f"{u} {v}\n" for u, v in edges), encoding="utf-8")
    (d / "communities.txt").write_text("".join(f"{c}\n" for c in memb), encoding="utf-8")
    params = {"gerador": "networkx.LFR_benchmark_graph", "n_pedido": args.n, "tau1": args.tau1, "tau2": args.tau2,
              "mu": args.mu, "grau_medio": args.grau, "grau_max": args.grau_max, "com_min": args.com_min,
              "com_max": args.com_max, "semente": args.semente, "n": len(nodes), "m": len(edges),
              "K": len(label), "segundos_geracao": round(time.perf_counter() - t0, 1)}
    (d / "gerador.json").write_text(json.dumps(params, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"{args.nome}: n={len(nodes)} m={len(edges)} K={len(label)} ({params['segundos_geracao']} s) → {d}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)

    r = sub.add_parser("run", help="executa o optim e grava a rodada")
    r.add_argument("--rodada", required=True, help="nome da rodada (pasta em results/)")
    r.add_argument("--grafos", default="principais",
                   help="lista separada por vírgulas: nomes de Tests/, grupos (principais, rapido, sinteticos, "
                        "todos) ou caminhos de pastas com edges.txt (default: principais)")
    for axis in "PAIS":
        r.add_argument(f"--{axis}", default=None, help=f"valores do eixo {axis}, ex. 1,2 (default: o de {DEFAULT_VARIANT})")
    r.add_argument("--variantes", help="lista explícita de códigos, ex. P1A1I1S1,P1A3I2S1 (ignora --P/--A/--I/--S)")
    r.add_argument("--todas-variantes", action="store_true", help="todas as 36 combinações (eixos não fixados)")
    r.add_argument("--debug", action="store_true", help="optim --debug (arquivos Fase*, checkpoints, PNGs)")
    r.add_argument("--plots", action="store_true", help="PNG da partição final e do ground truth")
    r.add_argument("-j", "--jobs", type=int, default=1, help="execuções em paralelo (default 1)")
    r.add_argument("--continuar", action="store_true", help="retoma/acrescenta a uma rodada existente")
    r.add_argument("--timeout", type=float, default=None, help="limite em segundos por execução")
    r.add_argument("--descricao", help="texto livre gravado no manifest (só na criação)")
    r.add_argument("--optim-args", help="flags extras repassadas ao optim (ex. \"--cand-vizinhos\"); "
                                        "gravadas no manifest; uma rodada não mistura valores")
    r.set_defaults(func=cmd_run)

    c = sub.add_parser("compare", help="compara duas rodadas")
    c.add_argument("a")
    c.add_argument("b")
    c.add_argument("--out", help="CSV com os pares diferentes")
    c.add_argument("--max", type=int, default=20, help="máximo de diferenças listadas no terminal")
    c.set_defaults(func=cmd_compare)

    sub.add_parser("list", help="lista as rodadas").set_defaults(func=cmd_list)

    s = sub.add_parser("resumo", help="regenera summary.csv de uma rodada")
    s.add_argument("rodada")
    s.add_argument("--recalcular", action="store_true",
                   help="reavalia as partições gravadas (sim, eval_nmi, sklearn) antes de regenerar o resumo")
    s.set_defaults(func=cmd_resumo)

    g = sub.add_parser("gerar-anel", help="gera um anel de cliques sem triângulos entre cliques em Tests/")
    g.add_argument("--nome", required=True)
    g.add_argument("--cliques", type=int, required=True)
    g.add_argument("--tamanho", type=int, required=True)
    modo = g.add_mutually_exclusive_group(required=True)
    modo.add_argument("--emparelhado", type=int, help="k ligações (emparelhamento) entre cada clique e a seguinte")
    modo.add_argument("--aleatorio", type=int, help="cada vértice ganha e ligações para cliques sorteadas")
    modo.add_argument("--triangulos", type=int,
                      help="t pontes triangulares entre cada clique e a seguinte: cada ponte forma um "
                           "triângulo cruzado (DEC-050)")
    g.add_argument("--semente", type=int, default=42)
    g.set_defaults(func=cmd_gerar_anel)

    pm = sub.add_parser("permutar", help="cópias de um grafo com rótulos de vértices permutados (DEC-050)")
    pm.add_argument("--grafo", required=True)
    pm.add_argument("--copias", type=int, default=10)
    pm.add_argument("--semente", type=int, default=1000)
    pm.set_defaults(func=cmd_permutar)

    lf = sub.add_parser("gerar-lfr", help="gera um LFR (networkx) em Tests/ (precisa do .venv)")
    lf.add_argument("--nome", required=True)
    lf.add_argument("--n", type=int, required=True)
    lf.add_argument("--mu", type=float, default=0.1)
    lf.add_argument("--tau1", type=float, default=3.0)
    lf.add_argument("--tau2", type=float, default=1.5)
    lf.add_argument("--grau", type=float, default=10.0, help="grau médio")
    lf.add_argument("--grau-max", type=int, default=50)
    lf.add_argument("--com-min", type=int, default=20)
    lf.add_argument("--com-max", type=int, default=100)
    lf.add_argument("--semente", type=int, default=42)
    lf.set_defaults(func=cmd_gerar_lfr)

    args = ap.parse_args()
    _garantir_sklearn(args)
    return args.func(args)


def _garantir_sklearn(args: argparse.Namespace) -> None:
    """DEC-050: sem sklearn, as rodadas eram gravadas sem AMI/ARI (só um aviso no stderr). Para os
    comandos que avaliam partições, reexecuta com o .venv do repositório; sem ele, aborta."""
    if args.func not in (cmd_run, cmd_resumo) or (args.func is cmd_resumo and not args.recalcular):
        return
    try:
        import sklearn  # noqa: F401
        return
    except ImportError:
        pass
    venv = ROOT / ".venv" / "bin" / "python"
    if venv.is_file() and Path(sys.prefix).resolve() != (ROOT / ".venv").resolve():
        print(f"sklearn ausente em {sys.executable}; reexecutando com {venv}", file=sys.stderr)
        os.execv(str(venv), [str(venv), *sys.argv])
    raise SystemExit("sklearn ausente: AMI/ARI não seriam calculados. Use .venv/bin/python.")


if __name__ == "__main__":
    raise SystemExit(main())
