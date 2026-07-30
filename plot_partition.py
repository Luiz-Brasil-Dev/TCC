#!/usr/bin/env python3
from __future__ import annotations

import argparse
import colorsys
import sys
from collections import Counter
from pathlib import Path

import matplotlib.patheffects as patheffects
import matplotlib.pyplot as plt
import networkx as nx
import numpy as np

LIMIT = 500

plt.rcParams.update({
    "figure.dpi": 150,
    "font.family": "serif",
    "axes.titlesize": 12,
    "axes.edgecolor": "#333333",
    "grid.alpha": 0.3,
    "savefig.bbox": "tight",
    "savefig.format": "pdf"
})


def read_edges(path: Path) -> set[tuple[int, int]]:
    """Lê arestas u v (0-based, não dirigido); normaliza (min,max) e remove duplicatas."""
    edges: set[tuple[int, int]] = set()
    text = path.read_text(encoding="utf-8", errors="replace")
    for line_no, raw in enumerate(text.splitlines(), start=1):
        s = raw.strip()
        if not s or s.startswith("#"):
            continue
        parts = s.split()
        if len(parts) < 2:
            continue
        try:
            u, v = int(parts[0]), int(parts[1])
        except ValueError:
            print(f"Aviso: linha {line_no} com inteiros inválidos: {raw!r}", file=sys.stderr)
            continue
        if u == v:
            continue
        if u > v:
            u, v = v, u
        edges.add((u, v))
    return edges


def read_partition(path: Path) -> list[int]:
    """Duas colunas `índice comunidade` (denso) ou formato antigo: uma comunidade por linha (índice implícito)."""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    legacy_vals: list[int] = []
    pairs: list[tuple[int, int]] = []
    mode: str | None = None

    for line_no, raw in enumerate(lines, start=1):
        s = raw.strip()
        if not s or s.startswith("#"):
            continue
        parts = s.split()
        if mode is None:
            if len(parts) == 1:
                mode = "legacy"
            elif len(parts) == 2:
                mode = "pair"
            else:
                raise ValueError(
                    f"Linha {line_no} em {path}: esperadas 1 ou 2 colunas; obtido {len(parts)} ({raw!r})."
                )
        try:
            if mode == "legacy":
                if len(parts) != 1:
                    raise ValueError(
                        f"Linha {line_no}: formato antigo (uma coluna) — obtido {len(parts)} valores ({raw!r})."
                    )
                legacy_vals.append(int(parts[0]))
            else:
                if len(parts) != 2:
                    raise ValueError(
                        f"Linha {line_no}: formato índice comunidade — obtido {len(parts)} valores ({raw!r})."
                    )
                pairs.append((int(parts[0]), int(parts[1])))
        except ValueError as e:
            if str(e).startswith("Linha"):
                raise
            raise ValueError(f"Linha {line_no} em {path}: inteiros inválidos: {raw!r}") from e

    if mode is None:
        raise ValueError(f"Ficheiro de partição vazio ou só comentários: {path}")

    if mode == "legacy":
        return legacy_vals

    max_v = max(v for v, _ in pairs)
    n = max_v + 1
    if len(pairs) != n:
        raise ValueError(
            f"{path}: esperados {n} pares (vértices 0..{max_v}), lidos {len(pairs)}."
        )

    out = [0] * n
    seen = [False] * n
    for v, c in pairs:
        if v < 0 or v >= n:
            raise ValueError(f"{path}: índice de vértice {v} fora de [0, {n - 1}].")
        if seen[v]:
            raise ValueError(f"{path}: índice de vértice {v} repetido.")
        seen[v] = True
        out[v] = c

    for i in range(n):
        if not seen[i]:
            raise ValueError(f"{path}: falta o vértice {i}.")

    return out


def read_vertex_ids(path: Path) -> list[int]:
    """Linha i = ID original do vértice de índice denso i (output do particionador)."""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    out: list[int] = []
    for line_no, raw in enumerate(lines, start=1):
        s = raw.strip()
        if not s:
            raise ValueError(f"Linha {line_no} vazia em {path}")
        out.append(int(s))
    return out


def golden_ratio_colors(n: int) -> list[tuple[float, float, float]]:
    if n <= 0:
        return []
    hues = (np.arange(n, dtype=float) * 0.618033988749895) % 1.0
    cols = [colorsys.hsv_to_rgb(float(h), 0.72, 0.92) for h in hues]
    return cols


def community_color_map(communities: list[int]) -> tuple[list[tuple[float, float, float]], dict[int, tuple[float, float, float]]]:
    gray = (0.55, 0.55, 0.55)
    uniq = sorted(set(communities))
    has_orphan = -1 in uniq
    pos_ids = [c for c in uniq if c != -1]
    palette = golden_ratio_colors(len(pos_ids))
    id_to_rgb: dict[int, tuple[float, float, float]] = {cid: palette[j] for j, cid in enumerate(pos_ids)}
    if has_orphan:
        id_to_rgb[-1] = gray
    per_node = [id_to_rgb[c] for c in communities]
    return per_node, id_to_rgb


