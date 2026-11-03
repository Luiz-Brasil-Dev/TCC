#!/usr/bin/env python3
"""Gera experiments/comparacao_sota.md e comparacao_sota.tex (NMI, AMI, tempo).

Baselines: experiments/sota_summary.csv (run_sota_baselines.py).
Nosso método: summary.csv de uma rodada de scripts/tcc.py (matriz A×I com P e S fixos):
    generate_comparacao_sota_md.py [--rodada legado_fast_S1] [--P 1] [--S 1]
"""

from __future__ import annotations

import argparse
import csv
import statistics
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import tcc  # noqa: E402

MAIN = [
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
]
COMBOS = [f"A{a}I{i}" for a in (1, 2, 3) for i in (1, 2, 3)]
SOTA = ROOT / "experiments/sota_summary.csv"
OUT_MD = ROOT / "experiments/comparacao_sota.md"
OUT_TEX = ROOT / "experiments/comparacao_sota.tex"
DEFAULT_RODADA = "legado_fast_S1"
RUN_LABEL = ""  # preenchido em main(): "rodada <nome> (P?, S?)"

SOTA_METHODS = [
    ("Louvain_10s", "Louvain (10 seeds)"),
    ("Leiden_Q_10s", "Leiden-Q (10 seeds)"),
    ("GreedyModularity", "Greedy modularity"),
    ("LabelPropagation", "Label propagation"),
    ("Infomap", "Infomap"),
    ("Leiden_CPM_g0_1", "Leiden-CPM γ=0,1"),
    ("Walktrap", "Walktrap"),
]

TIME_GRAPHS = MAIN + ["Celegans", "F22", "F23", "F13", "F16"]

LOCAL_DATA_NOTE = (
    "Cada combinação **A1–A3 × I1–I3** vem de `results/<rodada>/<P?A?I?S?>/<grafo>/partitions.txt` "
    "(ver `docs/variantes.md` e `docs/experimentos.md`). **NMI**, **AMI** e **tempo** vêm do "
    "`summary.csv` da rodada, gerado por `scripts/tcc.py`."
)

LOCAL_VARIANTS: list[tuple[str, str]] = [
    ("A1 × I1 … A3 × I3", "Matriz 3×3 de **atratividade** (A1, A2, A3) × **insularidade** (I1, I2, I3)."),
    ("A1", "η clássica a partir de intensidade triangular \\(t_{v,k}\\) (default)."),
    ("A2", "η por *engagement* (comunidades onde \\(t_{v,k}\\) é máximo relativo)."),
    ("A3", "Mesmo η que A1; contagem alargada de triângulos em \\(t_{v,k}\\)."),
    ("I1", "Insularidade original (critério base de fusão)."),
    ("I2", "Fusões guiadas por arestas internas vs arestas de corte."),
    ("I3", "Fusões com triângulos internos vs ligações a triângulos na outra comunidade."),
]

SOTA_HARNESS_NOTE = (
    "Baselines via `scripts/run_sota_baselines.py` + **cdlib** sobre o mesmo `edges.txt` "
    "denso (vértices 0…n−1) usado pelo particionador. Métricas de qualidade: `eval_nmi` e "
    "AMI (sklearn); estrutura: modularidade Q e *twins* via `sim`."
)

SOTA_BASELINES: list[tuple[str, str]] = [
    (
        "Louvain (10 seeds)",
        "Heurística **modularidade** de Blondel et al.; aglomerativa, escala bem em grafos "
        "reais. Reportamos média ± desvio de **10 execuções** (seeds 42…51) por instabilidade "
        "conhecida.",
    ),
    (
        "Leiden-Q (10 seeds)",
        "**Leiden** (Traag et al.) optimizando modularidade, com garantia de comunidades "
        "**conectadas** (melhoria sobre Louvain). Mesmo protocolo de 10 seeds.",
    ),
    (
        "Greedy modularity",
        "Guloso **CNM** (Clauset–Newman–Moore): constrói hierarquia fundindo pares que mais "
        "aumentam Q; referência clássica e determinística (uma corrida).",
    ),
    (
        "Label propagation",
        "Propagação de rótulos (Raghavan et al.): cada nó adopta a etiqueta majoritária entre "
        "vizinhos; rápido, poucos hiperparâmetros, boa referência em grafos com GT.",
    ),
    (
        "Infomap",
        "Minimiza a **equação mapa** (Rosvall–Bergstrom): codificação de random walks; "
        "comunidades interpretadas como módulos de fluxo de informação.",
    ),
    (
        "Leiden-CPM γ=0,1",
        "Leiden com **Constant Potts Model** (resolução γ): controla tamanho/número de "
        "comunidades. Na tabela principal usamos **γ=0,1** (meio-termo entre fragmentação "
        "e colapso; γ=1 tende a over-splitting nestes benchmarks).",
    ),
    (
        "Walktrap",
        "Distâncias entre nós via **random walks** curtos (Pons–Latapy); aglomerativo; "
        "limitado a grafos médios (cdlib; aqui todos os benchmarks cabem no limite).",
    ),
]


