#!/usr/bin/env python3
"""Gera as tabelas LaTeX do Capítulo 5 a partir das rodadas do tcc.py e dos CSVs de baselines.

Uso (da raiz do repositório):  .venv/bin/python monografia/gerar_tabelas.py
Saída: monografia/tabelas/*.tex (sobrescritas a cada execução; não editar à mão).

Fontes:
  nosso método  results/<rodada>/summary.csv (variante P1A3I6S3 = principal, P1A3I4S3 = variante)
  baselines     experiments/sota_summary.csv (pequenos; Louvain e Leiden com 10 sementes),
                experiments/cpm_*.csv (Leiden-CPM, varredura de γ com 10 sementes, DEC-049),
                experiments/aneis_sem_triangulo.csv (anéis), experiments/sota_reais_grandes.csv (reais)
"""
from __future__ import annotations

import csv
import statistics as st
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "monografia" / "tabelas"

PEQUENOS = ["Karate", "Dolphins", "Polbooks", "Football", "LFR1", "LFR2", "LFR3", "LFR4",
            "Polblogs"]  # Email-Eu-core retirado a pedido do autor (2026-11-28)
ANEIS = ["AnelST-A1", "AnelST-A2", "AnelST-A3", "AnelST-E1", "AnelST-E2", "AnelST-E3", "AnelST-E5",
         "AnelST-G-A2", "AnelST-G-E6", "F1", "F1b", "F2"]  # F1d retirado (cópia do F1), 2026-12-10
REAIS = ["Cora", "LastFMAsia", "PubMed", "CoauthorCS", "AmazonPhoto", "CoauthorPhysics", "AmazonComputers"]

# (rótulo da coluna, nome no CSV de baselines). Nos pequenos, Louvain/Leiden usam as 10 sementes.
# DEC-050: os estocásticos usam a média de 10 sementes (sufixo _10s ou _ms) sempre que disponível.
BASE_PEQ = [("Louvain", ("Louvain_10s", "Louvain")), ("Leiden", ("Leiden_Q_10s", "Leiden_Q")),
            ("Infomap", ("Infomap_ms", "Infomap")), ("Walktrap", "Walktrap"),
            ("LPA", ("LabelPropagation_ms", "LabelPropagation")), ("CNM", "GreedyModularity")]
BASE_OUT = [("Louvain", ("Louvain_ms", "Louvain")), ("Leiden", ("Leiden_Q_ms", "Leiden_Q")),
            ("Infomap", ("Infomap_ms", "Infomap")), ("Walktrap", "Walktrap"),
            ("LPA", ("LabelPropagation_ms", "LabelPropagation")), ("CNM", "GreedyModularity")]
# CSVs com as rodadas de 10 sementes (DEC-050), somados ao CSV principal de cada conjunto.
MS = {"aneis_sem_triangulo.csv": "ms_pequenos_aneis.csv", "sota_summary.csv": "ms_pequenos_aneis.csv",
      "sota_reais_grandes.csv": "ms_reais.csv"}
NOTA_BASE = ("Louvain, Leiden, Infomap e LPA: média de 10 sementes no AMI e no NMI (ARI e $K$ da primeira); "
             "Walktrap e CNM são determinísticos. ")


def rodada(nome: str, variante: str = "P1A3I6S3") -> dict[str, dict]:
    out = {}
    for row in csv.DictReader(open(ROOT / "results" / nome / "summary.csv", encoding="utf-8")):
        if row["variante"].startswith(variante) and row["status"] == "ok" and row["ami"]:
            out[row["grafo"]] = {"ami": float(row["ami"]), "K": int(row["K"]), "s": float(row["segundos"]),
                                 "nmi": float(row["nmi"]), "ari": float(row["ari"])}
    return out


def baselines(arquivo: str) -> dict[tuple[str, str], dict]:
    out = {}
    arqs = [arquivo] + ([MS[arquivo]] if arquivo in MS and (ROOT / "experiments" / MS[arquivo]).is_file() else [])
    for row in (r for a in arqs for r in csv.DictReader(open(ROOT / "experiments" / a, encoding="utf-8"))):
        if row["status"] == "ok" and row["ami"]:
            out[(row["method"], row["graph"])] = {
                "ami": float(row["ami"]), "std": float(row["ami_std"]) if row["ami_std"] else None,
                "nmi": float(row["nmi"]), "ari": float(row["ari"]),
                "K": int(float(row["K"])), "s": float(row["seconds"]) if row["seconds"] else None}
    return out


