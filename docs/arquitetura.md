# Arquitetura do código

Visão de engenharia do repositório: módulos C, estruturas de dados, formatos de arquivo e ferramentas auxiliares. Para o algoritmo em si, ver [algoritmo.md](algoritmo.md).

## Módulos C

| Arquivo | Responsabilidade |
|---------|------------------|
| [`optim.c`](../optim.c) | Executável principal: lê flags, chama `partition_by_triangles`, imprime Q e twins finais e (com `--debug`) o NMI. |
| [`partitioner.c`](../partitioner.c) / `.h` | Pipeline completo (Etapas 1–5), gravação de partições e checkpoints de debug. |
| [`graph_stats.c`](../graph_stats.c) / `.h` | `GraphStats`: estatísticas de uma partição (arestas, triângulos, `tvk`, eficiência) e sua **atualização incremental** quando um vértice muda de comunidade ou duas comunidades se fundem. |
| [`objective.c`](../objective.c) / `.h` | Métricas a partir de `GraphStats`: modularidade Q, integridade σ, atratividade τ, twins. |
| [`graph_load.c`](../graph_load.c) / `.h` | Leitura de arestas (texto/binário), deduplicação e renumeração densa; gravação de `vertex_ids.txt`. |
| [`reader.c`](../reader.c) / `.h` | Tipo `Partition` e leitura de partições (`load_partition`). |
| [`variants.h`](../variants.h) | Enums das variantes P/A/I/S, nomes e parse das flags `--X<n>`. |
| [`util.c`](../util.c) / `.h` | Utilitários partilhados: comparador, busca binária, adjacências ordenadas, `join_path`. |
| [`sim.c`](../sim.c) | Executável: avalia uma partição pronta (Q, σ, τ, twins, e σ_k/τ_k por comunidade). |
| [`eval_nmi.c`](../eval_nmi.c) | Executável: NMI entre duas partições (normalização pela média das entropias). |
| [`conversor.c`](../conversor.c) | Utilitário avulso: `edges.txt` → `edges.bin`. |
| [`generator.c`](../generator.c) | Utilitário avulso: gera um "anel de cliques" (`edges.txt` + `communities.txt`) no diretório atual. |

### Dependências entre módulos

```
optim ──► partitioner ──► graph_stats ──► graph_load, util
  │            │      └──► objective ──► graph_stats
  │            └─────────► reader (Partition), variants.h
  └──► graph_stats, objective (métricas finais)

sim      ──► reader, graph_stats, objective
eval_nmi ──► reader, util
```

## Estruturas de dados centrais

### `Partition` (`reader.h`)

`community[v]` para `v ∈ 0 … n−1`, `num_communities = K`. O rótulo `-1` significa "sem comunidade" (órfão ou fora do 2-core) e só aparece nas etapas intermediárias.

### `GraphStats` (`graph_stats.h`)

Todas as contagens ignoram vértices `-1`.

| Campo | Dimensão | Uso |
|-------|----------|-----|
| `m` | escalar | arestas com ambos os extremos rotulados (modularidade) |
| `internal_edges`, `degree_sum`, `community_size` | K | modularidade, S2, I2 |
| `community_efficiency` | K | E_k (S1); vazio em S2 |
| `tvk` | n × K | intensidade triangular t_{v,k} (atratividade) |
| `inter_edges` | K × K | arestas entre comunidades (vizinhança na Etapa 4, I2) |
| `internal_triangles` | K | T_in (I1, I3) |
| `cross_triangles` | K × K | T_cross (I1) |
| `cross_triangle_cut_edges` | K × K | E_tri (I3) — mantido só em I3, nas fusões (global na 1.ª fusão de cada chamada da Etapa 4, delta local nas seguintes); **não** em moves individuais (DEC-029) |

Memória: O(n·K + K²). Em grafos grandes com muitas comunidades iniciais (ex.: P2) o termo `n·K` domina.

**Atualização incremental** (sem reconstruir do zero):

