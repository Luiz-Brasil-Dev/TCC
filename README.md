# Particionamento de grafos por triângulos (TCC)

Detecção de comunidades em grafos não dirigidos a partir da **participação em triângulos**. O particionador cria comunidades iniciais por fecho triangular, refina-as maximizando o objetivo **twins = σ · τ** (integridade × atratividade) e funde comunidades pouco **insulares**. Implementação em C11, com scripts Python/Bash para experimentos e comparação com métodos do estado da arte (Louvain, Leiden, Infomap, …).

## Documentação

| Documento | Conteúdo |
|-----------|----------|
| [docs/algoritmo.md](docs/algoritmo.md) | Pipeline completo, etapa por etapa, e métricas |
| [docs/variantes.md](docs/variantes.md) | **Registro das variantes** P / A / I / S: definições, estado, flags, achados |
| [docs/arquitetura.md](docs/arquitetura.md) | Módulos C, estruturas de dados, formatos de arquivo, build |
| [docs/experimentos.md](docs/experimentos.md) | Datasets, scripts, pastas de resultados, reprodutibilidade |
| [docs/decisoes.md](docs/decisoes.md) | **Registro de decisões** (DEC-001…) e pendências |
| [docs/desempenho.md](docs/desempenho.md) | **Registro de desempenho**: otimizações, ganhos medidos e verificação |
| [docs/investigacoes.md](docs/investigacoes.md) | **Investigações de qualidade** (INV-001…): por que um resultado é bom ou ruim |
| [docs/plano_escala.md](docs/plano_escala.md) | Contexto para os testes em escala: variantes escolhidas, curva de escala, bloqueios e datasets |
| [docs/pseudocodigo_particionador.md](docs/pseudocodigo_particionador.md) | Pseudocódigo com complexidade (versão TeX ao lado) |
| [docs/grafos_de_teste.md](docs/grafos_de_teste.md) | Grafos sintéticos F12–F21 |
| [CHANGELOG.md](CHANGELOG.md) | Histórico de mudanças |

## Compilação

Requisitos: GCC (C11) e Make. Python 3 é opcional (figuras, LFR e baselines; ver [requirements.txt](requirements.txt)).

```bash
make            # optim, sim, eval_nmi
make tools      # conversor, generator (utilitários avulsos)
make asan       # optim_asan: sanitizers + auto-verificações internas
make clean
```

## Uso rápido

```bash
make
./optim Tests/Karate/edges.txt saida/Karate/                 # variantes default P1 A1 I1 S1
./optim Tests/Karate/edges.txt saida/Karate/ --A3 --I2 --S2  # outra combinação
./eval_nmi Tests/Karate/communities.txt saida/Karate/partitions.txt
./sim Tests/Karate/edges.txt saida/Karate/partitions.txt     # Q, σ, τ, twins (total e por comunidade)
.venv/bin/python scripts/tcc.py run --rodada exemplo --grafos Karate --debug --plots  # rodada registrada
```

### `optim`

```text
./optim edges.txt [diretorio_saida/] [--debug|-d] [--P1|--P2] [--A1|--A2|--A3] [--I1|--I2|--I3] [--S1|--S2]
```

- Imprime `Modularity` e `Twins` da partição final.
- Com diretório: grava `partitions.txt` (uma linha `índice_denso comunidade`) e `vertex_ids.txt` (índice denso → ID original).
- Com `--debug`: métricas por etapa no terminal, `Fase1.txt`, `Fase2.txt`, `Fase{1..5}_debug.txt`, checkpoints `fase3_loopNN` / `fase4_loopNN` (`.txt` + `.png`) e NMI se houver `communities.txt` ao lado de `edges.txt`. **Rode a partir da raiz do repositório** (chama `./eval_nmi` e `plot_partition.py`).

| Eixo | Flags | Default | Afeta |
|------|-------|---------|-------|
| Partição inicial | `--P1` fecho triangular · `--P2` singletons no 2-core | P1 | Etapa 1 |
| Atratividade τ | `--A1` · `--A2` · `--A3` | A1 | objetivo twins |
| Insularidade | `--I1` · `--I2` · `--I3` | I1 | fusões (Etapa 4) |
| Integridade σ | `--S1` eficiência · `--S2` densidade | S1 | objetivo twins |

Detalhes e fórmulas: [docs/variantes.md](docs/variantes.md).

### Outros executáveis

| Comando | Função |
|---------|--------|
| `./sim edges.txt particao.txt [--A*] [--S*]` | Avalia uma partição pronta: Q, σ, τ, twins e σ_k/τ_k por comunidade |
| `./eval_nmi ground_truth.txt particao.txt` | NMI = 2·I(X;Y) / (H(X)+H(Y)); duas partições constantes → 1 |
| `python3 plot_partition.py edges.txt particao.txt -o fig.png` | Figura do grafo colorido por comunidade |

## Estrutura do repositório

```
.
├── optim.c  partitioner.c/.h      particionador (executável + pipeline)
├── graph_stats.c/.h               estatísticas incrementais da partição
├── objective.c/.h                 Q, σ, τ, twins
├── graph_load.c/.h  reader.c/.h   leitura de arestas e partições
├── variants.h  util.c/.h          variantes P/A/I/S; utilitários
├── sim.c  eval_nmi.c              avaliação de partições
├── conversor.c  generator.c       utilitários avulsos
├── plot_partition.py  generate_lfr.py
├── scripts/tcc.py                 executar e comparar experimentos (rodadas)
├── run_sota_compare.sh  scripts/  comparação com o estado da arte; importação de dados
├── results/<rodada>/              rodadas: manifest.json + summary.csv versionados; execuções não
├── experiments/                   relatórios SOTA e tabelas TeX
├── docs/                          documentação
└── Tests/  Benchmarks/            datasets e saídas dos baselines — NÃO versionados
```

## Antes de alterar o algoritmo

```bash
T=".venv/bin/python scripts/tcc.py"
make && $T run --rodada antes --grafos rapido --todas-variantes -j 4
# … alterações …
make && $T run --rodada depois --grafos rapido --todas-variantes -j 4
$T compare antes depois
```

Refatorações devem dar "0 diferentes". Matrizes, rodadas existentes e SOTA: [docs/experimentos.md](docs/experimentos.md). Mudanças de método devem ser registradas em [docs/decisoes.md](docs/decisoes.md) e, se criarem uma variante, em [docs/variantes.md](docs/variantes.md#como-adicionar-uma-variante).
