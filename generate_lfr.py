#!/usr/bin/env python3
"""Gera um grafo LFR (Lancichinetti–Fortunato–Radicchi) e exporta arestas e ground truth."""

from __future__ import annotations

import argparse
import sys
from dataclasses import dataclass
from pathlib import Path

import networkx as nx

# --- Valores padrão (usados quando o argumento não é informado na linha de comando) ---
# Número de vértices do grafo.
DEFAULT_N = 100
# Expoente da lei de potência dos graus (>1; menor = mais hubs).
DEFAULT_TAU1 = 2.5
# Expoente da lei de potência dos tamanhos de comunidade (>1).
DEFAULT_TAU2 = 1.5
# Fração de arestas inter-comunidade por nó [0,1]; maior = comunidades mais difíceis.
DEFAULT_MU = 0.1
# Grau médio desejado; controla a densidade do grafo.
DEFAULT_AVERAGE_DEGREE = 6.0
# Tamanho mínimo de cada comunidade gerada (≤ n/5 para n≈100).
DEFAULT_MIN_COMMUNITY = 10
# Semente aleatória para reproduzir o mesmo grafo.
DEFAULT_SEED = 7
# Ficheiro de saída: uma aresta por linha (u v).
DEFAULT_EDGES_FILE = Path("edges.txt")
# Ficheiro de saída: partição verdadeira (vértice comunidade).
DEFAULT_GROUND_TRUTH_FILE = Path("communities.txt")


@dataclass(frozen=True)
class LFRParams:
    n: int  # número de vértices
    tau1: float  # expoente da distribuição de graus
    tau2: float  # expoente da distribuição de tamanhos de comunidade
    mu: float  # mistura: fração de arestas entre comunidades
    average_degree: float  # grau médio aproximado
    min_community: int  # tamanho mínimo de comunidade
    seed: int  # semente para reprodutibilidade


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description=(
            "Gera um grafo LFR com networkx.LFR_benchmark_graph e exporta "
            "edges.txt e o ficheiro de comunidades (ground truth)."
        )
    )
    # Número de vértices do grafo.
    parser.add_argument(
        "-n", "--n",
        type=int,
        default=DEFAULT_N,
        metavar="N",
        help=f"número de vértices (padrão: {DEFAULT_N})",
    )
    # Expoente da lei de potência dos graus (>1; menor = mais hubs).
    parser.add_argument(
        "--tau1",
        type=float,
        default=DEFAULT_TAU1,
        metavar="TAU1",
        help=f"expoente da lei de potência dos graus (padrão: {DEFAULT_TAU1})",
    )
    # Expoente da lei de potência dos tamanhos de comunidade (>1).
    parser.add_argument(
        "--tau2",
        type=float,
        default=DEFAULT_TAU2,
        metavar="TAU2",
        help=f"expoente da lei de potência dos tamanhos de comunidade (padrão: {DEFAULT_TAU2})",
    )
    # Fração de arestas inter-comunidade [0,1]; maior = detecção mais difícil.
    parser.add_argument(
        "--mu",
        type=float,
        default=DEFAULT_MU,
        metavar="MU",
        help=f"fração de arestas inter-comunidade por nó, em [0, 1] (padrão: {DEFAULT_MU})",
    )
    # Grau médio desejado; controla quantas arestas o grafo tende a ter.
    parser.add_argument(
        "--average-degree",
        type=float,
        default=DEFAULT_AVERAGE_DEGREE,
        metavar="K",
        help=f"grau médio desejado (padrão: {DEFAULT_AVERAGE_DEGREE})",
    )
    # Nenhuma comunidade gerada será menor que este valor.
    parser.add_argument(
        "--min-community",
        type=int,
        default=DEFAULT_MIN_COMMUNITY,
        metavar="MIN",
        help=f"tamanho mínimo de comunidade (padrão: {DEFAULT_MIN_COMMUNITY})",
    )
    # Semente aleatória: mesmos parâmetros + mesma seed = mesmo grafo.
    parser.add_argument(
        "--seed",
        type=int,
        default=DEFAULT_SEED,
        metavar="SEED",
        help=f"semente do gerador aleatório (padrão: {DEFAULT_SEED})",
    )
    # Caminho do ficheiro de arestas (formato: u v).
    parser.add_argument(
        "--edges",
        type=Path,
        default=DEFAULT_EDGES_FILE,
        metavar="FICHEIRO",
        help=f"caminho do ficheiro de arestas (padrão: {DEFAULT_EDGES_FILE})",
    )
    # Caminho do ground truth (formato: vértice comunidade).
    parser.add_argument(
        "--ground-truth",
        type=Path,
        default=DEFAULT_GROUND_TRUTH_FILE,
        metavar="FICHEIRO",
        help=f"caminho do ground truth vértice/comunidade (padrão: {DEFAULT_GROUND_TRUTH_FILE})",
    )
    return parser.parse_args(argv)