def build_graph(n: int, edge_set: set[tuple[int, int]]) -> nx.Graph:
    G = nx.Graph()
    G.add_nodes_from(range(n))
    for u, v in edge_set:
        if 0 <= u < n and 0 <= v < n:
            G.add_edge(u, v)
        else:
            print(
                f"Aviso: aresta ({u}, {v}) fora do intervalo de índices no ficheiro [0, {n - 1}] "
                f"(vértices 1…{n} na figura) — ignorada.",
                file=sys.stderr,
            )
    return G


def build_graph_with_vertex_ids(vertex_ids: list[int], edge_set: set[tuple[int, int]]) -> nx.Graph:
    """Nós = IDs originais do dataset; arestas só entre nós presentes em vertex_ids."""
    G = nx.Graph()
    node_set = set(vertex_ids)
    if len(node_set) != len(vertex_ids):
        print(
            "Aviso: vertex_ids.txt contém IDs repetidos — o grafo pode ficar inconsistente.",
            file=sys.stderr,
        )
    G.add_nodes_from(vertex_ids)
    for u, v in edge_set:
        if u in node_set and v in node_set:
            G.add_edge(u, v)
        else:
            print(
                f"Aviso: aresta ({u}, {v}) com vértice ausente do mapeamento — ignorada.",
                file=sys.stderr,
            )
    return G


def node_colors_ordered(G: nx.Graph, communities: list[int], vertex_ids: list[int] | None) -> list[tuple[float, float, float]]:
    """Ordena cores pela sequência de list(G.nodes()), como esperado pelo nx.draw_networkx_nodes."""
    _, id_to_rgb = community_color_map(communities)
    if vertex_ids is None:
        return [id_to_rgb[c] for c in communities]
    if len(vertex_ids) != len(communities):
        raise ValueError("vertex_ids e comunidades devem ter o mesmo comprimento.")
    comm_by_node = {vertex_ids[i]: communities[i] for i in range(len(communities))}
    return [id_to_rgb[comm_by_node[node]] for node in G.nodes()]


def _label_font_size(n_nodes: int) -> float:
    """Tamanho de letra pequeno quando há muitos vértices (reduz sobreposição)."""
    return max(3.2, min(7.5, 8.8 - n_nodes / 55.0))


def plot_community_histogram(
    communities: list[int],
    *,
    output: Path | None,
    title: str | None,
) -> None:
    """Histograma do tamanho por comunidade (rótulos >= 0); para grafos grandes sem layout spring."""
    valid = [c for c in communities if c >= 0]
    cnt = Counter(valid)
    ids = sorted(cnt.keys())
    sizes = [cnt[i] for i in ids]
    fig, ax = plt.subplots(figsize=(9, 5))
    ax.bar(range(len(ids)), sizes, color="steelblue", edgecolor="black", linewidth=0.6)
    ax.set_xticks(range(len(ids)))
    ax.set_xticklabels([str(i) for i in ids], rotation=45, ha="right", fontsize=8)
    ax.set_ylabel("vértices")
    ax.set_xlabel("ID da comunidade")
    if title:
        ax.set_title(title)
    else:
        ax.set_title(f"Distribuição por comunidade | {len(ids)} comunidades | n={len(communities)}")
    plt.tight_layout()
    plt.rcParams["savefig.format"] = "png"
    if output:
        fig.savefig(output, dpi=150, bbox_inches="tight")
    else:
        plt.show()
    plt.close(fig)