def local_data_md_lines() -> list[str]:
    lines = [
        "## Dados dos testes locais (matriz A×I)",
        "",
        LOCAL_DATA_NOTE,
        "",
    ]
    for title, body in LOCAL_VARIANTS:
        lines.append(f"- **{title}:** {body}")
    lines.append("")
    return lines


def local_data_tex_lines() -> list[str]:
    intro = (
        "Combina\\c{c}\\~oes \\textbf{A1--A3 $\\times$ I1--I3}: sa\\'idas em "
        "\\texttt{results/<rodada>/<variante>/<grafo>/partitions.txt}. NMI, AMI e tempo: "
        "\\texttt{summary.csv} da rodada (\\texttt{scripts/tcc.py}). Detalhe das flags: "
        "\\texttt{docs/variantes.md}."
    )
    lines = ["\\section{Dados dos testes locais (matriz A$\\times$I)}", intro, "", "\\begin{itemize}"]
    for title, body in LOCAL_VARIANTS:
        safe = body.replace("&", "\\&").replace("%", "\\%").replace("**", "")
        lines.append(f"  \\item \\textbf{{{title}:}} {safe}")
    lines.extend(["\\end{itemize}", ""])
    return lines


def sota_methods_md_lines() -> list[str]:
    lines = [
        "## Baselines SOTA escolhidos",
        "",
        SOTA_HARNESS_NOTE,
        "",
    ]
    for title, body in SOTA_BASELINES:
        lines.append(f"- **{title}:** {body}")
    lines.append("")
    return lines


def sota_methods_tex_lines() -> list[str]:
    intro = (
        "Baselines via \\texttt{run\\_sota\\_baselines.py} e \\textbf{cdlib} no mesmo "
        "\\texttt{edges.txt} denso do particionador. Qualidade: \\texttt{eval\\_nmi} e AMI "
        "(sklearn); estrutura: modularidade $Q$ e \\emph{twins} via \\texttt{sim}."
    )
    lines = ["\\section{Baselines SOTA escolhidos}", intro, "", "\\begin{itemize}"]
    for title, body in SOTA_BASELINES:
        safe = (
            body.replace("&", "\\&")
            .replace("%", "\\%")
            .replace("**", "")
            .replace("*twins*", "\\emph{twins}")
        )
        lines.append(f"  \\item \\textbf{{{title}.}} {safe}")
    lines.extend(["\\end{itemize}", ""])
    return lines


def fnum(s):
    if not s or not str(s).strip():
        return None
    try:
        return float(s)
    except ValueError:
        return None


def fmt(x, d=3):
    if x is None:
        return "—"
    return f"{x:.{d}f}".replace(".", ",")


def cell_fmt(v):
    if v is None:
        return "—"
    if isinstance(v, str):
        return v.replace(".", ",")
    return fmt(v)


def tex_num(s: str) -> str:
    """Converte célula MD (vírgula, ±) para LaTeX."""
    if s == "—":
        return "---"
    if "±" in s:
        a, b = s.split("±", 1)
        return f"{a.strip().replace(',', '{,}')}$\\pm${b.strip().replace(',', '{,}')}"
    if s.startswith("-"):
        return f"$-${s[1:].replace(',', '{,}')}"
    return s.replace(",", "{,}")


def load_sota():
    sota = {}
    with SOTA.open(encoding="utf-8") as f:
        for row in csv.DictReader(f):
            sota[(row["method"], row["graph"])] = row
    return sota