def cpm(conj: str) -> tuple[str, dict]:
    """Leiden-CPM (DEC-049): o γ fixo de maior AMI médio no conjunto, entre os da varredura (10 sementes).
    Devolve (γ formatado, {grafo: métricas})."""
    arqs = {"pequenos": ["cpm_pequenos.csv"], "aneis": ["cpm_aneis.csv"],
            "reais": ["cpm_reais.csv", "cpm_reais_baixo.csv"]}[conj]
    grafos = {"pequenos": PEQUENOS, "aneis": ANEIS, "reais": REAIS}[conj]
    b = {}
    for a in arqs:
        b.update(baselines(a))
    metodos = sorted({m for m, _ in b})
    completos = [m for m in metodos if all((m, g) in b for g in grafos)]
    melhor = max(completos, key=lambda m: st.mean(b[(m, g)]["ami"] for g in grafos))
    gamma = melhor.replace("Leiden_CPM_g", "").replace("_", "{,}")
    return gamma, {g: b[(melhor, g)] for g in grafos}


NOTA_CPM = ("CPM: Leiden com o \\emph{{Constant Potts Model}}, $\\gamma={}$, o valor fixo de maior AMI médio neste "
            "conjunto (escolhido com a referência, o que favorece o CPM); média de 10 sementes no AMI e no NMI; ARI de uma execução. "
            "Negrito: maior valor da linha.")


def fmt(x: float) -> str:
    return f"{x:.3f}".replace(".", "{,}")


def tabela(nome: str, legenda: str, label: str, fonte: str, grafos: list[str],
           colunas: list[tuple[str, dict]], com_k: bool = False, nota: str = "", met: str = "ami") -> None:
    """colunas: (rótulo, {grafo: {"ami", "K"}}). Negrito no melhor AMI de cada linha."""
    spec = "l" + "r" * len(colunas)
    linhas = [
        f"% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: {fonte}",
        "\\begin{table}[htb]", "\\centering", f"\\caption{{{legenda}}}\\label{{{label}}}",
        "\\footnotesize" if len(colunas) > 6 else "\\small",
        *(["\\setlength{\\tabcolsep}{2.5pt}"] if len(colunas) > 7 or (com_k and len(colunas) > 5) else []),
        f"\\begin{{tabular}}{{{spec}}}", "\\toprule",
        "Grafo & " + " & ".join(c[0] for c in colunas) + " \\\\", "\\midrule"]
    medias = []
    for g in grafos:
        vals = [c[1].get(g) for c in colunas]
        melhor = max((v[met] for v in vals if v), default=None)
        cel = []
        for v in vals:
            if not v:
                cel.append("---")
                continue
            t = fmt(v[met])
            if melhor is not None and round(v[met], 3) == round(melhor, 3):
                t = f"\\textbf{{{t}}}"
            if com_k:
                t += f" ({v['K']})"
            cel.append(t)
        linhas.append(g.replace("_", "\\_") + " & " + " & ".join(cel) + " \\\\")
    linhas.append("\\midrule")
    for c in colunas:
        xs = [c[1][g][met] for g in grafos if g in c[1]]
        medias.append(fmt(st.mean(xs)) if len(xs) == len(grafos) else "---")
    linhas += ["Média & " + " & ".join(medias) + " \\\\", "\\bottomrule", "\\end{tabular}"]
    if nota:
        linhas.append(f"\\par\\smallskip\\parbox{{\\textwidth}}{{\\footnotesize {nota}}}")
    linhas += ["\\fonte{Elaborado pelo autor.}", "\\end{table}", ""]
    (OUT / f"{nome}.tex").write_text("\n".join(linhas), encoding="utf-8")
    print(f"{nome}: " + "  ".join(f"{c[0]}={m}" for c, m in zip(colunas, medias)))


def com_base(base: dict, metodos: list, grafos: list[str]) -> list[tuple[str, dict]]:
    """m pode ser uma tupla de nomes: usa o primeiro disponível em cada grafo (10 sementes, senão uma)."""
    cols = []
    for rot, m in metodos:
        nomes = m if isinstance(m, tuple) else (m,)
        col = {}
        for g in grafos:
            for nm in nomes:
                if (nm, g) in base:
                    col[g] = base[(nm, g)]
                    break
        cols.append((rot, col))
    return cols