def plot_partition(
    G: nx.Graph,
    node_colors: list[tuple[float, float, float]],
    id_to_rgb: dict[int, tuple[float, float, float]],
    *,
    seed: int,
    output: Path | None,
    title: str | None,
    max_legend_items: int,
    show_labels: bool = True,
    use_original_vertex_labels: bool = False,
) -> None:
    pos = nx.spring_layout(G, k=0.3, iterations=100, seed=seed)
    fig, ax = plt.subplots(figsize=(10, 8))
    nx.draw_networkx_edges(G, pos, ax=ax, alpha=0.35, edge_color="black",  width=1)
    nx.draw_networkx_nodes(G, pos, ax=ax, node_size=120, node_color=node_colors, edgecolors="black", linewidths=0.8)
    if show_labels:
        n = G.number_of_nodes()
        fs = _label_font_size(n)
        if use_original_vertex_labels:
            labels = {node: str(node) for node in G.nodes()}
        else:
            labels = {i: str(i + 1) for i in G.nodes()}
        text_items = nx.draw_networkx_labels(
            G,
            pos,
            labels=labels,
            ax=ax,
            font_size=fs,
            font_color="0.05",
            font_weight="normal",
        )
        # Contorno claro para o texto ler-se sobre cores de nó variadas
        pe = [patheffects.withStroke(linewidth=1.25, foreground="white", alpha=0.85)]
        for t in text_items.values():
            t.set_path_effects(pe)
    ax.set_aspect("equal")
    ax.axis("off")

    n_comm = len([k for k in id_to_rgb if k != -1])
    orphan = -1 in id_to_rgb
    if title:
        ax.set_title(title)
    else:
        ax.set_title(f"Vértices: {G.number_of_nodes()} | Comunidades: {n_comm}" + (" (+ órfãos)" if orphan else ""))

    # Legenda: patches por comunidade (ordenados)
    from matplotlib.patches import Patch

    ordered_ids = sorted(id_to_rgb.keys(), key=lambda x: (x == -1, x))
    if len(ordered_ids) > max_legend_items:
        handles = [
            Patch(facecolor=id_to_rgb[i], edgecolor="black", linewidth=0.3, label=f"comunidade {i}")
            for i in ordered_ids[:max_legend_items]
        ]
        #ax.legend(handles=handles, loc="upper left", fontsize=8, framealpha=0.9, title="(truncada)")
        fig.text(0.5, 0.02, f"Total de comunidades distintas: {len(ordered_ids)}", ha="center", fontsize=9)
    else:
        handles = []
        for i in ordered_ids:
            if i == -1:
                handles.append(
                    Patch(facecolor=id_to_rgb[i], edgecolor="black", linewidth=0.3, label="sem comunidade (-1)")
                )
            else:
                handles.append(Patch(facecolor=id_to_rgb[i], edgecolor="black", linewidth=0.3, label=f"comunidade {i}"))
        #ax.legend(handles=handles, loc="upper left", fontsize=8, framealpha=0.9)

    plt.tight_layout()
    if output:
        fig.savefig(output, dpi=150, bbox_inches="tight")
    else:
        plt.show()
    plt.close(fig)


def main() -> int:
    p = argparse.ArgumentParser(
        description=(
            "Desenha o grafo com vértices coloridos por comunidade. "
            "Partição: por linha \"índice_denso comunidade\". "
            "Se existir vertex_ids.txt junto da partição (mesmo diretório), os nós usam os IDs originais do dataset."
        )
    )
    p.add_argument(
        "edges",
        nargs="?",
        default="edges.txt",
        type=Path,
        help="Ficheiro de arestas (uma aresta por linha: u v). Por default: edges.txt",
    )
    p.add_argument(
        "partition",
        nargs="?",
        default="partitions.txt",
        type=Path,
        help='Partição: por linha "índice_denso comunidade" (cada índice 0..n-1 uma vez). Por defeito: partitions.txt',
    )
    p.add_argument("-o", "--output", type=Path, default=None, help="Guardar figura (ex.: fig.png). Se omitido, abre janela interativa.")
    p.add_argument("--seed", type=int, default=42, help="Semente para spring_layout (reprodutibilidade).")
    p.add_argument("--title", type=str, default=None, help="Título personalizado da figura.")
    p.add_argument("--max-legend", type=int, default=35, help="Máximo de entradas na legenda antes de truncar.")
    p.add_argument(
        "--no-labels",
        dest="show_labels",
        action="store_false",
        help="Não mostrar o número (1…n) ao lado de cada vértice.",
    )
    p.set_defaults(show_labels=True)
    args = p.parse_args()

    if not args.edges.is_file():
        print(f"Erro: ficheiro de arestas não encontrado: {args.edges}", file=sys.stderr)
        return 1
    if not args.partition.is_file():
        print(f"Erro: ficheiro de partição não encontrado: {args.partition}", file=sys.stderr)
        return 1

    communities = read_partition(args.partition)
    n = len(communities)

    vertex_ids_path = args.partition.parent / "vertex_ids.txt"
    vertex_ids: list[int] | None = None
    if vertex_ids_path.is_file():
        vertex_ids = read_vertex_ids(vertex_ids_path)
        if len(vertex_ids) != n:
            print(
                f"Erro: {vertex_ids_path} tem {len(vertex_ids)} linhas mas a partição tem {n}.",
                file=sys.stderr,
            )
            return 1

    if n > LIMIT:
        if args.output is None:
            print(
                f"Aviso: n={n} > {LIMIT}: use -o ficheiro.png para histograma de comunidades "
                "(layout spring não é gerado automaticamente).",
                file=sys.stderr,
            )
            return 1
        plot_community_histogram(communities, output=args.output, title=args.title)
        return 0

    edge_set = read_edges(args.edges)
    if vertex_ids is not None:
        G = build_graph_with_vertex_ids(vertex_ids, edge_set)
    else:
        G = build_graph(n, edge_set)

    _, id_to_rgb = community_color_map(communities)
    node_colors = node_colors_ordered(G, communities, vertex_ids)

    plot_partition(
        G,
        node_colors,
        id_to_rgb,
        seed=args.seed,
        output=args.output,
        title=args.title,
        max_legend_items=args.max_legend,
        show_labels=args.show_labels,
        use_original_vertex_labels=vertex_ids is not None,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