def nmi_sota(method, g, sota):
    r = sota.get((method, g))
    if not r:
        return None
    v = fnum(r.get("nmi"))
    if v is None:
        return None
    std = fnum(r.get("nmi_std"))
    if std and std > 1e-12:
        return f"{v:.3f}±{std:.3f}"
    return v


def ami_sota(method, g, sota):
    r = sota.get((method, g))
    if not r:
        return None
    v = fnum(r.get("ami"))
    if v is None:
        return None
    std = fnum(r.get("ami_std"))
    if std and std > 1e-12:
        return f"{v:.3f}±{std:.3f}"
    return v


def nmi_combo(combo, g, by_combo):
    r = by_combo.get(combo, {}).get(g)
    return fnum(r.get("nmi")) if r else None


def ami_combo(combo, g, by_combo):
    r = by_combo.get(combo, {}).get(g)
    return fnum(r.get("ami")) if r else None


def times_for_graph(g, by_combo):
    out = {}
    for c in COMBOS:
        r = by_combo.get(c, {}).get(g)
        if r and r.get("status") == "ok":
            out[c] = fnum(r.get("segundos"))
    return out


def write_md(
    total_sec,
    n_runs,
    nmi_rows_sota,
    nmi_rows_combo,
    ami_rows_sota,
    ami_rows_combo,
    time_rows,
) -> None:
    lines = [
        "# Comparação SOTA vs matriz A×I (particionador local)",
        "",
        f"Documento base para conversa com o orientador. **Todas as combinações**",
        f"A1–A3 × I1–I3 ({RUN_LABEL}). Baselines em",
        "[`sota_summary.csv`](sota_summary.csv) (`./run_sota_compare.sh`).",
        "Celegans = pseudo-GT.",
        "",
        f"**Tempo total (soma dos tempos da rodada):** {total_sec:.0f} s (~{total_sec/3600:.1f} h), "
        f"{n_runs} pares combo×teste.",
        "",
    ]
    lines.extend(local_data_md_lines())
    lines.extend(sota_methods_md_lines())
    lines += [
        "## Métricas",
        "",
        "- **NMI:** `eval_nmi` — \\(2I/(H_X+H_Y)\\).",
        "- **AMI:** sklearn (ajustada ao acaso).",
        "- **Tempo:** coluna `segundos` do `summary.csv` da rodada.",
        "",
        "## NMI — grafos principais (baselines SOTA)",
        "",
        "| Método | " + " | ".join(MAIN) + " |",
        "|---|" + "|".join(["---:"] * len(MAIN)) + "|",
    ]
    for label, cells in nmi_rows_sota:
        lines.append("| " + " | ".join([label] + cells) + " |")

    lines += [
        "",
        "## NMI — matriz local (A×I)",
        "",
        "| Comb. | " + " | ".join(MAIN) + " |",
        "|---|" + "|".join(["---:"] * len(MAIN)) + "|",
    ]
    for label, cells in nmi_rows_combo:
        lines.append("| " + " | ".join([label] + cells) + " |")

    lines += ["", "## AMI — baselines SOTA", ""]
    lines.append("| Método | " + " | ".join(MAIN) + " |")
    lines.append("|---|" + "|".join(["---:"] * len(MAIN)) + "|")
    for label, cells in ami_rows_sota:
        lines.append("| " + " | ".join([label] + cells) + " |")

    lines += ["", "## AMI — matriz local (A×I)", ""]
    lines.append("| Comb. | " + " | ".join(MAIN) + " |")
    lines.append("|---|" + "|".join(["---:"] * len(MAIN)) + "|")
    for label, cells in ami_rows_combo:
        lines.append("| " + " | ".join([label] + cells) + " |")

    combo_hdr = " | ".join(COMBOS)
    lines += [
        "",
        "## Tempo de execução (segundos)",
        "",
        "Uma linha por grafo; colunas = todas as combinações A×I.",
        "",
        "| Grafo | " + combo_hdr + " | Média |",
        "|---:|" + "|".join(["---:"] * len(COMBOS)) + "|---:|",
    ]
    for row in time_rows:
        lines.append("| " + " | ".join(row) + " |")

    lines += [
        "",
        "## Reprodução",
        "",
        "```bash",
        "scripts/tcc.py run --rodada <nome> --grafos todos --A 1,2,3 --I 1,2,3 -j 4",
        "RODADA=<nome> ./run_sota_compare.sh",
        "python3 scripts/generate_comparacao_sota_md.py --rodada <nome>",
        "```",
        "",
    ]
    OUT_MD.write_text("\n".join(lines) + "\n", encoding="utf-8")