- `graph_stats_move_vertex_structural` — muda o rótulo de um vértice e corrige arestas, triângulos e `tvk` incidentes (O(d_v² log Δ + d_v + Σ_{a ∈ N_int(v)} d_a), `tvk` agregado por vértice, DEC-030); **não** recalcula E_k.
- `graph_stats_recompute_efficiency` — BFS para E_k de uma comunidade (só S1).
- `graph_stats_move_vertex` — as duas anteriores (para as comunidades de origem e destino).
- `graph_stats_merge_communities` — move todos os vértices de `from` para `into`; `cross_triangle_cut_edges` conforme `CutEdgesUpdate` (nenhum / global / local). E_k fica desatualizado.
- `graph_stats_compact_labels` — após a compactação de rótulos da Etapa 4, reindexa todos os campos e recalcula E_k das comunidades que absorveram outras; substitui o rebuild completo (DEC-029).

As funções que recalculam E_k exigem um `GraphStatsWorkspace` (buffers reaproveitados); o particionador cria **um** workspace por execução.

## Formatos de arquivo

| Arquivo | Formato |
|---------|---------|
| `edges.txt` | Uma aresta por linha: `u v` (inteiros ≥ 0, quaisquer IDs). Linhas `#…` ignoradas. Laços e duplicatas descartados. |
| `edges.bin` | Pares `int32_t` (u, v) consecutivos (gerado por `conversor`). Escolhido pela extensão `.bin`. |
| `partitions.txt`, `Fase*.txt`, `fase*_loopNN.txt` | Uma linha `índice_denso comunidade` por vértice (cada índice `0 … n−1` uma vez). `-1` = sem comunidade (só em fases intermediárias). |
| `communities.txt` (ground truth) | Mesmo formato acima **ou** formato legado: uma comunidade por linha, vértice implícito pela ordem. Ambos aceitos por `load_partition`, `sim`, `eval_nmi` e `plot_partition.py`. |
| `vertex_ids.txt` | Linha `i` = ID original do vértice de índice denso `i`. |
| `Fase{1..5}_debug.txt` | Texto livre de diagnóstico (só com `--debug`). Vértices aparecem como `índice + 1`, igual aos rótulos dos PNGs. |

**Importante:** o ground truth precisa estar no mesmo espaço de **índices densos** que a partição (linha `i` = vértice denso `i`, ou seja, o `i`-ésimo menor ID que aparece nas arestas). Só quando os IDs do `edges.txt` são `0 … n−1` contíguos é que índice denso = ID original. Em `Tests/`, vários grafos **não** são contíguos (Dolphins, F3–F11, F13, F22–F24 começam em 1 ou têm lacunas; Email-Eu-core e Polblogs têm IDs até 1004 e 1489); os `communities.txt` existentes foram conferidos (2026-10-26) e estão no espaço denso. `scripts/verify_gt_alignment.py` verifica Email-Eu-core e Polblogs.

## Ferramentas Python

| Arquivo | Função |
|---------|--------|
| [`plot_partition.py`](../plot_partition.py) | Desenha o grafo colorido por comunidade (PNG). Usa `vertex_ids.txt` se existir. Chamado pelo `optim --debug` e por `scripts/tcc.py run --plots`. |
| [`generate_lfr.py`](../generate_lfr.py) | Gera grafos LFR (networkx) com ground truth. |
| [`scripts/tcc.py`](../scripts/tcc.py) | Execução e comparação de experimentos (rodadas em `results/`) — ver [experimentos.md](experimentos.md). |
| [`scripts/`](../scripts/) (demais) | Baselines SOTA e importação de dados. |

Dependências: [`requirements.txt`](../requirements.txt) (versões do `.venv` usado nos experimentos).

## Build

```bash
make           # optim, sim, eval_nmi
make tools     # conversor, generator
make asan      # optim_asan: AddressSanitizer + UBSan + auto-verificações internas
make clean
```

O `Makefile` gera dependências de header automaticamente (`-MMD -MP`), então alterar qualquer `.h` recompila o que for necessário.