def tabela_dados() -> None:
    """n, m, K da referência, triângulos e d̄, calculados de Tests/<grafo>/ (edges.txt, communities.txt)."""
    import networkx as nx
    sys_path = str(ROOT / "scripts")
    import sys
    sys.path.insert(0, sys_path)
    from tcc import read_membership
    linhas = ["% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: Tests/<grafo>/",
              "\\begin{table}[htb]", "\\centering",
              "\\caption{Grafos usados nos experimentos.}\\label{tab:dados}", "\\footnotesize",
              "\\begin{tabular}{llrrrrr}", "\\toprule",
              "Conjunto & Grafo & $n$ & $m$ & $\\bar d$ & Triângulos & $K$ ref. \\\\", "\\midrule"]
    for conj, grafos in [("Anéis", ANEIS), ("Pequenos", PEQUENOS), ("Reais", REAIS), ("Escala", ["OgbnArxiv"])]:
        for i, g in enumerate(grafos):
            d = ROOT / "Tests" / g
            G = nx.Graph()
            for ln in open(d / "edges.txt", encoding="utf-8"):
                t = ln.split()
                if len(t) >= 2 and not ln.startswith("#") and t[0] != t[1]:
                    G.add_edge(t[0], t[1])
            n, m = G.number_of_nodes(), G.number_of_edges()
            tri = sum(nx.triangles(G).values()) // 3
            k = len(set(read_membership(d / "communities.txt")))
            rot = (f"\\multirow{{{len(grafos)}}}{{*}}{{{conj}}}" if len(grafos) > 1 else conj) if i == 0 else ""
            mil = lambda x: f"{x:,}".replace(",", ".")
            dm = f"{2*m/n:.1f}".replace(".", "{,}")
            linhas.append(f"{rot} & {g} & {mil(n)} & {mil(m)} & {dm} & {mil(tri)} & {k} \\\\")
        linhas.append("\\midrule")
    linhas[-1] = "\\bottomrule"
    linhas += ["\\end{tabular}", "\\fonte{Elaborado pelo autor.}", "\\end{table}", ""]
    txt = "\n".join(linhas)
    (OUT / "tab_dados.tex").write_text(txt, encoding="utf-8")
    print("tab_dados: ok")


def tabela_lfr() -> None:
    """Curva de escala LFR (mu = 0,1): AMI (K) e tempo. Nosso método: fin_lfr_escala(_r1), uma execução por vez."""
    import sys
    sys.path.insert(0, str(ROOT / "scripts"))
    from tcc import read_membership
    gs = ["LFR-E1k", "LFR-E2k", "LFR-E4k", "LFR-E8k", "LFR-E16k", "LFR-E32k", "LFR-E64k"]
    pr, eco, i4 = rodada("fin_lfr_escala_r1"), rodada("fin_lfr_escala"), rodada("fin_lfr_escala_r1", "P1A3I4S3")
    b = baselines("sota_lfr_escala.csv")
    cols = [("Principal", pr), ("Econ.", eco), ("Var.\\ base", i4)] + com_base(b, [("Louvain", "Louvain"),
            ("Leiden", "Leiden_Q"), ("Infomap", "Infomap"), ("LPA", "LabelPropagation")], gs)
    lin = ["% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: results/fin_lfr_escala*; "
           "experiments/sota_lfr_escala.csv",
           "\\begin{table}[htb]", "\\centering",
           "\\caption{AMI e número de comunidades (entre parênteses) na curva de escala LFR ($\\mu=0{,}1$).}"
           "\\label{tab:lfr}", "\\footnotesize", "\\setlength{\\tabcolsep}{2.5pt}", "\\begin{tabular}{lr" + "r" * len(cols) + "}", "\\toprule",
           "$n$ & $K$ ref. & " + " & ".join(c[0] for c in cols) + " \\\\", "\\midrule"]
    for g in gs:
        k = len(set(read_membership(ROOT / "Tests" / g / "communities.txt")))
        mil = lambda x: f"{x:,}".replace(",", ".")
        cel = [f"{fmt(c[1][g]['ami'])} ({mil(c[1][g]['K'])})" if g in c[1] else "---" for c in cols]
        lin.append(g.replace("LFR-E", "") + f" & {mil(k)} & " + " & ".join(cel) + " \\\\")
    tem = lambda c: [f"{c[1][g]['s']:.1f}".replace(".", "{,}") if g in c[1] and c[1][g].get("s") is not None else "---" for g in gs]
    lin += ["\\bottomrule", "\\end{tabular}",
            "\\par\\smallskip\\parbox{\\textwidth}{\\footnotesize \\textit{Tempo (s) com $n$ = 64k:} " +
            "; ".join(f"{c[0]} {tem(c)[-1]}" for c in cols) + ".}",
            "\\fonte{Elaborado pelo autor.}", "\\end{table}", ""]
    (OUT / "tab_lfr.tex").write_text("\n".join(lin), encoding="utf-8")
    print("tab_lfr: ok")