def tex_table(header: list[str], body: list[list[str]], caption: str, label: str) -> list[str]:
    ncol = len(header)
    colspec = "l" + "r" * (ncol - 1)
    lines = [
        "\\begin{table}[htbp]",
        "  \\centering",
        f"  \\caption{{{caption}}}",
        f"  \\label{{{label}}}",
        "  \\footnotesize",
        f"  \\begin{{tabular}}{{{colspec}}}",
        "    \\toprule",
        "    " + " & ".join(header) + " \\\\",
        "    \\midrule",
    ]
    for row in body:
        lines.append("    " + " & ".join(row) + " \\\\")
    lines += [
        "    \\bottomrule",
        "  \\end{tabular}",
        "\\end{table}",
        "",
    ]
    return lines


def write_tex(
    total_sec, n_runs, nmi_rows_sota, nmi_rows_combo, ami_rows_sota, ami_rows_combo, time_rows
) -> None:
    def body_rows(rows):
        return [[label] + [tex_num(c) for c in cells] for label, cells in rows]

    lines = [
        "\\documentclass[11pt,a4paper]{article}",
        "",
        "\\usepackage[utf8]{inputenc}",
        "\\usepackage[T1]{fontenc}",
        "\\usepackage[brazil]{babel}",
        "\\usepackage{amsmath}",
        "\\usepackage{booktabs}",
        "\\usepackage{geometry}",
        "\\usepackage{hyperref}",
        "\\usepackage{pdflscape}",
        "",
        "\\geometry{margin=2.2cm}",
        "",
        "\\title{Comparação SOTA vs.\\ matriz A$\\times$I}",
        "\\author{TCC --- Particionador por triângulos}",
        "\\date{24/09/2026}",
        "",
        "\\begin{document}",
        "",
        "\\maketitle",
        "",
        "\\begin{abstract}",
        "Baselines (\\texttt{sota\\_summary.csv}) e matriz local A1--A3 $\\times$ I1--I3 ",
        "(" + RUN_LABEL.replace("_", "\\_") + "). ",
        f"{n_runs} pares; soma dos tempos {total_sec:.0f}\\,s.",
        "\\end{abstract}",
        "",
    ]
    lines.extend(local_data_tex_lines())
    lines.extend(sota_methods_tex_lines())
    lines += [
        "\\section{Métricas}",
        "\\begin{itemize}",
        "  \\item \\textbf{NMI:} \\texttt{eval\\_nmi}.",
        "  \\item \\textbf{AMI:} \\texttt{sklearn}.",
        "  \\item \\textbf{Tempo:} \\texttt{summary.csv} da rodada.",
        "\\end{itemize}",
        "",
        "\\section{NMI --- baselines SOTA}",
        "",
    ]
    lines.extend(
        tex_table(
            ["Método"] + MAIN,
            body_rows(nmi_rows_sota),
            "NMI nos grafos principais (Celegans omitido). "
            "Email-Eu-core: GT SNAP (42 dept.); Polblogs: lib./cons.",
            "tab:nmi-sota",
        )
    )
    lines.append("\\section{NMI --- matriz local (A$\\times$I)}")
    lines.append("")
    lines.extend(
        tex_table(
            ["Comb."] + MAIN,
            body_rows(nmi_rows_combo),
            "NMI do particionador por combinação A$\\times$I.",
            "tab:nmi-matrix",
        )
    )
    lines.append("\\section{AMI --- baselines SOTA}")
    lines.append("")
    lines.extend(
        tex_table(
            ["Método"] + MAIN,
            body_rows(ami_rows_sota),
            "AMI (sklearn).",
            "tab:ami-sota",
        )
    )
    lines.append("\\section{AMI --- matriz local (A$\\times$I)}")
    lines.append("")
    lines.extend(
        tex_table(
            ["Comb."] + MAIN,
            body_rows(ami_rows_combo),
            "AMI do particionador por combinação.",
            "tab:ami-matrix",
        )
    )
    lines.append("\\section{Tempo de execução (segundos)}")
    lines.append("")
    lines.append("\\begin{landscape}")
    lines.append("\\begin{table}[htbp]")
    lines.append("  \\centering")
    lines.append("  \\caption{Tempo por grafo e combinação A$\\times$I.}")
    lines.append("  \\label{tab:tempo}")
    lines.append("  \\scriptsize")
    lines.append("  \\begin{tabular}{l" + "r" * len(COMBOS) + "r}")
    lines.append("    \\toprule")
    lines.append("    Grafo & " + " & ".join(COMBOS) + " & Média \\\\")
    lines.append("    \\midrule")
    for row in time_rows:
        tex_row = [row[0]] + [tex_num(x) if x != "—" else "---" for x in row[1:]]
        lines.append("    " + " & ".join(tex_row) + " \\\\")
    lines += [
        "    \\bottomrule",
        "  \\end{tabular}",
        "\\end{table}",
        "\\end{landscape}",
        "",
        "\\section{Reprodutibilidade}",
        "\\begin{verbatim}",
        "scripts/tcc.py run --rodada <nome> --grafos todos --A 1,2,3 --I 1,2,3 -j 4",
        "RODADA=<nome> ./run_sota_compare.sh",
        "python3 scripts/generate_comparacao_sota_md.py --rodada <nome>",
        "\\end{verbatim}",
        "",
        "\\end{document}",
        "",
    ]
    OUT_TEX.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    global RUN_LABEL
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rodada", default=DEFAULT_RODADA, help=f"rodada de results/ (default {DEFAULT_RODADA})")
    ap.add_argument("--P", type=int, default=1, help="partição inicial fixa (default 1)")
    ap.add_argument("--S", type=int, default=1, help="integridade fixa (default 1)")
    args = ap.parse_args()

    summary = tcc.load_summary(args.rodada)
    RUN_LABEL = f"rodada {args.rodada}, P{args.P}, S{args.S}"
    sota = load_sota()
    by_combo: dict[str, dict[str, dict]] = {c: {} for c in COMBOS}
    for (code, graph), row in summary.items():
        v = tcc.parse_code(code)
        combo = f"A{v['A']}I{v['I']}"
        if v["P"] == args.P and v["S"] == args.S and combo in by_combo:
            by_combo[combo][graph] = row

    used = [r for rows in by_combo.values() for r in rows.values() if r.get("status") == "ok"]
    total_sec = sum(fnum(r.get("segundos")) or 0 for r in used)
    n_runs = len(used)

    nmi_rows_sota = [
        (label, [cell_fmt(nmi_sota(mid, g, sota)) for g in MAIN]) for mid, label in SOTA_METHODS
    ]
    nmi_rows_combo = [
        (c, [cell_fmt(nmi_combo(c, g, by_combo)) for g in MAIN]) for c in COMBOS
    ]
    ami_rows_sota = [
        (label, [cell_fmt(ami_sota(mid, g, sota)) for g in MAIN]) for mid, label in SOTA_METHODS
    ]
    ami_rows_combo = [
        (c, [cell_fmt(ami_combo(c, g, by_combo)) for g in MAIN]) for c in COMBOS
    ]

    time_rows = []
    for g in TIME_GRAPHS:
        ts = times_for_graph(g, by_combo)
        if not ts:
            continue
        cells = [fmt(ts.get(c), 0) if ts.get(c) is not None else "—" for c in COMBOS]
        avg = statistics.mean(v for v in ts.values() if v is not None)
        time_rows.append([g] + cells + [fmt(avg, 0)])

    write_md(
        total_sec,
        n_runs,
        nmi_rows_sota,
        nmi_rows_combo,
        ami_rows_sota,
        ami_rows_combo,
        time_rows,
    )
    write_tex(
        total_sec, n_runs, nmi_rows_sota, nmi_rows_combo, ami_rows_sota, ami_rows_combo, time_rows
    )
    print(f"Wrote {OUT_MD}")
    print(f"Wrote {OUT_TEX}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