def params_from_args(args: argparse.Namespace) -> LFRParams:
    return LFRParams(
        n=args.n,
        tau1=args.tau1,
        tau2=args.tau2,
        mu=args.mu,
        average_degree=args.average_degree,
        min_community=args.min_community,
        seed=args.seed,
    )


def validate_parameters(params: LFRParams) -> str | None:
    """Valida parâmetros antes de chamar o gerador; retorna mensagem de erro ou None."""
    if params.n <= 0:
        return f"n deve ser positivo (obtido: {params.n})."
    if params.tau1 <= 1:
        return f"tau1 deve ser estritamente maior que 1 (obtido: {params.tau1})."
    if params.tau2 <= 1:
        return f"tau2 deve ser estritamente maior que 1 (obtido: {params.tau2})."
    if not 0.0 <= params.mu <= 1.0:
        return f"mu deve estar no intervalo [0, 1] (obtido: {params.mu})."
    if params.average_degree < 0 or params.average_degree > params.n:
        return (
            f"average_degree deve estar no intervalo [0, n] "
            f"(obtido: {params.average_degree}, n={params.n})."
        )
    if params.min_community <= 0:
        return f"min_community deve ser positivo (obtido: {params.min_community})."
    if params.min_community > params.n:
        return (
            f"min_community ({params.min_community}) não pode ser maior que n ({params.n}). "
            "Reduza min_community ou aumente n."
        )
    return None


def generate_graph(params: LFRParams) -> nx.Graph:
    """Gera o grafo LFR com os parâmetros informados."""
    param_error = validate_parameters(params)
    if param_error is not None:
        raise ValueError(param_error)

    try:
        return nx.LFR_benchmark_graph(
            params.n,
            params.tau1,
            params.tau2,
            params.mu,
            average_degree=params.average_degree,
            min_community=params.min_community,
            seed=params.seed,
        )
    except nx.NetworkXException as exc:
        message = str(exc).lower()
        if "power law" in message or "max iters" in message or "could not" in message:
            raise RuntimeError(
                "A geração do grafo LFR não convergiu com os parâmetros atuais. "
                "Tente ajustar n, average_degree, min_community, mu, tau1 ou tau2, "
                "ou altere a seed."
            ) from exc
        raise RuntimeError(f"Falha ao gerar o grafo LFR: {exc}") from exc


def build_community_map(graph: nx.Graph) -> dict[int, int]:
    """
    Extrai o rótulo de comunidade (0, 1, 2, ...) para cada vértice.

    No NetworkX, cada nó recebe o atributo ``community`` contendo um *conjunto*
    com os IDs de todos os vértices que pertencem à mesma comunidade. Dois nós
    compartilham exatamente o mesmo conjunto quando estão na mesma comunidade.

    Para obter IDs inteiros sequenciais a partir de 0, agrupamos os conjuntos
    únicos (usando frozenset para poder indexá-los) e atribuímos um ID a cada
    grupo. A ordenação pelo menor vértice de cada conjunto garante IDs estáveis.
    """
    unique_communities = sorted(
        {frozenset(graph.nodes[node]["community"]) for node in graph.nodes()},
        key=min,
    )
    set_to_id = {comm_set: community_id for community_id, comm_set in enumerate(unique_communities)}

    return {
        node: set_to_id[frozenset(graph.nodes[node]["community"])]
        for node in graph.nodes()
    }


def export_edges(graph: nx.Graph, path: Path) -> None:
    """Salva arestas no formato ``<origem> <destino>`` (uma por linha, u < v)."""
    lines = [
        f"{u} {v}\n"
        for u, v in sorted((min(a, b), max(a, b)) for a, b in graph.edges())
    ]
    path.write_text("".join(lines), encoding="utf-8")


def export_ground_truth(graph: nx.Graph, path: Path) -> int:
    """
    Salva ``<vértice> <comunidade>`` com vértices ordenados.
    Retorna o número de comunidades distintas.
    """
    community_by_node = build_community_map(graph)
    lines = [
        f"{node} {community_by_node[node]}\n"
        for node in sorted(community_by_node)
    ]
    path.write_text("".join(lines), encoding="utf-8")
    return len(set(community_by_node.values()))


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    params = params_from_args(args)

    try:
        graph = generate_graph(params)
    except (ValueError, RuntimeError) as exc:
        print(f"Erro: {exc}", file=sys.stderr)
        return 1

    export_edges(graph, args.edges)
    num_communities = export_ground_truth(graph, args.ground_truth)

    print(f"Vértices: {graph.number_of_nodes()}")
    print(f"Arestas: {graph.number_of_edges()}")
    print(f"Comunidades: {num_communities}")
    print(f"Parâmetros: n={params.n}, mu={params.mu}, average_degree={params.average_degree}, "
          f"min_community={params.min_community}, seed={params.seed}")
    print(f"Arquivos gerados: {args.edges}, {args.ground_truth}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