def tabelas_leiden_twins() -> None:
    """Leiden-twins (estudo DEC-041): mesmo otimizador do Leiden, objetivo trocado pelo índice Twins.
    Reais: p4_ltf_reais (filtro I4/I6); anéis: p4_ltf_base; pequenos: fin_ltf_pequenos (binário atual)."""
    bq = baselines("sota_reais_grandes.csv")
    lq_r = "Leiden_Q_ms" if all(("Leiden_Q_ms", g) in bq for g in REAIS) else "Leiden_Q"
    cols = [("Leiden (Q)", {g: bq[(lq_r, g)] for g in REAIS}),
            ("LT (base)", rodada("p4_ltf_reais", "P1A3I4S3")), ("LT (adotada)", rodada("p4_ltf_reais", "P1A3I6S3")),
            ("Principal", rodada("esc_reais_r1")), ("Var.\\ base", rodada("esc_reais_r1", "P1A3I4S3"))]
    tabela("tab_lt_reais", "AMI e número de comunidades (entre parênteses) do Leiden-twins nos grafos reais.",
           "tab:lt-reais", "results/p4_ltf_reais; results/esc_reais_r1; experiments/sota_reais_grandes.csv",
           REAIS, cols, com_k=True,
           nota="LT: algoritmo de Leiden com o índice Twins como função-objetivo, partindo do fecho triangular, "
                "com a forma da insularidade indicada (base ou adotada) como filtro dos movimentos de nós agregados; uma execução (semente 0).")
    # médias por conjunto
    conj = [("Anéis (12)", ANEIS, "p4_ltf_base", "esc_aneis_r1", "aneis_sem_triangulo.csv"),
            ("Pequenos (9)", PEQUENOS, "fin_ltf_pequenos", "esc_pequenos_r1", "sota_summary.csv"),
            ("Reais (7)", REAIS, "p4_ltf_reais", "esc_reais_r1", "sota_reais_grandes.csv")]
    lin = ["% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: p4_ltf_*, fin_ltf_pequenos, esc_*_r1",
           "\\begin{table}[htb]", "\\centering",
           "\\caption{AMI médio do Leiden-twins, do Leiden e do método proposto por conjunto.}\\label{tab:lt-medias}",
           "\\small", "\\begin{tabular}{lrrrrr}", "\\toprule",
           "Conjunto & Leiden (Q) & LT (base) & LT (adotada) & Principal & Var.\\ base \\\\", "\\midrule"]
    for nome, gs, rlt, rnos, arq in conj:
        b = baselines(arq)
        lq = {"sota_summary.csv": "Leiden_Q_10s", "sota_reais_grandes.csv": lq_r}.get(arq, "Leiden_Q")
        series = [{g: b[(lq, g)] for g in gs if (lq, g) in b}, rodada(rlt, "P1A3I4S3"), rodada(rlt, "P1A3I6S3"),
                  rodada(rnos), rodada(rnos, "P1A3I4S3")]
        cel = []
        for d in series:
            xs = [d[g]["ami"] for g in gs if g in d]
            cel.append(fmt(st.mean(xs)) if len(xs) == len(gs) else "---")
        lin.append(nome + " & " + " & ".join(cel) + " \\\\")
    lin += ["\\bottomrule", "\\end{tabular}", "\\fonte{Elaborado pelo autor.}", "\\end{table}", ""]
    (OUT / "tab_lt_medias.tex").write_text("\n".join(lin), encoding="utf-8")
    print("tab_lt_medias:", [l for l in lin if l.startswith(("Anéis", "Pequenos", "Reais"))])


