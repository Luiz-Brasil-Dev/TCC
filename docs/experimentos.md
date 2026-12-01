# Experimentos, dados e reprodutibilidade

Como os grafos de teste estão organizados, como executar e comparar experimentos e onde os resultados ficam. Os datasets de `Tests/` e as pastas de execução **não** são versionados; só os resumos de cada rodada são (ver [decisoes.md › DEC-014](decisoes.md#dec-014) e [DEC-026](decisoes.md#dec-026)).

> ⚠️ **Backup.** Como `Tests/` não vai para o git, os grafos sintéticos feitos à mão (F1–F24) e os ground truths importados existem **só nesta máquina**. Mantenha uma cópia fora do repositório (ex.: `tar czf tests_backup.tgz Tests/` num drive pessoal).

## Grafos de teste (`Tests/<nome>/`)

Cada pasta contém `edges.txt` e, quando existe, `communities.txt` (ground truth, no espaço de índices densos — ver [arquitetura.md › Formatos](arquitetura.md#formatos-de-arquivo)) e `edges.bin`. Nenhum resultado é gravado dentro de `Tests/`.

### Benchmarks reais e LFR

| Grafo | n | m | GT (K) | Origem |
|-------|---|---|--------|--------|
| Karate | 34 | 77 | 2 | Zachary |
| Dolphins | 62 | 158 | 2 | Lusseau (facções) |
| Polbooks | 105 | 441 | 3 | Krebs (SuiteSparse/Newman) — `scripts/import_benchmarks.py` |
| Football | 115 | 612 | 12 | Girvan–Newman (conferências) |
| Celegans | 453 | 2025 | 10 | Rede metabólica; **pseudo-GT** (fora da tabela NMI principal) — `import_benchmarks.py` |
| Email-Eu-core | 986 | 16064 | 42 | SNAP (departamentos) — `import_benchmarks.py` |
| Polblogs | 1224 | 16715 | 2 | Adamic–Glance (SuiteSparse) — `import_benchmarks.py` |
| LFR1 | 100 | 199 | 8 | `generate_lfr.py` (parâmetros não registrados) |
| LFR2 | 500 | 2813 | 17 | `generate_lfr.py` (parâmetros não registrados) |
| LFR3 | 100 | 203 | 8 | `generate_lfr.py -n 100 --mu 0.3 --seed 7` (`scripts/ensure_sota_extras.sh`) |
| LFR4 | 100 | 211 | 8 | `generate_lfr.py -n 100 --mu 0.5 --seed 7` (`scripts/ensure_sota_extras.sh`) |

Fontes externas: `scripts/fetch_benchmark_sources.sh` baixa para `$TCC_DATASETS` (default `/tmp/tcc_datasets`) e `scripts/import_benchmarks.py` converte para `Tests/`.

### Grafos sintéticos F*

Casos pequenos construídos para exercitar situações específicas (articulações, órfãos, 2-core, simetria). Descrição detalhada de F12–F21 em [grafos_de_teste.md](grafos_de_teste.md).

| Grupo | n | Ground truth | Observação |
|-------|---|--------------|------------|
| F1, F1a–F1d | 120 | sim (2–26) | Anel de 24 cliques K5 (`generator.c`); variantes de GT |
| F2 | 215 | sim (24) | Anel com uma clique K100 (hub) |
| F3, F3a–F3d | 9 | sim | Bowtie / ponte local com variações de GT |
| F4–F8 | 7–8 | não | Perturbações incrementais de F3 |
| F9 | 12 | não | Cadeia de K3 |
| F10, F10S, F11, F11S | 14 | não | Caminho + subgrafos densos (± corda) |
| F12–F21 | 6–12 | sim | Articulações, controles negativos — ver [grafos_de_teste.md](grafos_de_teste.md) |
| F22–F24 | 10–15 | não | Casos adicionais (sem descrição registrada) |
| AnelST-* (grupo `aneis_st`) | 120–600 | sim (24 ou 100) | Anéis de cliques com ligações entre cliques que não formam triângulo; gerados com `tcc.py gerar-anel` (DEC-042, [prioridades/p5_aneis_sem_triangulo.md](prioridades/p5_aneis_sem_triangulo.md)) |
| LFR-E1k … LFR-E64k (grupo `lfr_escala`) | 1.000–64.000 | sim | Curva de escala, μ = 0,1; gerados com `tcc.py gerar-lfr` (DEC-042, [prioridades/p2_escala_ground_truth.md](prioridades/p2_escala_ground_truth.md)) |

Os geradores gravam os parâmetros em `Tests/<grafo>/gerador.json`:

```bash
.venv/bin/python scripts/tcc.py gerar-anel --nome AnelST-E5 --cliques 24 --tamanho 5 --emparelhado 5   # ou --aleatorio e
.venv/bin/python scripts/tcc.py gerar-lfr  --nome LFR-E8k --n 8000    # τ₁=3, τ₂=1,5, μ=0,1, grau 10 (máx. 50), comunidades 20–100, semente 42
```

## Executar experimentos: `scripts/tcc.py`

Toda execução do particionador para fins de teste passa por **uma ferramenta só** ([`scripts/tcc.py`](../scripts/tcc.py)), que substituiu sete scripts antigos (DEC-024). Ela organiza as execuções em **rodadas**:

```
results/<rodada>/
├── manifest.json        modo (fast|debug), descrição, e cada invocação: data, comando, commit, hash do optim
├── summary.csv          uma linha por (variante, grafo): status, segundos, n, K, Q, σ, τ, twins, NMI, AMI, ARI
└── <P1A1I1S1>/<grafo>/  partitions.txt, vertex_ids.txt, metrics.json, optim_stdout.txt (+ Fase*, PNGs em debug)
```

- **Modo** é uma propriedade da rodada (registrada no manifest), não parte do nome da pasta: `fast` = `optim` sem `--debug` (o antigo "F"); `debug` = com `--debug`. Uma rodada não mistura modos.
- **Variante** é sempre o código completo `P?A?I?S?`, então duas execuções nunca se confundem.
- **Versionamento:** `manifest.json` e `summary.csv` de cada rodada vão para o git; as pastas de execução não (DEC-026).

### Comandos

```bash
T=".venv/bin/python scripts/tcc.py"

# Uma execução, com tudo de debug e figuras (substitui run_optim_plots.sh)
$T run --rodada karate_debug --grafos Karate --debug --plots

# Matriz A×I com P1/S1 em todos os grafos, 4 em paralelo (substitui run_tests_matrix.sh)
$T run --rodada matriz_AxI --grafos todos --A 1,2,3 --I 1,2,3 -j 4 --descricao "após mudança X"

# Mesma matriz com S2 nos 10 principais (substitui scripts/run_matrix_s2.sh)
$T run --rodada matriz_AxI_S2 --grafos principais --A 1,2,3 --I 1,2,3 --S 2 -j 4

# Variantes específicas; grafos fora de Tests/ por caminho
$T run --rodada teste --variantes P1A1I1S1,P2A3I2S2 --grafos Karate,/caminho/para/meu_grafo

# Retomar uma rodada interrompida ou acrescentar grafos/variantes
$T run --rodada matriz_AxI --grafos todos --A 1,2,3 --I 1,2,3 --continuar

# Comparar duas rodadas: partições bit a bit + deltas de K, NMI, Q, twins (exit 1 se diferir)
$T compare matriz_AxI matriz_AxI_v2 --out diff.csv

$T list            # rodadas existentes
$T resumo NOME     # regenera summary.csv a partir dos metrics.json
```

**Seleção de grafos** (`--grafos`, lista separada por vírgulas): nomes de pastas de `Tests/`, caminhos para pastas com `edges.txt`, ou grupos — `principais` (os 10 das tabelas SOTA, default), `rapido` (16 pequenos/médios), `sinteticos` (F*), `todos`.

**Seleção de variantes:** `--P/--A/--I/--S` com listas (produto cartesiano; eixo omitido = default P1A1I1S1), `--todas-variantes` (36) ou `--variantes` com códigos explícitos.

**Tempo:** `segundos` mede só o `optim`. Nas rodadas legadas, o tempo veio do antigo `matrix_summary.csv` e inclui figuras e NMI (ver o manifest de cada uma).

### Teste de regressão (antes de alterar o código)

```bash
make && $T run --rodada antes  --grafos rapido --todas-variantes -j 4
# … alterações …
make && $T run --rodada depois --grafos rapido --todas-variantes -j 4
$T compare antes depois          # refatoração: "0 diferentes"
```

Leva cerca de 10 s. Para incluir Celegans e LFR2: `--grafos rapido,Celegans,LFR2`.

## Comparação com o estado da arte (SOTA)

| Script | Faz | Saída |
|--------|-----|-------|
| `run_sota_compare.sh` | `ensure_sota_extras.sh` + `run_sota_baselines.py` | `Benchmarks/`, `experiments/sota_summary.csv`, `experiments/comparacao_sota_table*.tex` |
| `scripts/ensure_sota_extras.sh` | Gera LFR3/LFR4 se faltarem e completa na rodada as partições do nosso método que faltarem | `Tests/LFR3`, `Tests/LFR4`, `results/<rodada>/` |
| `scripts/run_sota_baselines.py` | Baselines cdlib + linhas `Twins_<variante>` lidas da rodada | idem |
| `scripts/generate_comparacao_sota_md.py` | Relatório SOTA × matriz A×I de uma rodada | `experiments/comparacao_sota.{md,tex}` |

```bash
RODADA=legado_fast_S1 VARIANTES=P1A1I1S1,P1A3I2S1 ./run_sota_compare.sh   # defaults mostrados
.venv/bin/python scripts/generate_comparacao_sota_md.py --rodada legado_fast_S1 --P 1 --S 1
```

Baselines: Louvain e Leiden-Q (10 seeds nos grafos principais), CNM (greedy modularity), Label Propagation, Infomap, Walktrap e Leiden-CPM (γ = 0.01, 0.1, 1). Métricas: NMI (`eval_nmi`), AMI e ARI (scikit-learn), Q e twins (`sim`). As linhas do nosso método chamam-se `Twins_<variante curta>` (ex.: `Twins_A1I1` = P1A1I1S1).

## Dados auxiliares

| Script | Faz |
|--------|-----|
| `scripts/fetch_benchmark_sources.sh` | Baixa SNAP/SuiteSparse para `$TCC_DATASETS` (default `/tmp/tcc_datasets`) |
| `scripts/import_benchmarks.py` | Converte para `Tests/<nome>/edges.txt` + `communities.txt` |
| `scripts/verify_gt_alignment.py` | Confere n do GT vs grafo (Email-Eu-core, Polblogs) |
| `generate_lfr.py` | Gera grafos LFR |

Ambiente Python: `python3 -m venv .venv && .venv/bin/pip install -r requirements.txt`.

## Rodadas existentes

As pastas antigas `Tests*` foram migradas em 2026-10-26 (DEC-026), sem apagar nada: cada execução foi movida para o formato novo, com `metrics.json` recalculado e o tempo original quando disponível.

| Rodada | Modo | Conteúdo | Origem |
|--------|------|----------|--------|
| `legado_fast_S1` | fast | Matriz A1–A3 × I1–I3, P1, S1, 44 grafos — **usada nas tabelas SOTA** | `TestsFA?I?/` (set–out/2026) |
| `legado_debug_S1` | debug | Mesma matriz com `--debug` (Fase*, PNGs) | `TestsA?I?S1/` (set/2026) |
| `legado_fast_S2` | fast | Matriz A1–A3 × I1–I3, P1, **S2**, 10 grafos principais | `TestsA?I?S2/` (29/09/2026) |
| `legado_avulso` | debug | F24 com A2/I2 (P1/S1 presumidos) | `TestsA2I2/` (02/10/2026) |
| `verif_fast_S1` | fast | Mesma matriz de `legado_fast_S1` refeita com o código atual em 45 grafos; partições idênticas; tempo medido só do `optim` | 2026-10-26 |
| `legado_tests_inplace` | — | Saídas antigas que estavam dentro de `Tests/<grafo>/` (variante desconhecida; sem summary) | `Tests/*/` |
| `legado_arquivo` | — | Scripts antigos, logs e `matrix_summary.csv` originais (sem manifest; não aparece no `list`) | raiz, `scripts/`, `experiments/` |

`Tests/<grafo>/` agora contém **só dados**: `edges.txt`, `edges.bin` (quando há) e `communities.txt`.

## Resultados versionados

| Arquivo | Conteúdo |
|---------|----------|
| `results/*/manifest.json`, `results/*/summary.csv` | Parâmetros e métricas de cada rodada |
| `experiments/sota_summary.csv` | Métricas dos baselines e do nosso método |
| `experiments/comparacao_sota.md` / `.tex`, `comparacao_sota_table*.tex` | Relatórios gerados (regenerar com `generate_comparacao_sota_md.py`) |
| `experiments/comparacao_variantes_benchmarks.tex`, `variantes_karate_football_lfr1.tex` | Tabelas para o texto do TCC |

## Reproduzir do zero

```bash
make
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
T=".venv/bin/python scripts/tcc.py"
$T run --rodada matriz_AxI    --grafos todos      --A 1,2,3 --I 1,2,3 -j 4   # horas: Polblogs e Email-Eu-core dominam
$T run --rodada matriz_AxI_S2 --grafos principais --A 1,2,3 --I 1,2,3 --S 2 -j 4
RODADA=matriz_AxI ./run_sota_compare.sh
.venv/bin/python scripts/generate_comparacao_sota_md.py --rodada matriz_AxI
```
