#!/usr/bin/env python3
"""Gera as tabelas LaTeX do Capítulo 5 a partir das rodadas do tcc.py e dos CSVs de baselines.

Uso (da raiz do repositório):  .venv/bin/python monografia/gerar_tabelas.py
Saída: monografia/tabelas/*.tex (sobrescritas a cada execução; não editar à mão).

Fontes:
  nosso método  results/<rodada>/summary.csv (variante P1A3I6S3 = principal, P1A3I4S3 = variante)
  baselines     experiments/sota_summary.csv (pequenos; Louvain e Leiden com 10 sementes),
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
         "AnelST-G-A2", "AnelST-G-E6", "F1", "F1b", "F1d", "F2"]
REAIS = ["Cora", "LastFMAsia", "PubMed", "CoauthorCS", "AmazonPhoto", "CoauthorPhysics", "AmazonComputers"]

# (rótulo da coluna, nome no CSV de baselines). Nos pequenos, Louvain/Leiden usam as 10 sementes.
BASE_PEQ = [("Louvain", ("Louvain_10s", "Louvain")), ("Leiden", ("Leiden_Q_10s", "Leiden_Q")), ("Infomap", "Infomap"),
            ("Walktrap", "Walktrap"), ("LPA", "LabelPropagation"), ("CNM", "GreedyModularity")]
BASE_OUT = [("Louvain", "Louvain"), ("Leiden", "Leiden_Q"), ("Infomap", "Infomap"),
            ("Walktrap", "Walktrap"), ("LPA", "LabelPropagation"), ("CNM", "GreedyModularity")]


def rodada(nome: str, variante: str = "P1A3I6S3") -> dict[str, dict]:
    out = {}
    for row in csv.DictReader(open(ROOT / "results" / nome / "summary.csv", encoding="utf-8")):
        if row["variante"].startswith(variante) and row["status"] == "ok" and row["ami"]:
            out[row["grafo"]] = {"ami": float(row["ami"]), "K": int(row["K"]), "s": float(row["segundos"]),
                                 "nmi": float(row["nmi"]), "ari": float(row["ari"])}
    return out


def baselines(arquivo: str) -> dict[tuple[str, str], dict]:
    out = {}
    for row in csv.DictReader(open(ROOT / "experiments" / arquivo, encoding="utf-8")):
        if row["status"] == "ok" and row["ami"]:
            out[(row["method"], row["graph"])] = {
                "ami": float(row["ami"]), "std": float(row["ami_std"]) if row["ami_std"] else None,
                "nmi": float(row["nmi"]), "ari": float(row["ari"]),
                "K": int(float(row["K"])), "s": float(row["seconds"]) if row["seconds"] else None}
    return out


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
    for conj, grafos in [("Anéis", ANEIS), ("Pequenos", PEQUENOS), ("Reais", REAIS)]:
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
            rot = f"\\multirow{{{len(grafos)}}}{{*}}{{{conj}}}" if i == 0 else ""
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
           "\\label{tab:lfr}", "\\footnotesize", "\\begin{tabular}{lr" + "r" * len(cols) + "}", "\\toprule",
           "$n$ & $K$ ref. & " + " & ".join(c[0] for c in cols) + " \\\\", "\\midrule"]
    for g in gs:
        k = len(set(read_membership(ROOT / "Tests" / g / "communities.txt")))
        cel = [f"{fmt(c[1][g]['ami'])} ({c[1][g]['K']})" if g in c[1] else "---" for c in cols]
        lin.append(g.replace("LFR-E", "") + f" & {k} & " + " & ".join(cel) + " \\\\")
    lin += ["\\midrule"]
    tem = lambda c: [f"{c[1][g]['s']:.1f}".replace(".", "{,}") if g in c[1] and c[1][g].get("s") is not None else "---" for g in gs]
    lin.append("\\multicolumn{" + str(2 + len(cols)) + "}{l}{\\textit{Tempo (s) com $n$ = 64k:} " +
               "; ".join(f"{c[0]} {tem(c)[-1]}" for c in cols) + "} \\\\")
    lin += ["\\bottomrule", "\\end{tabular}", "\\fonte{Elaborado pelo autor.}", "\\end{table}", ""]
    (OUT / "tab_lfr.tex").write_text("\n".join(lin), encoding="utf-8")
    print("tab_lfr: ok")


def tabelas_leiden_twins() -> None:
    """Leiden-twins (estudo DEC-041): mesmo otimizador do Leiden, objetivo trocado pelo índice Twins.
    Reais: p4_ltf_reais (filtro I4/I6); anéis: p4_ltf_base; pequenos: fin_ltf_pequenos (binário atual)."""
    bq = baselines("sota_reais_grandes.csv")
    cols = [("Leiden (Q)", {g: bq[("Leiden_Q", g)] for g in REAIS}),
            ("LT (base)", rodada("p4_ltf_reais", "P1A3I4S3")), ("LT (adotada)", rodada("p4_ltf_reais", "P1A3I6S3")),
            ("Principal", rodada("esc_reais_r1")), ("Var.\\ base", rodada("esc_reais_r1", "P1A3I4S3"))]
    tabela("tab_lt_reais", "AMI e número de comunidades (entre parênteses) do Leiden-twins nos grafos reais.",
           "tab:lt-reais", "results/p4_ltf_reais; results/esc_reais_r1; experiments/sota_reais_grandes.csv",
           REAIS, cols, com_k=True,
           nota="LT: algoritmo de Leiden com o índice Twins como função-objetivo, partindo do fecho triangular, "
                "com a forma da insularidade indicada (base ou adotada) como filtro dos movimentos de nós agregados; uma execução (semente 0).")
    # médias por conjunto
    conj = [("Anéis (13)", ANEIS, "p4_ltf_base", "esc_aneis_r1", "aneis_sem_triangulo.csv"),
            ("Pequenos (9)", PEQUENOS, "fin_ltf_pequenos", "esc_pequenos_r1", "sota_summary.csv"),
            ("Reais (7)", REAIS, "p4_ltf_reais", "esc_reais_r1", "sota_reais_grandes.csv")]
    lin = ["% GERADO por monografia/gerar_tabelas.py — não editar à mão. FONTE: p4_ltf_*, fin_ltf_pequenos, esc_*_r1",
           "\\begin{table}[htb]", "\\centering",
           "\\caption{AMI médio do Leiden-twins, do Leiden e do método proposto por conjunto.}\\label{tab:lt-medias}",
           "\\small", "\\begin{tabular}{lrrrrr}", "\\toprule",
           "Conjunto & Leiden (Q) & LT (base) & LT (adotada) & Principal & Var.\\ base \\\\", "\\midrule"]
    for nome, gs, rlt, rnos, arq in conj:
        b = baselines(arq)
        lq = "Leiden_Q_10s" if arq == "sota_summary.csv" else "Leiden_Q"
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


def main() -> None:
    OUT.mkdir(exist_ok=True)
    tabela_dados()
    tabela_lfr()
    nossa = [("Principal", None), ("Var.\\ base", None)]

    # Anéis de cliques
    b = baselines("aneis_sem_triangulo.csv")
    cols = [("Principal", rodada("esc_aneis_r1")), ("Var.\\ base", rodada("esc_aneis_r1", "P1A3I4S3"))]
    tabela("tab_aneis", "AMI nos anéis de cliques.", "tab:aneis",
           "results/esc_aneis_r1; experiments/aneis_sem_triangulo.csv", ANEIS,
           cols + com_base(b, BASE_OUT, ANEIS), com_k=False,
           nota="Principal: insularidade com triângulo cruzado; Var.\\ base: forma base da insularidade; ambas com a Etapa 5. Baselines: uma execução.")

    # Pequenos com referência
    b = baselines("sota_summary.csv")
    cols = [("Principal", rodada("esc_pequenos_r1")), ("Var.\\ base", rodada("esc_pequenos_r1", "P1A3I4S3"))]
    tabela("tab_pequenos", "AMI nos grafos pequenos com partição de referência.", "tab:pequenos",
           "results/esc_pequenos_r1; experiments/sota_summary.csv", PEQUENOS,
           cols + com_base(b, BASE_PEQ, PEQUENOS),
           nota="Louvain e Leiden: média de 10 sementes; demais baselines: uma execução.")

    # Reais grandes
    b = baselines("sota_reais_grandes.csv")
    cols = [("Principal", rodada("esc_reais_r1")), ("Var.\\ base", rodada("esc_reais_r1", "P1A3I4S3"))]
    tabela("tab_reais", "AMI e número de comunidades (entre parênteses) nos grafos reais grandes.",
           "tab:reais", "results/esc_reais_r1; experiments/sota_reais_grandes.csv", REAIS,
           cols + com_base(b, BASE_OUT[:3] + BASE_OUT[4:5], REAIS), com_k=True,
           nota="Baselines: uma execução. Walktrap e CNM não terminaram em todos os grafos e foram omitidos.")

    # Ablação
    abl = [("Completo", "esc_{}_r1"), ("Sem Etapa 5", "esc_{}"), ("Sem $\\sigma$", "abl_sem_integridade_{}"),
           ("Sem $\\tau$", "abl_sem_atratividade_{}"), ("Sem 2-core", "abl_sem_2core_{}"),
           ("Sem insul.", "abl_sem_insularidade_{}")]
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
        cols += com_base(b, bm, grafos)
        for met, rot in [("nmi", "NMI$_{avg}$"), ("ari", "ARI")]:
            tabela(f"tab_{met}_{conj}", f"{rot} nos {nome}.", f"tab:{met}-{conj}",
                   f"results/esc_{conj}_r1; experiments/{arq}", grafos, cols, met=met)


if __name__ == "__main__":
    main()
    apendice()
    tabelas_leiden_twins()