def figura_lfr_mu() -> None:
    """DEC-050: AMI médio (5 sementes do gerador) × μ nos LFR de mil vértices. pgfplots."""
    mus = range(1, 9)
    ser = {"Principal": rodada("eq050_lfr_mu"), "Var.\\ base": rodada("eq050_lfr_mu", "P1A3I4S3")}
    b = baselines("ms_lfr_mu.csv")
    for rot, m in [("Louvain", "Louvain_ms"), ("Leiden", "Leiden_Q_ms"), ("Infomap", "Infomap_ms"),
                   ("LPA", "LabelPropagation_ms"), ("Walktrap", "Walktrap_ms")]:
        ser[rot] = {g: v for (mm, g), v in b.items() if mm == m}
    estilos = {"Principal": "black, very thick, mark=*", "Var.\\ base": "black, dashed, mark=o",
               "Louvain": "gray, mark=square", "Leiden": "gray, thick, mark=triangle",
               "Infomap": "gray, dotted, mark=diamond", "LPA": "gray, dashdotted, mark=x",
               "Walktrap": "gray!60, mark=pentagon"}
    lin = ["% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: results/eq050_lfr_mu; experiments/ms_lfr_mu.csv",
           "\\begin{figure}[htb]", "\\centering",
           "\\caption{AMI médio em função da mistura $\\mu$ nos grafos LFR de mil vértices (cinco grafos por valor de $\\mu$).}"
           "\\label{fig:lfr-mu}",
           "\\begin{tikzpicture}", "\\begin{axis}[width=0.9\\textwidth, height=7cm, xlabel={$\\mu$}, ylabel={AMI},"
           " xmin=0.05, xmax=0.85, ymin=-0.02, ymax=1.02, xtick={0.1,0.2,...,0.8}, legend pos=north east,"
           " legend style={font=\\footnotesize}, /pgf/number format/use comma]"]
    resumo = []
    for rot, d in ser.items():
        pts = []
        for m in mus:
            xs = [d[g]["ami"] for g in d if g.startswith(f"LFR-M{m}-")]
            if len(xs) == 5:
                pts.append(f"({m / 10:.1f},{st.mean(xs):.4f})")
        lin.append(f"\\addplot[{estilos[rot]}] coordinates {{{' '.join(pts)}}};")
        lin.append(f"\\addlegendentry{{{rot}}}")
        resumo.append(f"{rot}:{len(pts)}")
    lin += ["\\end{axis}", "\\end{tikzpicture}",
            "\\fonte{Elaborado pelo autor. Louvain, Leiden, Infomap e LPA: média de 10 sementes em cada grafo.}",
            "\\end{figure}", ""]
    (OUT / "fig_lfr_mu.tex").write_text("\n".join(lin), encoding="utf-8")
    print("fig_lfr_mu:", " ".join(resumo))


