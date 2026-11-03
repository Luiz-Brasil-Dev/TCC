# Registro de decisões

Cada decisão de projeto, de código ou de organização do repositório fica registrada aqui, com contexto, alternativa escolhida e consequências. Decisões novas recebem o próximo número (`DEC-0NN`) e **não se apaga** uma decisão antiga: se ela for revista, marca-se como *Substituída por DEC-xxx*.

Formato: **Status** (Vigente / Substituída / Pendente) · **Data** · **Contexto** · **Decisão** · **Consequências**.

Decisões DEC-001 a DEC-011 foram **registradas retroativamente** em 2026-10-26, a partir do código, da documentação existente e do histórico do git; a data indicada é a do commit em que aparecem (ou "não commitado" se só existiam na árvore de trabalho).

---

## Índice

| ID | Tema | Status |
|----|------|--------|
| [DEC-001](#dec-001) | Grafo denso com renumeração de IDs | Vigente |
| [DEC-002](#dec-002) | Formato de partição em duas colunas, com leitura do legado | Vigente |
| [DEC-003](#dec-003) | 2-core: periferia excluída até a etapa final | Vigente |
| [DEC-004](#dec-004) | Objetivo twins = σ·τ, melhoria estrita, empate pelo menor índice | Vigente |
| [DEC-005](#dec-005) | Ordem por fronteira dinâmica nas Etapas 2 e 5 | Vigente |
| [DEC-006](#dec-006) | Integridade: eficiência global (S1) e densidade (S2) | Vigente |
| [DEC-007](#dec-007) | Atratividade via intensidade triangular `tvk` (A1–A3) | Vigente |
| [DEC-008](#dec-008) | Insularidade como filtro de fusão sequencial (I1–I3) | Vigente |
| [DEC-009](#dec-009) | Etapa 3 local: comunidades afetadas e destinos vizinhos | Vigente |
| [DEC-010](#dec-010) | Limites de segurança: 512 voltas, 4n varreduras | Vigente |
| [DEC-011](#dec-011) | Estatísticas incrementais com auto-verificação | Vigente |
| [DEC-012](#dec-012) | Módulo `util.c` para código duplicado | Vigente |
| [DEC-013](#dec-013) | Makefile com dependências automáticas e alvos `tools`/`asan` | Vigente |
| [DEC-014](#dec-014) | Política do git: testes e resultados fora do versionamento | Vigente |
| [DEC-015](#dec-015) | Refatorações exigem regressão bit a bit | Vigente (ferramenta atualizada por DEC-024) |
| [DEC-016](#dec-016) | Remoção de campos mortos de `GraphStats` | Vigente |
| [DEC-017](#dec-017) | Um único `GraphStatsWorkspace` por execução | Vigente |
| [DEC-018](#dec-018) | Preservar a ordem das operações de ponto flutuante | Vigente |
| [DEC-019](#dec-019) | Leitor de arestas: comentários `#` e aviso em token inválido | Vigente |
| [DEC-020](#dec-020) | Parse centralizado das flags de variante | Vigente |
| [DEC-021](#dec-021) | Prefixo único de pastas nos scripts da matriz | Substituída por DEC-024 |
| [DEC-022](#dec-022) | Documentação em `docs/`, em português do Brasil | Vigente |
| [DEC-023](#dec-023) | `requirements.txt` com versões fixadas | Vigente |
| [DEC-024](#dec-024) | Ferramenta única de experimentos `scripts/tcc.py` | Vigente |
| [DEC-025](#dec-025) | Rodadas: modo e variante completos registrados, não no nome da pasta | Vigente |
| [DEC-026](#dec-026) | Estrutura `results/` e migração das pastas `Tests*` | Vigente |
| [DEC-027](#dec-027) | Scripts SOTA leem o nosso método de uma rodada | Vigente |
| [DEC-028](#dec-028) | S2 como integridade principal; custo de S1 não será otimizado | Vigente |
| [DEC-029](#dec-029) | Otimizações G2/G3/G4 das estatísticas incrementais | Vigente |
| [DEC-030](#dec-030) | `tvk` agregado por vértice no move | Vigente |
| [Pendências](#pendências-e-questões-em-aberto) | Questões que dependem do autor | Pendente |

---

## Decisões de algoritmo (retroativas)

### DEC-001
**Grafo denso com renumeração de IDs** · Vigente · 2026-05-07 (`930ac44`)

- **Contexto:** datasets reais usam IDs não contíguos (começam em 1, têm lacunas).
- **Decisão:** ler os vértices distintos, ordená-los e renumerar para `0 … n−1`; gravar `vertex_ids.txt` com o mapeamento.
- **Consequências:** todas as estruturas são vetores indexados por vértice. Ground truths precisam estar no espaço denso (ver [arquitetura.md](arquitetura.md#formatos-de-arquivo)). Vértices isolados não existem no grafo.

### DEC-002
**Formato de partição em duas colunas, com leitura do legado** · Vigente · 2026-05-07 (`930ac44`)

- **Contexto:** o formato antigo (uma comunidade por linha) depende da ordem das linhas e não suporta `-1` de forma legível.
- **Decisão:** gravar sempre `índice_denso comunidade`; ler os dois formatos (detectado pela primeira linha útil).
- **Consequências:** ground truths antigos continuam válidos.

### DEC-003
**2-core: periferia excluída até a etapa final** · Vigente · 2026-05-07 (`930ac44`)

- **Contexto:** vértices de grau 1 e cadeias não têm estrutura triangular e, decididos cedo, puxam comunidades de forma arbitrária.
- **Decisão:** vértices fora do 2-core ficam `-1` e não participam das Etapas 2–4; são atribuídos por twins na Etapa 5, depois de a estrutura central estar estável.
- **Consequências:** σ e τ intermediários contam esses vértices no denominador `n` sem pertencerem a comunidade alguma.

### DEC-004
**Objetivo twins = σ·τ, melhoria estrita, empate pelo menor índice** · Vigente · 2026-08-03 (`50ba6d8`)

- **Contexto:** a função objetivo é o produto de integridade e atratividade (segundo a mensagem do commit `50ba6d8`, um "triplete" anterior foi removido nessa ocasião).
- **Decisão:** Etapas 2, 3 e 5 maximizam twins global. A Etapa 3 só move com ganho **estritamente** positivo; nas Etapas 2 e 5, em empate vence a comunidade de menor índice.
- **Consequências:** determinismo total (sem aleatoriedade); mas quando twins é zero em todo lado (ex.: P2) nada se move — ver Pendências.

### DEC-005
**Ordem por fronteira dinâmica nas Etapas 2 e 5** · Vigente · 2026-08-05 (`b3b0fa0`)

- **Decisão:** processar primeiro o vértice com menos vizinhos sem rótulo; empate → mais vizinhos rotulados; empate → menor índice.
- **Consequências:** cada decisão é tomada com o máximo de contexto rotulado possível; custo O(n) por escolha.

### DEC-006
**Integridade: eficiência global (S1) e densidade (S2)** · Vigente · S1 em 2026-08-05 (`d63e049`); S2 não commitado até 2026-10-26

- **Decisão:** S1 = eficiência de Latora–Marchiori do subgrafo induzido (sensível a caminhos, exige BFS); S2 = densidade interna (O(1) por comunidade). Flag `--S1|--S2`, default S1.
- **Consequências:** S2 é muito mais rápida em grafos grandes; resultados podem diferir. Definições em [variantes.md](variantes.md).

### DEC-007
**Atratividade via intensidade triangular `tvk` (A1–A3)** · Vigente · 2026-08-03 a 2026-08-30

- **Decisão:** τ a partir de `tvk[v][k]` (triângulos internos de C_k que tocam N[v]); três variantes do engajamento η / da contagem de `tvk`. Flag `--A1|--A2|--A3`, default A1.
- **Consequências:** `tvk` ocupa O(n·K) memória e é mantido incrementalmente.

### DEC-008
**Insularidade como filtro de fusão sequencial (I1–I3)** · Vigente · I1–I3 em 2026-08-30 (`516a24b`/`b2b79e4`); varredura sequencial não commitada até 2026-10-26

- **Decisão:** a insularidade não entra na função objetivo; é um teste booleano de fusão entre comunidades vizinhas, avaliado da menor para a maior comunidade, com várias fusões por chamada e estatísticas atualizadas entre fusões.
- **Consequências:** a ordem de avaliação influencia o resultado (determinístico).

### DEC-009
**Etapa 3 local: comunidades afetadas e destinos vizinhos** · Vigente · 2026-08-03 (`50ba6d8`)

- **Decisão:** só vértices de borda que tocam comunidades afetadas são avaliados, e só para comunidades de vizinhos diretos.
- **Consequências:** custo proporcional à região que mudou, não ao grafo inteiro.

### DEC-010
**Limites de segurança: 512 voltas, 4n varreduras** · Vigente · limite de 512 desde 2026-05-07 (`930ac44`)

- **Decisão:** o ciclo Etapa 3↔4 para em 512 voltas; cada chamada da Etapa 3 em 4n varreduras internas.
- **Consequências:** garante término; ao atingir o limite, `--debug` avisa de possível não convergência.

### DEC-011
**Estatísticas incrementais com auto-verificação** · Vigente · não commitado até 2026-10-26 (`graph_stats_move_vertex` não aparece no histórico)

- **Decisão:** `GraphStats` vivo atualizado por delta a cada move/fusão; reconstrução completa só após lotes de fusões. Verificações opcionais: `GRAPH_STATS_SELF_CHECK=1`, `-DPARTITIONER_GREEDY_SELF_CHECK`, `-DPARTITIONER_MERGE_SELF_CHECK`.
- **Consequências:** grande ganho de desempenho; correção garantida pelas verificações (ver [algoritmo.md](algoritmo.md#mecanismos-de-verificação-interna)).

---

## Decisões da organização de 2026-10-26

Todas as mudanças de código desta rodada foram validadas como **sem efeito nos resultados** (DEC-015): 648 execuções (18 grafos × 36 combinações) e 24 execuções em modo `--debug` com `GRAPH_STATS_SELF_CHECK=1` produziram partições, `vertex_ids.txt`, stdout e arquivos de debug idênticos byte a byte aos da versão anterior; o build `make asan` (ASan + UBSan + auto-verificações) rodou sem erros em 21 execuções.

### DEC-012
**Módulo `util.c` para código duplicado** · Vigente · 2026-10-26

- **Contexto:** `cmp_int` existia em 4 arquivos, a busca binária e `build_adj` em 2, `join_path` em 2 (com declaração antecipada artificial em `partitioner.c`).
- **Decisão:** mover para `util.c`/`util.h` (`cmp_int`, `sorted_contains`, `degree_from_pairs`, `build_sorted_adj`, `join_path`).
- **Consequências:** uma única implementação para corrigir/otimizar.

### DEC-013
**Makefile com dependências automáticas e alvos `tools`/`asan`** · Vigente · 2026-10-26

- **Contexto:** dependências de header incompletas (alterar `partitioner.h` ou `graph_stats.h` não recompilava `optim`/`sim`, gerando binários inconsistentes); `conversor`/`generator` compilados à mão; `optim_asan` era um binário versionado sem receita.
- **Decisão:** regra genérica `%.o: %.c` com `-MMD -MP`; alvos `tools` e `asan` (este liga as auto-verificações internas).
- **Consequências:** `make` sempre reconstrói o necessário.

### DEC-014
**Política do git: testes e resultados fora do versionamento** · Vigente · 2026-10-26

- **Contexto:** pedido explícito do autor: nada das pastas de teste no git. Havia ~30 pastas `Tests*` não rastreadas e o `.gitignore` antigo só cobria parte delas (nomes já inexistentes, como `TestsA1I1/`).
- **Decisão:** ignorar `/Tests/` e `/Tests*/` (qualquer pasta de resultado por variante), `/Benchmarks/` (regenerável por `run_sota_compare.sh`), `/experiments/runs/` e logs, intermediários LaTeX, `__pycache__`, `*.bin` e todos os executáveis. Os binários `eval_nmi` e `optim_asan`, antes versionados, saíram do índice (`git rm --cached`; os arquivos locais continuam no disco).
- **Consequências:** o repositório guarda só código, documentação e resultados agregados (`experiments/*.csv`, `.tex`, `.md`). **Os datasets de `Tests/` passam a existir só localmente — é preciso backup externo** (ver [experimentos.md](experimentos.md)). Se quiser versionar `Benchmarks/`, basta remover a linha do `.gitignore`.

### DEC-015
**Refatorações exigem regressão bit a bit** · Vigente · 2026-10-26

- **Decisão:** qualquer mudança que não pretenda alterar o algoritmo deve passar por uma rodada de regressão antes e depois (`scripts/tcc.py run --grafos rapido --todas-variantes` + `tcc.py compare`, desde DEC-024; originalmente `scripts/regression_check.sh`) sem diferenças. Mudanças que alteram resultados de propósito devem ter uma DEC própria.
- **Consequências:** separa claramente "limpeza" de "mudança de método" nos resultados do TCC.

### DEC-016
**Remoção de campos mortos de `GraphStats`** · Vigente · 2026-10-26

- **Contexto:** `dvk` (vizinhos por comunidade, n×K inteiros), `cut_edges`, `n_labeled` e `degree` eram calculados e mantidos a cada move, mas nunca lidos.
- **Decisão:** removidos (recuperáveis no histórico do git se uma variante futura precisar).
- **Consequências:** menos memória O(n·K) e menos trabalho por move; nenhuma mudança de resultado.

### DEC-017
**Um único `GraphStatsWorkspace` por execução** · Vigente · 2026-10-26

- **Contexto:** `graph_stats_move_vertex` (Etapas 2 e 5) alocava buffers e varria os n graus **a cada chamada**; a Etapa 3 criava um workspace por chamada e a Etapa 4 outro.
- **Decisão:** `graph_stats_move_vertex` passa a receber o workspace; `partition_by_triangles` cria um só e o repassa a todas as etapas. O caminho "sem workspace" e o campo `GraphCache.valid` (sempre verdadeiro) foram removidos.
- **Consequências:** Etapas 2 e 5 deixam de ter custo O(n) extra por candidatura.

### DEC-018
**Preservar a ordem das operações de ponto flutuante** · Vigente · 2026-10-26

- **Contexto:** seria possível simplificar o cálculo de τ (somar η direto por vértice, em vez de Σ_k n_k·τ_k), mas isso muda a ordem das somas e, portanto, os últimos bits de twins — o que pode inverter comparações `>` e alterar partições.
- **Decisão:** nenhuma refatoração altera a ordem ou a forma das operações em ponto flutuante.
- **Consequências:** resultados idênticos aos já reportados; otimizações numéricas futuras precisam de DEC própria e nova rodada de experimentos.

### DEC-019
**Leitor de arestas: comentários `#` e aviso em token inválido** · Vigente · 2026-10-26

- **Contexto:** `graph_load.c` parava em silêncio no primeiro token não numérico — um cabeçalho `#` resultava em grafo vazio e um ID negativo truncava o grafo, sem nenhum aviso. Os scripts Python já aceitavam `#`.
- **Decisão:** ignorar linhas iniciadas por `#` e emitir aviso em stderr ao encontrar token inválido.
- **Consequências:** nenhum `edges.txt` de `Tests/` tem comentários ou tokens inválidos, então os resultados não mudam.

### DEC-020
**Parse centralizado das flags de variante** · Vigente · 2026-10-26

- **Contexto:** `optim.c` e `sim.c` repetiam blocos quase idênticos para cada eixo; `variants.h` tinha 4 funções de parse e 4 de nome duplicadas.
- **Decisão:** `VariantSet` + `parse_variant_flag()` em `variants.h`. Argumentos começando com `-` que não sejam flags conhecidas passam a ser erro no `optim` (antes, o primeiro deles era aceito silenciosamente como diretório de saída).
- **Consequências:** adicionar uma variante exige mexer num só lugar (ver [variantes.md](variantes.md#como-adicionar-uma-variante)).

### DEC-021
**Prefixo único de pastas nos scripts da matriz** · Substituída por DEC-024 · 2026-10-26

- **Contexto:** `run_tests_matrix.sh` gravava em `TestsF<combo>/` mas imprimia `Tests<combo>/`, e `snapshot_matrix_metrics.py` (usado por `run_matrix_rerun_compare.sh`) lia `Tests<combo>/`, pastas que não existem: o fluxo antes/depois comparava snapshots vazios.
- **Decisão:** opção `--prefix` (default `TestsF`, o comportamento atual de gravação) em `run_tests_matrix.sh` e `snapshot_matrix_metrics.py`; `run_matrix_rerun_compare.sh` usa o mesmo (`PREFIX=…`). A opção `--no-debug`, que não fazia nada, ficou documentada como tal.
- **Consequências:** o snapshot passou de 0 para 379 de 387 partições encontradas. As pastas existentes não foram movidas.

### DEC-022
**Documentação em `docs/`, em português do Brasil** · Vigente · 2026-10-26

- **Decisão:** `particionador.md` → `docs/algoritmo.md`; `experiments/variants.md` → `docs/variantes.md` (com `git mv`, preserva histórico); `pseudocodigo_particionador.*` e `experiments/grafos_articulacao.md` → `docs/`. Novos: `docs/arquitetura.md`, `docs/experimentos.md`, este arquivo e `CHANGELOG.md` (citado pelo README mas inexistente). Referências a `experiments/variants.md` em scripts e `.tex` foram atualizadas. A documentação usa pt-BR; comentários no código mantêm o estilo existente.
- **Convenção de nomes:** "Etapa N" no código e na documentação = "Fase N" nos arquivos de debug (Etapa 5 = etapa final).
- **Consequências:** o PDF `docs/pseudocodigo_particionador.pdf` não foi recompilado; recompilar o `.tex` se for usar.

### DEC-023
**`requirements.txt` com versões fixadas** · Vigente · 2026-10-26

- **Decisão:** listar só as dependências diretas, nas versões do `.venv` em que os experimentos foram feitos (Python 3.12.3).

---

## Decisões da reorganização dos scripts de teste (2026-10-26)

### DEC-024
**Ferramenta única de experimentos `scripts/tcc.py`** · Vigente · 2026-10-26

- **Contexto:** sete scripts sobrepostos (`run_optim_plots.sh`, `run_tests_matrix.sh`, `run_matrix_rerun_compare.sh`, `scripts/run_matrix_s2.sh`, `snapshot_matrix_metrics.py`, `compare_matrix_snapshots.py`, `regression_check.sh`), cada um com sua convenção de pastas, laços de variantes fixos (só A×I) e CSVs diferentes. O autor avaliou o conjunto como "muito bagunçado".
- **Decisão:** um único programa Python (biblioteca padrão; AMI/ARI se houver scikit-learn) com os subcomandos `run`, `compare`, `list` e `resumo`. Ele seleciona variantes por eixo (`--P/--A/--I/--S`), por código explícito (`--variantes`) ou todas (`--todas-variantes`), seleciona grafos por nome, grupo ou caminho, executa em paralelo (`-j`), retoma (`--continuar`) e aceita `--timeout`. Os scripts antigos foram **arquivados** em `results/legado_arquivo/` (fora do git), não apagados.
- **Consequências:** qualquer combinação dos 4 eixos pode ser rodada sem escrever script novo. Os scripts SOTA continuam como estavam, salvo pela origem dos dados (DEC-027). Validação: duas rodadas independentes de 576 execuções deram `0 diferentes`; as partições batem com a linha de base de DEC-015; e uma partição alterada de propósito foi detectada (exit 1).

### DEC-025
**Rodadas: modo e variante completos registrados, não no nome da pasta** · Vigente · 2026-10-26

- **Contexto:** o nome das pastas antigas misturava variante e modo de execução: `TestsFA1I1` ("F" = *fast*, sem `--debug`, segundo o autor), `TestsA1I1S1` (com `--debug`), `TestsA1I1S2`. A coluna `combo` do `matrix_summary.csv` não distinguia essas rodadas.
- **Decisão:** cada rodada tem um nome livre e um `manifest.json` com o modo (`fast`/`debug`), a descrição e um histórico de invocações (data, comando, commit, se havia código C não commitado, hash do `optim`, variantes e grafos). As pastas usam sempre o código completo `P?A?I?S?`. Uma rodada não mistura modos, e o `run` recusa um nome já existente sem `--continuar`.
- **Consequências:** cada número de uma tabela pode ser rastreado até o binário e o commit que o geraram.

### DEC-026
**Estrutura `results/` e migração das pastas `Tests*`** · Vigente · 2026-10-26

- **Decisão (aprovada pelo autor: "migrar e renomear"):**
  - `TestsFA?I?/` → `results/legado_fast_S1/P1A?I?S1/`; `TestsA?I?S1/` → `results/legado_debug_S1/P1A?I?S1/`; `TestsA?I?S2/` → `results/legado_fast_S2/P1A?I?S2/`; `TestsA2I2/` → `results/legado_avulso/P1A2I2S1/` (P1 e S1 presumidos).
  - Saídas que estavam dentro de `Tests/<grafo>/` (Fase*, partitions, PNGs) → `results/legado_tests_inplace/<grafo>/`; `Tests/` fica só com `edges.txt`, `edges.bin` e `communities.txt`.
  - Scripts antigos, `experiments/runs/` e `experiments/matrix_summary.csv` → `results/legado_arquivo/`.
  - As métricas das rodadas legadas foram recalculadas com o `sim`/`eval_nmi` atuais (equivalentes, DEC-015). O tempo vem do `matrix_summary.csv` (a linha mais próxima da data da partição, até 1 h) e inclui figuras e NMI, então não é comparável ao tempo das rodadas novas.
  - Git: versionar `results/*/manifest.json` e `results/*/summary.csv`; ignorar as pastas de execução.
- **Consequências:** nada foi apagado. Os resumos das matrizes passam a ter histórico no git.
- **Verificação:** a rodada `verif_fast_S1` (código atual, 2026-10-26, todos os 45 grafos × A×I) reproduziu as **397 partições de `legado_fast_S1` bit a bit**; as 8 execuções a mais são de grafos que a matriz antiga não incluía. Ou seja, os resultados usados nas tabelas são reproduzíveis com o código atual.

### DEC-027
**Scripts SOTA leem o nosso método de uma rodada** · Vigente · 2026-10-26

- **Contexto:** `run_sota_baselines.py` lia `TestsA1I1/` e `TestsA3I2/` (inexistentes), e `generate_comparacao_sota_md.py` lia `matrix_summary.csv` + `Tests{combo}/`.
- **Decisão (aprovada pelo autor):** `--rodada` (default `legado_fast_S1`, a matriz usada nas tabelas atuais) e `--variantes` (default `P1A1I1S1,P1A3I2S1`, as mesmas linhas de antes, com os rótulos `Twins_A1I1`/`Twins_A3I2` preservados). O gerador do relatório filtra a rodada por `--P`/`--S` (default 1/1). `ensure_sota_extras.sh` completa na rodada só as execuções que faltarem.
- **Consequências:** a lógica dos baselines não mudou. Trocar de rodada é um parâmetro.

---

## Decisões de desempenho (2026-11-02)

Contexto: análise de complexidade do particionador (artefato "Complexidade do Particionador Twins", 2026-11-02). O custo de uma avaliação de movimento é C_tri(v) + C_eff(c) + C_obj; foram identificados os gargalos G1–G7.

### DEC-028
**S2 como integridade principal; custo de S1 não será otimizado** · Vigente · 2026-11-02

- **Contexto:** o gargalo G1 é o BFS de E_k (S1), O(n + n_k·(n + vol_k)) por recálculo, executado em todo trial. S2 (densidade) só usa contagens de arestas e é O(1).
- **Decisão (do autor):** a integridade de referência do trabalho passa a ser a que só usa relações de arestas (**S2**). G1 não será resolvido; S1 continua disponível e correto, mas sem otimização própria.
- **Consequências:** as otimizações seguintes (DEC-029) miram o custo que resta em S2 (C_tri, fusões e rebuilds), embora também beneficiem S1. O default do código (`--S1`) **não** foi alterado por esta decisão.

### DEC-029
**Otimizações G2/G3/G4 das estatísticas incrementais** · Vigente · 2026-11-02

- **G2 — `tvk` sem ordenação.** `bump_tvk_for_internal_triangle_signed` somava sign·|T ∩ N[x]| após concatenar e ordenar N(a)∪N(b)∪N(c) e fazer 3 buscas binárias por elemento (O(Δ log Δ) por triângulo). Passa a usar |T ∩ N[x]| = Σ_{a∈T} [x = a ou x ∈ N(a)]: soma sign em a e em cada vizinho de a, O(d_a + d_b + d_c). Os valores de `tvk` são inteiros (exatos em `double`), então o resultado é idêntico. O buffer `tri_work` e o parâmetro de workspace de `graph_stats_move_vertex_structural` deixaram de ser necessários e foram removidos.
- **G3 — `cross_triangle_cut_edges` só quando necessário.** Antes, toda fusão recontava a matriz globalmente (O(Σd² log Δ + m + K²)) nas três variantes I. Agora `graph_stats_merge_communities` recebe `CutEdgesUpdate`: I1/I2 não atualizam (nada lê o campo); em I3, a 1.ª fusão de cada chamada da Etapa 4 faz a recontagem global e as seguintes usam um delta local (linha `into` += linha `from`; coluna `into` recontada pelos membros de `into` em triângulo interno). A recontagem global na 1.ª fusão é obrigatória para reproduzir o comportamento atual (ver Pendência 7).
- **G4 — sem rebuild após a Etapa 4.** Em vez de `compute_graph_stats_from_graph` após cada chamada com fusões, `graph_stats_compact_labels` reindexa os campos pelo mapa da compactação e recalcula E_k (S1) só das comunidades que absorveram outras. As demais E_k já estavam corretas; o mesmo cálculo na mesma ordem dá o mesmo `double`.
- **Verificação:** 576 + 1.548 + 36 execuções antes/depois com partições idênticas (DEC-015) e 720 execuções do build ASan com comparação exata contra rebuild; números e ganhos de tempo em [desempenho.md](desempenho.md). Novo `graph_stats_assert_matches_rebuild` (build `make asan`) compara **todos** os campos com um rebuild por igualdade exata (incluindo `tvk` e E_k) após cada fusão e após a compactação.
- **Consequências:** nenhuma mudança de resultado; em I1/I2 `cross_triangle_cut_edges` fica desatualizado após fusões (documentado em `graph_stats.h`).

### DEC-030
**`tvk` agregado por vértice no move** · Vigente · 2026-11-03

- **Contexto:** depois de DEC-029, o termo dominante estimado em S2 era a atualização de `tvk` por triângulo interno, O(t_v·Δ) por move.
- **Decisão:** em `delta_triangles_at_vertex`, todos os triângulos internos que contêm v estão na comunidade c de v. Conta-se t (triângulos internos de v) e c_a (quantos deles contêm o vizinho a) e aplica-se `tvk[x][c] += sign·(t·[x ∈ N[v]] + Σ_a c_a·[x ∈ N[a]])`, em O(d_v + Σ_{a: c_a>0} d_a). Os incrementos são inteiros, exatos em `double`. O workspace volta a ter um buffer (`tri_per_nbr`, tamanho Δ) e `graph_stats_move_vertex_structural`/`graph_stats_merge_communities` voltam a recebê-lo. O rebuild (`count_partition_triangles`) continua por triângulo, pois roda uma vez.
- **Verificação:** partições idênticas em 576 + 1.548 + 18 execuções (DEC-015) e build ASan com comparação exata contra rebuild; números em [desempenho.md](desempenho.md).
- **Consequências:** nenhuma mudança de resultado; 1,5–2,2× mais rápido em S2 nos grafos grandes.

### DEC-031
**Grafos reais maiores com ground truth (grupo `reais_grandes`)** · Vigente · 2026-11-03

- **Contexto:** os benchmarks reais iam até ~1.500 vértices (Polblogs); faltava uma escada de carga com grafos reais, não direcionados, sem pesos e com rótulo único por vértice (comunidades não sobrepostas).
- **Decisão:** importar, via `scripts/fetch_benchmark_sources.sh` + `scripts/import_benchmarks.py reais_grandes`, os grafos abaixo. Pré-processamento único: simetrizar, remover laços e duplicatas, manter a **maior componente conexa** e renumerar 0..n−1. Rótulos usados como vêm da fonte (sem remover classes pequenas).

  | Pasta em Tests/ | Fonte | n (LCC) | m | K |
  |---|---|---|---|---|
  | Cora | Shchur et al. 2018, `cora.npz` | 2.485 | 5.069 | 7 |
  | AmazonPhoto | Shchur, `amazon_electronics_photo.npz` | 7.487 | 119.043 | 8 |
  | LastFMAsia | SNAP `lastfm_asia.zip` (país) | 7.624 | 27.806 | 18 |
  | AmazonComputers | Shchur, `amazon_electronics_computers.npz` | 13.381 | 245.778 | 10 |
  | CoauthorCS | Shchur, `ms_academic_cs.npz` | 18.333 | 81.894 | 15 |
  | PubMed | Shchur, `pubmed.npz` | 19.717 | 44.324 | 3 |
  | CoauthorPhysics | Shchur, `ms_academic_phy.npz` | 34.493 | 247.962 | 5 |
  | OgbnArxiv | OGB `arxiv.zip` (citações simetrizadas) | 169.343 | 1.157.799 | 40 |

- **Verificação:** Amazon Photo/Computers e Coauthor CS/Physics batem exatamente com a Tabela 3 de Shchur et al. (arXiv 1811.05868v2); LastFM Asia com a página do SNAP (7.624/27.806); ogbn-arxiv com o OGB (169.343 nós; 1.166.243 arcos dirigidos → 1.157.799 arestas não direcionadas após fundir citações recíprocas).
- **Descartados:** SNAP com-* (ground truth sobreposto), BlogCatalog/Flickr (multirrótulo), Deezer/GitHub (rótulo binário), Facebook Page-Page (sem arquivo para download na página do SNAP), ogbn-products (2,4 M nós; fica para depois).
- **Consequências:** os rótulos são **metadados** (área, categoria, país), não comunidades estruturais garantidas; NMI baixo não implica partição ruim (Peel, Larremore & Clauset, 2017). A URL antiga do Polblogs (`herokuapp`) está fora do ar; trocada por `sparse.tamu.edu`, que também falhou em 2026-11-03 (Polblogs já está em `Tests/`, sem impacto).

---

## Pendências e questões em aberto

Itens que dependem de decisão do autor. Ao decidir, criar a DEC correspondente e remover daqui.

1. **P2 degenera.** Com singletons, twins = 0 em todo lado e nenhuma migração acontece; I1 deixa tudo em singletons e I2/I3 colapsam o grafo em K = 1 (números em [variantes.md](variantes.md#achados-conhecidos-por-variante)). Opções: (a) aceitar e reportar como resultado negativo; (b) mudar o critério de aceitação da Etapa 3 quando twins = 0 (ex.: desempate por Q ou por arestas internas); (c) usar P2 só em conjunto com um passo de agregação prévio.
2. **`experiments/comparacao_sota.md`/`.tex` estão desatualizados e não são regeneráveis tal como estão.** Eles têm um layout (tabelas separadas para LFR2) que o gerador atual não produz, ou seja, foram editados à mão ou vieram de outra versão do script. Além disso, são anteriores às execuções de Polblogs de 02/10/2026: regenerando a partir de `legado_fast_S1`, só mudariam Polblogs A1I1 e A3I2 (ex.: NMI de A3I2 0,718 → 0,712). Decidir: (a) incorporar o layout LFR2 ao gerador e regenerar; ou (b) manter o arquivo atual como versão congelada.
3. **Debug × fast diferem em Polblogs.** `legado_debug_S1` e `legado_fast_S1` têm 394/396 partições idênticas; só Polblogs P1A1I1S1 e P1A3I2S1 divergem (o código mudou entre as rodadas). Para o texto, usar `legado_fast_S1` (mais recente) ou refazer.
4. **Parâmetros de LFR1 e LFR2** não estão registrados.
5. **`optim --debug` depende do diretório corrente** (chama `./eval_nmi` e `python3 plot_partition.py`). O `tcc.py` sempre executa a partir da raiz, então só afeta o uso manual.
6. **Backup dos datasets** de `Tests/`, que estão fora do git (DEC-014).
7. **I3 lê `cross_triangle_cut_edges` desatualizado no 1.º teste de cada chamada da Etapa 4** (encontrado em 2026-11-02). Os moves das Etapas 2 e 3 não mantêm essa matriz; ela só é recontada na 1.ª fusão. Logo, até a 1.ª fusão de cada chamada, os testes I3 usam valores do último rebuild/fusão, não da partição corrente. DEC-029 preserva esse comportamento de propósito. Corrigir (recontar no início de cada chamada) **muda resultados de I3** e exige DEC própria e nova rodada.

Resolvidas em 2026-10-26: significado do prefixo `F` (= *fast*, DEC-025); pipeline SOTA apontando para pastas inexistentes (DEC-027); `matrix_summary.csv` sem P/S (substituído pelo `summary.csv` por rodada, DEC-025).