def tabela_distancia() -> None:
    """Distância ao melhor resultado (pedido do orientador, 2026-12-10). Para cada grafo, d_m = max_m' AMI_m' − AMI_m,
    com o máximo tomado entre os cinco métodos presentes em todos os conjuntos (principal, Louvain, Leiden, Infomap,
    LPA). Estocásticos com 10 sementes, exceto na curva de escala LFR (uma execução)."""
    pref = {"Louvain": ("Louvain_ms", "Louvain_10s", "Louvain"), "Leiden": ("Leiden_Q_ms", "Leiden_Q_10s", "Leiden_Q"),
            "Infomap": ("Infomap_ms", "Infomap"), "LPA": ("LabelPropagation_ms", "LabelPropagation")}
    lfr_e = ["LFR-E1k", "LFR-E2k", "LFR-E4k", "LFR-E8k", "LFR-E16k", "LFR-E32k", "LFR-E64k"]
    conj = [("Anéis", ANEIS, "esc_aneis_r1", "aneis_sem_triangulo.csv"),
            ("Pequenos", PEQUENOS, "esc_pequenos_r1", "sota_summary.csv"),
            ("Reais", REAIS, "esc_reais_r1", "sota_reais_grandes.csv"),
            ("LFR, escala", lfr_e, "fin_lfr_escala_r1", "sota_lfr_escala.csv"),
            ("LFR, mistura", None, "eq050_lfr_mu", "ms_lfr_mu.csv"),
            ("Anéis c/ triângulos", None, "eq050_aneis_t", "ms_aneis_t.csv")]
    metodos = ["Principal", "Louvain", "Leiden", "Infomap", "LPA"]
    dist: dict[str, dict[str, list[float]]] = {}
    for nome, gs, rod, arq in conj:
        ami = {"Principal": {g: d["ami"] for g, d in rodada(rod).items()}}
        b = baselines(arq)
        for m, nomes in pref.items():
            ami[m] = {}
            for g in {gg for (_, gg) in b}:
                for nm in nomes:
                    if (nm, g) in b:
                        ami[m][g] = b[(nm, g)]["ami"]
                        break
        gs = gs or sorted(ami["Principal"])
        assert all(g in ami[m] for m in metodos for g in gs), nome
        dist[nome] = {m: [] for m in metodos}
        for g in gs:
            melhor = max(ami[m][g] for m in metodos)
            for m in metodos:
                dist[nome][m].append(melhor - ami[m][g])
    cel = lambda xs: f"{fmt(st.mean(xs))} ({fmt(max(xs))})"
    lin = ["% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: esc_*_r1, fin_lfr_escala_r1, "
           "eq050_lfr_mu, eq050_aneis_t; experiments/{sota_*,ms_*}.csv",
           "\\begin{table}[htb]", "\\centering",
           "\\caption{Distância ao melhor resultado: distância média e, entre parênteses, a maior distância do conjunto "
           "(a do grafo em que o método ficou mais longe do melhor). Os valores são diferenças de AMI, não AMI.}"
           "\\label{tab:distancia}",
           "\\footnotesize", "\\setlength{\\tabcolsep}{2pt}", "\\begin{tabular}{lr" + "r" * len(metodos) + "}", "\\toprule",
           "Conjunto & Grafos & " + " & ".join(metodos) + " \\\\", "\\midrule"]
    def linha(rot, nomes):
        xs = {m: [x for n in nomes for x in dist[n][m]] for m in metodos}
        medias = {m: round(st.mean(xs[m]), 3) for m in metodos}
        b = min(medias.values())
        c = [cel(xs[m]) for m in metodos]
        c = [f"\\textbf{{{t}}}" if medias[m] == b else t for t, m in zip(c, metodos)]
        return f"{rot} & {len(xs['Principal'])} & " + " & ".join(c) + " \\\\"
    for nome, *_ in conj:
        lin.append(linha(nome, [nome]))
    lin.append("\\midrule")
    todos = [c[0] for c in conj]
    lin.append(linha("Todos", todos))
    lin.append(linha("Sem anéis", [n for n in todos if not n.startswith("Anéis")]))
    lin += ["\\bottomrule", "\\end{tabular}",
            "\\par\\smallskip\\parbox{\\textwidth}{\\footnotesize O melhor resultado de cada grafo é o maior AMI "
            "entre os cinco métodos da tabela, os únicos executados em todos os conjuntos. Louvain, Leiden, Infomap e LPA: "
            "média de 10 sementes, exceto na curva de escala LFR (uma execução). Distância $0$: o método foi o melhor no grafo. "
            "Sem anéis: sem os dois conjuntos de anéis. Negrito: menor distância média da linha.}",
            "\\fonte{Elaborado pelo autor.}", "\\end{table}", ""]
    (OUT / "tab_distancia.tex").write_text("\n".join(lin), encoding="utf-8")
    for l in lin:
        if " & " in l and not l.startswith("Conjunto"):
            print("tab_distancia:", l)
    return dist


def main() -> None:
    OUT.mkdir(exist_ok=True)
    tabela_dados()
    tabela_lfr()
    figura_lfr_mu()
    tabela_distancia()
    nossa = [("Principal", None), ("Var.\\ base", None)]

    # Anéis de cliques
    b = baselines("aneis_sem_triangulo.csv")
    cols = [("Principal", rodada("esc_aneis_r1")), ("Var.\\ base", rodada("esc_aneis_r1", "P1A3I4S3"))]
    tabela("tab_aneis", "AMI nos anéis de cliques.", "tab:aneis",
           "results/esc_aneis_r1; experiments/aneis_sem_triangulo.csv", ANEIS,
           cols + com_base(b, BASE_OUT, ANEIS) + [("CPM", cpm("aneis")[1])], com_k=False,
           nota="Principal: insularidade com triângulo cruzado; Var.\\ base: forma base da insularidade; ambas com a Etapa 5. "
                "Louvain, Leiden, Walktrap e CNM: uma execução; Infomap e LPA: média de 10 sementes. "
                + NOTA_CPM.format(cpm("aneis")[0]))

    # Pequenos com referência
    b = baselines("sota_summary.csv")
    cols = [("Principal", rodada("esc_pequenos_r1")), ("Var.\\ base", rodada("esc_pequenos_r1", "P1A3I4S3"))]
    tabela("tab_pequenos", "AMI nos grafos pequenos com partição de referência.", "tab:pequenos",
           "results/esc_pequenos_r1; experiments/sota_summary.csv", PEQUENOS,
           cols + com_base(b, BASE_PEQ, PEQUENOS) + [("CPM", cpm("pequenos")[1])],
           nota=NOTA_BASE
                + NOTA_CPM.format(cpm("pequenos")[0]))

    # Reais grandes
    b = baselines("sota_reais_grandes.csv")
    cols = [("Principal", rodada("esc_reais_r1")), ("Var.\\ base", rodada("esc_reais_r1", "P1A3I4S3"))]
    tabela("tab_reais", "AMI e número de comunidades (entre parênteses) nos grafos reais grandes.",
           "tab:reais", "results/esc_reais_r1; experiments/sota_reais_grandes.csv", REAIS,
           cols + com_base(b, BASE_OUT[:3] + BASE_OUT[4:5], REAIS) + [("CPM", cpm("reais")[1])], com_k=True,
           nota=NOTA_BASE.replace("Walktrap e CNM são determinísticos. ", "") + "Walktrap e CNM não terminaram em todos os grafos e foram omitidos. "
                + NOTA_CPM.format(cpm("reais")[0]))

    # Ablação
    abl = [("Completo", "esc_{}_r1"), ("Sem Etapa 5", "esc_{}"), ("Sem $\\sigma$", "abl_sem_integridade_{}"),
           ("Sem $\\tau$", "abl_sem_atratividade_{}"), ("Sem 2-core", "abl_sem_2core_{}"),
           ("Sem fusões", "abl_sem_insularidade_{}")]
    for conj, grafos in [("pequenos", PEQUENOS), ("aneis", ANEIS), ("reais", REAIS)]:
        cols = [(rot, rodada(r.format(conj))) for rot, r in abl]
        tabela(f"tab_ablacao_{conj}", f"Ablação do modelo: AMI nos grafos {conj.replace('aneis', 'de anéis')}.",
               f"tab:ablacao-{conj}", "results/esc_*, results/abl_* (P1A3I6S3)", grafos, cols,
               com_k=(conj == "reais"))


def apendice() -> None:
    """NMI e ARI dos três conjuntos (Apêndice D)."""
    conjs = [("aneis", ANEIS, "aneis_sem_triangulo.csv", BASE_OUT, "anéis de cliques"),
             ("pequenos", PEQUENOS, "sota_summary.csv", BASE_PEQ, "grafos pequenos"),
             ("reais", REAIS, "sota_reais_grandes.csv", BASE_OUT[:3] + BASE_OUT[4:5], "grafos reais grandes")]
    for conj, grafos, arq, bm, nome in conjs:
        b = baselines(arq)
        cols = [("Principal", rodada(f"esc_{conj}_r1")), ("Var.\\ base", rodada(f"esc_{conj}_r1", "P1A3I4S3"))]
        gamma, col_cpm = cpm(conj)
        cols += com_base(b, bm, grafos) + [("CPM", col_cpm)]
        for met, rot in [("nmi", "NMI$_{avg}$"), ("ari", "ARI")]:
            tabela(f"tab_{met}_{conj}", f"{rot} nos {nome}.", f"tab:{met}-{conj}",
                   f"results/esc_{conj}_r1; experiments/{arq}; experiments/cpm_{conj}*.csv", grafos, cols, met=met,
                   nota=NOTA_CPM.format(gamma))


if __name__ == "__main__":
    main()
    apendice()
    tabelas_leiden_twins()
