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
| [DEC-031](#dec-031) | Grafos reais maiores com ground truth (grupo `reais_grandes`) | Vigente |
| [DEC-032](#dec-032) | τ incremental em ponto fixo (exceção a DEC-018) | Vigente |
| [DEC-033](#dec-033) | `tvk` esparso, heaps e índice dinâmico (M1–M3) | Vigente |
| [DEC-034](#dec-034) | M6: candidatas das Etapas 2 e 5 restritas aos vizinhos (`--cand-vizinhos`) | Vigente; default desde DEC-036 |
| [DEC-035](#dec-035) | Integridade S3: fração interna do grau menos a esperada | Vigente |
| [DEC-036](#dec-036) | M6 passa a ser o default (`--cand-todas` reproduz o anterior) | Vigente |
| [DEC-037](#dec-037) | Insularidades I4, I5 e I6 (termo nulo, ganho de S3, termo nulo com triângulo) | Vigente |
| [DEC-039](#dec-039) | M7: triângulos por vértice pré-computados e delta de `tvk` agregado | Vigente |
| [DEC-038](#dec-038) | Atratividades A4, A5 e A6 (triângulos próprios; com termo regional; por empates) | Em teste |
| [DEC-040](#dec-040) | Etapa 6 opcional: refino por twins (`--refino`) | Em teste |
| [DEC-041](#dec-041) | Estudo Leiden-twins (fora do método) e modo sem matrizes K×K | Estudo à parte |
| [DEC-042](#dec-042) | Geradores `gerar-anel`/`gerar-lfr` e grupos `aneis_st`/`lfr_escala` | Vigente |
| [DEC-043](#dec-043) | Configuração adotada na monografia e pasta `monografia/` | Vigente |
| [DEC-044](#dec-044) | Flags de ablação do modelo (`--sem-integridade`, `--sem-atratividade`, `--sem-2core`, `--sem-insularidade`) | Vigente |
| [DEC-045](#dec-045) | Integridade somada em ponto fixo (Ω função da partição) | Vigente |
| [DEC-046](#dec-046) | `.gitignore` da monografia e organização dos commits de 2026-12 | Vigente |
| [DEC-047](#dec-047) | Estudo do chute inicial: `--so-chute` e Leiden com modularidade a partir do chute | Estudo à parte |
| [DEC-048](#dec-048) | Leiden-twins aceita a integridade original (S2, densidade) | Estudo à parte |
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
**Insularidade como filtro de fusão sequencial (I1–I3)** · Vigente · I1–I3 em 2026-08-30 (`f132d79`/`7ca9b3d`); varredura sequencial não commitada até 2026-10-26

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

### DEC-032
**τ incremental em ponto fixo (exceção a DEC-018)** · Vigente · 2026-11-03

- **Contexto:** em escala, K cresce com n (P1 cria K₀ ≈ 2–10% de n) e `objective_metrics` recalculava τ inteiro a cada trial, em O(n·K). Com K ∝ n isso dá O(n²) por trial e ≈ O(n⁴) no total pelas Etapas 2 e 5. Medido: LFR com n = 4.000 levava 288–450 s, e 99% do tempo estava em τ (gprof). Era o bloqueio para testes com dezenas de milhares de vértices ([plano_escala.md](plano_escala.md)).
- **Decisão (pedida pelo autor):** τ = (1/n)·Σ_v η(v, c(v)) passa a ser mantido incrementalmente. Cada vértice guarda η em **ponto fixo inteiro** (`eta_fixed[v] = round(η·2^40)`) e `eta_total` é a soma desses inteiros. Cada move estrutural marca os vértices cuja linha de `tvk` mudou (mais o próprio v) e recalcula só esses η, em O(K) cada. τ = `eta_total`·2⁻⁴⁰ / n sai em O(1). σ **não muda**: continua com o laço O(K) atual, bit a bit igual. Após a compactação da Etapa 4, todos os η são recalculados uma vez, porque A2 depende de K.
- **Por que ponto fixo e não `double`:** a soma inteira é exata e independente da ordem, e o desfazer de cada trial restaura o total exatamente, sem deriva acumulada. Isso permite comparar o valor incremental com o rebuild por **igualdade exata**. O custo é uma quantização de η de 2⁻⁴⁰ (erro em τ ≤ 2⁻⁴¹ ≈ 4,5·10⁻¹³). Limite: n < 2²³.
- **Exceção a DEC-018:** a forma de calcular τ mudou, e portanto os últimos bits de twins. Partições só mudam quando dois candidatos empatam nesse nível.
- **Verificação:**
  - `make asan` + `GRAPH_STATS_SELF_CHECK=1` em 720 execuções (20 grafos × 36 variantes): 0 falhas. `eta_fixed` e `eta_total` incrementais iguais aos do rebuild (igualdade exata) após cada fusão, cada compactação e as Etapas 1–4.
  - Regressão contra o código anterior: `rapido` 549/576 idênticas; 43 grafos 1.503/1.548 idênticas; Email-Eu-core/Polblogs (P1, S2) 18/18 idênticas. **Todas as 45 diferenças são A2** (43 em P2 e 2 em P1, LFR4 com S1). As três variantes escolhidas (P1A3I3S2, P1A2I3S2, P1A3I2S2) não mudaram em nenhum grafo.
  - Causa das diferenças: um binário de controle (código novo com o τ antigo em `double`) reproduz as partições antigas nos 27 casos do grupo `rapido`. No primeiro ponto divergente (LFR4, P1A2I1S1, Etapa 2, vértice 16), as comunidades 1 e 2 dão σ e τ iguais: um empate exato que a soma em `double` desempatava por arredondamento (escolhia 2). Com a soma inteira o empate é real e vale a regra de DEC-004 (menor índice, escolhe 1). Em A2 esses empates são frequentes, porque η = 1/N assume poucos valores.
  - Efeito das 45 diferenças nos 34 pares com GT: NMI melhorou em 16, piorou em 12, igual em 6 (média −0,061, puxada por P2, que degenera). Nos 2 casos de P1, o NMI subiu de 0,143 para 0,180.
- **Consequências:** as rodadas legadas continuam válidas para as variantes não-A2. Números de A2 (sobretudo P2A2) citados no texto devem vir de rodadas com este código. Desempenho em [desempenho.md](desempenho.md).

### DEC-033
**`tvk` esparso, heaps e índice dinâmico (M1–M3)** · Vigente · 2026-11-03

- **Contexto:** depois de DEC-032, o perfil em LFR com n = 8.000 mostrava 64% do tempo no recálculo de η (varredura das K colunas de `tvk`), e a memória crescia ≈ n² (`tvk` com n·K doubles: 1,9 GB com n = 64.000). Havia ainda varreduras O(n) por semente e por órfão e um índice de membros n·K realocado a cada chamada da Etapa 3 ([desempenho.md › Melhorias possíveis](desempenho.md#melhorias-possíveis)).
- **Decisão (pedida pelo autor):**
  - **M1:** `tvk` vira uma linha esparsa por vértice (`TvkRow`: pares comunidade/valor só para t ≠ 0; a entrada sai quando volta a 0). η é calculado sobre as entradas: em A1/A3, t_max = máximo das outras entradas (ausentes valem 0); em A2, se t_k = 0 a contagem é K, senão conta as entradas com valor ≥ t_k. A compactação da Etapa 4 só renumera as comunidades das entradas.
  - **M2:** heap com remoção preguiçosa no lugar das varreduras lineares: argmax da gulosa por chave (−tri, índice); fecho triangular como lista ordenada (sem `memset` e varredura de n posições por semente); fronteira das Etapas 2 e 5 por chave (gray, −assigned, índice); fila da Etapa 3 como heap mínimo.
  - **M3:** índice de membros da Etapa 3 com listas de capacidade dinâmica (memória O(n + K)) e vetor de carimbos para as candidatas (no lugar de `calloc(K)` por vértice).
- **Por que o resultado não muda:** os valores de `tvk` são os mesmos inteiros, e máximo/contagem não dependem da ordem das entradas. Os heaps reproduzem exatamente a ordem e o desempate das varreduras (as chaves só pioram para quem já está no heap, e as entradas desatualizadas são descartadas). O fecho é aplicado na mesma ordem crescente de índice.
- **Verificação:** partições idênticas às do código de DEC-032 em `rapido` (576/576), 43 grafos × 36 variantes (1.548/1.548) e Email-Eu-core/Polblogs (18/18); `make asan` + `GRAPH_STATS_SELF_CHECK=1` em 720 execuções sem falha nem diferença (a comparação exata com o rebuild agora confere as linhas esparsas de `tvk`). Ganhos em [desempenho.md](desempenho.md).
- **Consequências:** `GraphStats.tvk` passa a ser `TvkRow *`; leituras pontuais usam `graph_stats_tvk(s, v, k)`.

### DEC-034
**M6: candidatas das Etapas 2 e 5 restritas aos vizinhos (`--cand-vizinhos`)** · Vigente, opcional · 2026-11-03

- **Contexto:** nas Etapas 2 e 5 cada vértice testa todas as K comunidades, um total de |O|·K ∝ n² trials. Antes de implementar, medimos que a escolha atual já cai numa comunidade de vizinho na grande maioria dos casos (0 escolhas fora dos vizinhos em 8 de 13 grafos; Email-Eu-core 2–13%, Polblogs ~1%; ver [desempenho.md › Melhorias possíveis](desempenho.md#melhorias-possíveis)).
- **Decisão (pedida pelo autor):** nova opção `--cand-vizinhos` no `optim` (campo `neighbor_candidates` em `PartitionerOptions`). Com ela, as Etapas 2 e 5 testam só as comunidades distintas dos vizinhos rotulados, em ordem crescente de índice (mesmo desempate de DEC-004), e todas as K se o vértice não tiver vizinho rotulado. **O default não muda.** Para experimentos, `scripts/tcc.py run --optim-args=--cand-vizinhos` (gravado no manifest; a forma com `=` é obrigatória, porque o valor começa com `--`).
- **Verificação:**
  - Sem a flag: partições idênticas (`chk_m6off_rapido`, 576/576).
  - Com a flag: `make asan` + `GRAPH_STATS_SELF_CHECK=1` em 720 execuções, 0 falhas.
- **Efeito no resultado** (AMI contra o GT; rodadas `m6_base43`, `m6_grandes`, `reais_grandes_m6` contra as equivalentes sem M6):

  | Conjunto | Pares com GT | ΔAMI médio | Melhor | Pior | Igual |
  |----------|--:|--:|--:|--:|--:|
  | 43 grafos × 36 variantes | 1.080 | +0,002 | 34 | 6 | 1.040 |
  | Email-Eu-core, Polblogs (P1, S2) | 18 | +0,004 | 8 | 6 | 4 |
  | 7 grafos reais grandes (3 variantes) | 21 | **+0,020** | **18** | 3 | 0 |

  Nas 3 variantes escolhidas nos benchmarks pequenos: 90 pares, 3 melhores, 0 piores. Partições diferentes: 40/1.548 nos 43 grafos e 14/18 em Email-Eu-core/Polblogs.
- **Consequências:** M6 melhora ou mantém a qualidade e reduz o tempo nas Etapas 2 e 5 (em CoauthorCS, 34 → 19 s). **Pendente:** decidir se vira default nas variantes escolhidas (Pendência 8). Investigação de qualidade relacionada em [investigacoes.md › INV-001](investigacoes.md#inv-001--por-que-o-método-fragmenta-os-grafos-reais-grandes).

### DEC-035
**Integridade S3: fração interna do grau menos a esperada** · Vigente · 2026-11-03

- **Contexto:** INV-001 ([investigacoes.md](investigacoes.md#inv-001--por-que-o-método-fragmenta-os-grafos-reais-grandes)) mostrou que twins com S2 premia a fragmentação nos grafos reais grandes. Pendência 9.
- **Decisão (pedida pelo autor):** nova variante `--S3`, σ_k = 2m_k/vol_k − vol_k/2m (0 se vol_k = 0), σ = (1/n)·Σ n_k σ_k. Usa `internal_edges`, `degree_sum` e o novo campo `GraphStats.m_total` (arestas do grafo). Só arestas, como pede DEC-028; O(1) por comunidade; sem BFS. Definição em [variantes.md](variantes.md).
- **Correção junto:** `graph_stats_recompute_efficiency` pulava o BFS só para S2; agora pula para tudo que não é S1.
- **Verificação:** `make asan` + `GRAPH_STATS_SELF_CHECK=1` com S3 em 360 execuções (20 grafos × P1/P2 × A1–A3 × I1–I3): 0 falhas. S1/S2 inalterados (`chk_i45build_rapido`: 288/288 idênticas a `m6_base43`).
- **Resultado** (com M6; rodadas `s3_base43`, `s3_grandes`, `s3_reais` contra `m6_base43`, `m6_grandes`, `reais_grandes_m6`): ver [investigacoes.md › INV-002](investigacoes.md#inv-002--a-s3-corrige-a-fragmentação-e-o-que-falta-na-insularidade). Resumo: S3 melhora os benchmarks pequenos (AMI médio nos 8 principais +0,03 a +0,07 com I1, igual ou melhor em 8 de 9 combinações), Polblogs (0,60–0,71 → 0,70–0,71) e AmazonPhoto (0,48 → 0,53). Mas **K continua alto** nos grafos reais (CoauthorCS 658–720, PubMed 237–263): a fragmentação passa a ser causada pela Etapa 4.

### DEC-036
**M6 passa a ser o default (`--cand-todas` reproduz o anterior)** · Vigente · 2026-11-03

- **Contexto:** DEC-034 e Pendência 8. M6 melhorou o AMI em 18 de 21 pares nos grafos reais grandes e não piorou as variantes escolhidas nos benchmarks pequenos.
- **Decisão (pedida pelo autor):** `PartitionerOptions.neighbor_candidates = 1` por default. Nova flag `--cand-todas` volta ao comportamento anterior (todas as K comunidades nas Etapas 2 e 5); `--cand-vizinhos` continua aceito.
- **Verificação:** `chk_candtodas_rapido` (`--cand-todas`) = `depois_m123_rapido` (576/576); `chk_m6default_rapido` (default) = `m6_base43` nos mesmos pares (576/576).
- **Consequências:** **rodadas feitas a partir de 2026-11-03 sem flags usam M6** e não são comparáveis bit a bit com as anteriores. Para reproduzir rodadas antigas: `tcc.py run … --optim-args=--cand-todas`. Os resultados legados citados no texto continuam válidos para o comportamento antigo.

### DEC-037
**Insularidades I4, I5 e I6 (termo nulo, ganho de S3, termo nulo com triângulo)** · Vigente · 2026-11-03

- **Contexto:** com S3, o K continuava alto nos grafos reais (CoauthorCS 658–720 contra 15 do GT). INV-002 mostrou que, nas partições finais, 18–72% dos pares vizinhos ainda aumentariam o objetivo se fundidos, mas I1, I2 e I3 recusam: comparam contagens absolutas, sem tamanho nem termo nulo.
- **Decisão (pedida pelo autor: avaliar uma nova fórmula de insularidade):** três variantes novas da Etapa 4, só com arestas/triângulos já mantidos, O(1) por par. Para cada comunidade c (menor → maior), entre os vizinhos com ganho estritamente positivo, funde com o de **maior ganho** (I1–I3 fundem com o primeiro aprovado):
  - **I4:** ganho = 2m·e(c,nb) − vol_c·vol_nb (ligação acima da esperada ao acaso; > 0 ⇔ ganho de modularidade do par > 0).
  - **I5:** ganho = Δ Σ n_k·σ_k com a fórmula de S3.
  - **I6:** como I4, mas só se houver pelo menos um triângulo cruzado entre as duas (T_cross(c,nb) > 0).
- **Por que I6:** I4/I5 herdam o **limite de resolução** do termo nulo (Fortunato & Barthélemy, 2007): no anel de cliques (F1, 24 cliques de 5 ligadas por uma aresta), fundem cliques vizinhas (K 24 → 12; F2: 24 → 4). Cliques ligadas por uma aresta solta não têm triângulo cruzado, e I6 as mantém separadas.
- **Verificação:** `make asan` + `GRAPH_STATS_SELF_CHECK=1`: I4/I5 em 240 execuções e I6 em 80, 0 falhas. I1–I5 inalterados depois de cada build (`chk_i45build_rapido`, `chk_i6build_rapido`).
- **Resultado** (P1, M6; detalhes e tabelas em [investigacoes.md › INV-002](investigacoes.md#inv-002--a-s3-corrige-a-fragmentação-e-o-que-falta-na-insularidade)):
  - 8 benchmarks principais pequenos, AMI médio com S3: I1 0,586–0,600, I3 0,508–0,517, **I4/I5 0,608–0,609**, I6 0,594–0,604.
  - 21 sintéticos F com GT: I1/I2 0,790, **I6 0,790**, I4/I5 0,754, I3 0,695.
  - Grafos reais grandes (S3): I4/I5 reduzem K de centenas para 11–50 e aproximam do Leiden: CoauthorCS 0,426 → **0,568** (Leiden 0,605), AmazonPhoto 0,537 → **0,632** (0,698), Cora 0,400 → **0,465** (0,473), CoauthorPhysics 0,356 → **0,473** (0,485), LastFMAsia 0,609 → **0,630** (Leiden 0,624: **acima**), AmazonComputers 0,501 → **0,549** (Leiden 0,543: **acima**). AMI médio nos 7 grafos: P1A3I4S3 0,494 = Louvain 0,494; Leiden 0,519; antes 0,404. I6 fica no meio: AMI médio 0,487 (P1A3I6S3) e 0,485 (P1A2I6S3), com K 18–110; CoauthorCS 0,548, Cora 0,425, LastFMAsia 0,628, AmazonPhoto 0,633, AmazonComputers 0,553 (acima do Leiden), CoauthorPhysics 0,463 (K 97–103: o triângulo cruzado barra fusões que I4 aceita).
  - Email-Eu-core: I3 continua melhor (0,49–0,56 contra 0,43–0,53).
- **Consequências:** nenhuma insularidade é a melhor em todos os conjuntos; ver Pendência 11. O default do código (I1) não mudou.

### DEC-038
**Atratividades A4, A5 e A6 (triângulos próprios; com termo regional; por empates)** · Em teste · 2026-11-03

- **Contexto:** INV-003 mostrou que a lacuna para o Leiden vem do τ: com A1/A3 ele é máximo com K = 1 e empurra para comunidades grandes. INV-004 mostrou a causa na definição de t_{v,k}: o alcance pela vizinhança fechada faz um vértice ver triângulos de comunidades vizinhas como rivais, e fundir elimina a rival (inclusive no anel de cliques). O autor pediu que a correção **não** seja uma comparação global, que é a origem do limite de resolução da modularidade.
- **Decisão (pedida pelo autor: implementar para testes):** duas variantes novas do eixo A, sem mudar A1–A3 nem o default:
  - **A4:** t_{v,k} → o_{v,k} = triângulos que contêm v com os outros dois em C_k; η de A1. Local.
  - **A5:** τ_k = max(0, média em C_k de o_{v,k}/Σ_i o_{v,i} − vol_k/vol(R_k)), R_k = C_k ∪ comunidades adjacentes. Termo regional, não global. O truncamento foi acrescentado depois da 1.ª rodada: sem ele, τ < 0 faz o produto σ·τ premiar σ < 0 (LFR4: K = 1). Rodadas `a45_*` = A4 e A5 sem truncamento; `a5t_*` = A5 truncada.
  - **A6** (pedida depois, para fechar a comparação 2 × 2 forma de η × definição de t_{v,k}): o_{v,k} de A4 com o η de A2, 1/#{i : o_{v,i} ≥ o_{v,k}}.
  - Definições completas em [variantes.md › A4 e A5](variantes.md#atratividades-4-5-e-6-a4-a5-a6--triângulos-próprios).
- **Implementação:** `tvk` reaproveitado com o novo significado; `region_vol[K]` e `eta_comm[K]` (Σ η por comunidade, para o truncamento) mantidos pelos moves só em A5; `best_obj` da Etapa 2 começa em −∞ (A5 admite twins < 0; em A1–A4 a escolha é a mesma). `sim --tau-alt` (O1 = A4, O2 = A5) bate com `sim --A4/--A5` nas partições testadas.
- **Verificação:** `make asan` + `GRAPH_STATS_SELF_CHECK=1` (inclui `region_vol` e `tvk` contra reconstrução a cada fusão): P1 224 execuções e P2 108, 0 falhas; A5 truncada: 160 (P1 e P2), 0 falhas; A6: 160, 0 falhas (A2–A5 inalterados: `chk_a6build_rapido` = `chk_a5t_rapido`, 192/192). Regressão bit a bit: A2–A4 e I6 inalterados pelo truncamento (`chk_a5t_rapido`). A1–A3: `chk_a45build_rapido` = `chk_i6build_rapido` (160/160, A2/A3, I1–I5, S3) e `chk_a45build_s12` = `chk_m6default_rapido` (576/576, P1/P2, A1–A3, I1–I3, S1/S2).
- **Resultado** (detalhes em [investigacoes.md › INV-004, T3](investigacoes.md)): AMI médio nos 7 grafos reais com I4: A2 0,492, **A3 0,494**, A4 0,486, A5 0,488 (I6: 0,485 / 0,487 / 0,478 / 0,478). Nos 8 benchmarks principais (I4): A2 0,608, A3 0,609, A4 0,572, A5 0,576. A4/A5 são as melhores no AmazonPhoto (A5 0,666 contra 0,629 de A3; Leiden 0,698) e em Email-Eu-core (I4: 0,426 → 0,543 com A4), e A4 é 2,0–2,6× mais rápida que A3 nos grafos grandes (AmazonComputers 747 s × 1.936 s). Anéis de cliques: iguais a A3 (decididos pela insularidade).
- **A6:** AMI médio nos 7 reais 0,489 (I4) / 0,479 (I6); 8 principais 0,584. Comparação 2 × 2 (INV-004, T3): a definição de t_{v,k} (alcance × próprios) pesa mais que a forma de η (razão × ranking); os próprios são 2,4–2,9× mais rápidos no AmazonComputers.
- **Consequências:** A3 continua a melhor atratividade no pipeline atual; A4/A5 ficam como alternativas mais baratas e como ablação da definição de t_{v,k} (Pendência 12).

### DEC-039
**M7: triângulos por vértice pré-computados e delta de `tvk` agregado** · Vigente · 2026-11-03

- **Contexto:** o perfil de P1A3I4S3 em AmazonPhoto mostrou 82% do tempo no laço de pares de vizinhos de `delta_triangles_at_vertex` (busca binária da aresta a–b para cada par, duas vezes por trial) e 8,6% em `tvk_row_add`. O grafo é fixo, mas os triângulos de v eram reencontrados a cada movimento.
- **Decisão (pedida pelo autor: corrigir os gargalos 1 e 2 do artefato de complexidade), sem mudar resultados:**
  1. **M7:** `graph_stats_workspace_build_triangles` lista uma vez, para cada v, os pares de posições (i, j) em adj[v] que formam triângulo, na mesma ordem lexicográfica do laço antigo. O delta percorre só os t_v triângulos de v: O(t_v) em vez de O(d_v² log Δ). Memória 3T pares (2–37 MB nos grafos reais).
  2. **Agregação do delta de `tvk` (A1–A3):** o mesmo x aparece em N[v] e na vizinhança fechada de vários vértices dos triângulos internos; os deltas de x são somados num vetor da workspace e a linha esparsa de x é tocada uma vez. Valores inteiros em double, logo o valor final é o mesmo.
  3. **A3:** o peso do triângulo "quase contido" é sempre |T ∩ N[singleton]| = 3 (singleton ∈ T e T é triângulo); as três buscas binárias que o calculavam foram removidas.
- **Verificação:** `make asan` + `GRAPH_STATS_SELF_CHECK=1`, A1–A6 × I3/I4/I6 × S2/S3 × P1/P2: 720 execuções, 0 falhas. Bit a bit (fila `results/fila_m7/`): `chk_m7_s12` = `chk_a45build_s12` (576/576), `chk_m7_s3` = `chk_a6build_rapido` (256/256), `m7_base43` = `i45_base43`/`i6_base43` (129/129 cada), `a5t_base43`/`a6_base43` (86/86 cada), `m7_grandes` = `s3_grandes`/`m6_grandes` (18/18), `i45_grandes`/`i6_grandes` (12/12), `m7_reais` = `i45_reais` (14/14), `i6_reais`, `a5t_reais`, `a6_reais` (7/7 cada). As únicas diferenças, contra `a45_*`, são da A5 sem truncamento que aquelas rodadas guardam (DEC-038).
- **Ganho:** P1A3I4S3 1,6–4,6× (AmazonComputers 1.937 → 418 s; AmazonPhoto 117 → 26 s); A4/A6 até 22× (AmazonComputers 748 → 34 s). Detalhes em [desempenho.md](desempenho.md).

### DEC-040
**Etapa 6 opcional: refino por twins com divisão e movimento de blocos (R1, `--refino`)** · Em teste · 2026-11-04

- **Contexto:** INV-005 mostrou que, com A4/A5, a fórmula já prefere partições melhores que a nossa, e que a perda vem da busca: só há movimento de um vértice por vez e nenhuma fusão é desfeita. O híbrido com o Leiden (Pendência 13) recupera a lacuna, mas o objetivo final vira modularidade, que é o que o trabalho quer superar.
- **Decisão (pedida pelo autor: refino independente do Leiden, implementar, testar e documentar):** nova Etapa 6 atrás de flag, sem mudar o default:
  - **R1 (`--refino`):** depois do ciclo 3↔4, cada comunidade é decomposta em subcomunidades: fecho triangular guloso no subgrafo induzido, depois aglomeração pelo critério da I4 dentro da comunidade. Testa-se mover cada subcomunidade inteira para uma comunidade nova ou vizinha, e a divisão completa; aplica-se o teste de maior twins, se melhorar. Segue a Etapa 3, e repete-se até não haver melhoria (≤ 32 passagens). Nunca move uma comunidade inteira. Descrição em [algoritmo.md › Etapa 6](algoritmo.md#etapa-6--refino-por-twins-com-divisão-e-movimento-de-blocos-opcional---refino).
  - **R2 (`--refino-fusao`):** R1 + mover a comunidade inteira para a vizinha. **Rejeitada:** funde as cliques dos anéis aos pares (I6: 0,995 → 0,818).
- **Implementação:** `refine_twins_stage` em `partitioner.c`. Comunidades novas usam rótulos vazios reservados (crescimento de K por `graph_stats_compact_labels` com mapa identidade) e removidos na compactação. Cada teste move o bloco e desfaz pelos moves incrementais. Diagnóstico com `PARTITIONER_REFINE_DIAG=1` (stderr, guardado em `optim_stderr.txt` pelo `tcc.py`).
- **Verificação:** sem a flag, partições idênticas (`chk_r1_s12` = `chk_m7_s12`, 576/576; `chk_r1_s3` = `chk_m7_s3`, 320/320). Com `--refino` e `--refino-fusao`: `make asan` + `GRAPH_STATS_SELF_CHECK=1` (objetivo contra reconstrução depois de cada passagem), 14 grafos × A1–A6 × I4/I6, 336 execuções, 0 falhas.
- **Resultado** (detalhes em [investigacoes.md › INV-006](investigacoes.md)):
  - **P1A3I4S3:** AMI médio nos 7 reais 0,494 → **0,504** (7/7 grafos melhoram; Louvain 0,494, Leiden 0,519); 8 principais 0,609 → 0,622; anéis com I6 inalterados (0,995).
  - **Outras variantes nos reais:** P1A3I6S3 0,487 → 0,496 (7/7); P1A4I4S3 0,486 → 0,494; A5 piora (0,488 → 0,482, fragmenta); A2/A6 quase inalteradas.
  - **Custo:** ~2× o tempo total.
- **Consequências:** a lacuna para o Leiden cai cerca de 40% sem usar modularidade e sem perder a proteção contra o limite de resolução. O R2 mostra que a fusão deve continuar com a insularidade: o twins com S3 tem limite de resolução. Adotar ou não `--refino` nas variantes do texto é a Pendência 14.

### DEC-041
**Estudo Leiden-twins (fora do método) e modo sem matrizes K×K** · Estudo à parte · 2026-11-04

- **Contexto:** Prioridade 4 da reunião com o orientador: testar o Leiden usando o twins, seguido do filtro de insularidade. O autor esclareceu que é um estudo à parte, para comparação no TCC, não uma mudança no particionador. O Leiden começa com K = n; o `GraphStats` aloca três matrizes K×K (`inter_edges`, `cross_triangles`, `cross_triangle_cut_edges`), o que daria 27 GB no CoauthorPhysics.
- **Decisão:**
  - `leiden_twins.c`: movimento local rápido, refinamento (γ = 0, θ → 0) e agregação, com twins como qualidade e nós agregados representados como blocos de vértices do grafo original. Flags do `optim`: `--leiden-twins` (substitui as Etapas 2–6; partição inicial da Etapa 1: P1 fecho triangular, P2 todos os vértices isolados), `--leiden-twins-filtro` (nível ≥ 1: um nó só entra numa comunidade não vazia se o par passar em I4 ou I6), `--semente=N`. Exige S3 e A1/A3/A4. Descrição completa em [prioridades/p4_leiden_twins.md](prioridades/p4_leiden_twins.md).
  - `graph_stats_set_pair_matrices(0)`: as construções seguintes não alocam as matrizes K×K. Usado pelo Leiden-twins e pela avaliação final de Q e twins no `optim` e no `sim` (que não leem as matrizes), exceto com A5, que usa `inter_edges` para vol(R_k). O particionador (Etapa 4) continua com as matrizes.
- **Verificação:** regressão sem as flags: `chk_p4_s12` = `chk_r1_s12` (576/576 partições e todas as métricas do `summary.csv` iguais) e `chk_p4_s3` = `chk_r1_s3` (320/320). Leiden-twins: `GRAPH_STATS_SELF_CHECK=1` compara σ, τ e o σ incremental do Leiden com a reconstrução no fim de cada iteração; 70 execuções em `make asan`, 0 falhas.
- **Consequências:** não muda o método nem o default. Resultados em [prioridades/p4_leiden_twins.md](prioridades/p4_leiden_twins.md).

### DEC-042
**Geradores `gerar-anel`/`gerar-lfr` e grupos `aneis_st`/`lfr_escala` no `tcc.py`** · Vigente · 2026-11-04

- **Contexto:** Prioridades 2 e 5 da reunião: curva de escala com as variantes atuais e anéis de cliques ligadas sem triângulo. Os LFR da curva antiga estavam em `/tmp` e foram perdidos; o `generator.c` só gera o F2.
- **Decisão:** em vez de scripts novos, dois subcomandos do `tcc.py`, que gravam `Tests/<nome>/` e os parâmetros em `gerador.json`:
  - `gerar-anel --nome X --cliques N --tamanho s (--emparelhado k | --aleatorio e) [--semente S]`: N cliques K_s; uma ligação entre cliques só entra se os extremos não tiverem vizinho em comum, e no fim confere que os únicos triângulos são os das cliques;
  - `gerar-lfr --nome X --n N [--mu …]`: LFR do networkx com os parâmetros da curva de DEC-032 (τ₁ = 3, τ₂ = 1,5, μ = 0,1, grau médio 10, máximo 50, comunidades de 20 a 100, semente 42). Reproduz os grafos antigos (n = 1.000: m = 5.376, K = 22; n = 2.000: m = 10.804, K = 50).
  - Grupos `aneis_st` (9 anéis) e `lfr_escala` (LFR-E1k a LFR-E64k).
- **Consequências:** como todo `Tests/`, os grafos não vão para o git; regenerar com os comandos de [experimentos.md](experimentos.md).

---

### DEC-043
**Configuração adotada na monografia e pasta `monografia/`** · Vigente · 2026-11-27

- **Contexto:** início da redação da monografia (modelo LaTeX do curso, `ModeloTCC-Latex-2025.zip`, abnTeX2). As Pendências 11, 12 e 14 precisavam de uma escolha para o texto. O autor optou por apresentar uma configuração principal e tratar as demais variantes como ablação.
- **Decisão:**
  - configuração principal do texto: **P1A3I6S3 + Etapa 6** (`--refino`) — revista em 2026-11-27, ver atualização abaixo;
  - variante otimizada para AMI nos grafos reais: **P1A3I4S3 + Etapa 6**;
  - variante barata: **P1A3I6S3 sem a Etapa 6** (decisão do autor, 2026-11-27): ~2,5× mais rápida nos 7 reais (427 s contra 1.095 s), AMI 0,487 contra 0,496 (P1A4I4S3 foi descartada: perde no Karate e nos benchmarks pequenos);
  - as demais variantes (S1/S2, I1–I3/I5, A1/A2/A5/A6, P2, R2) aparecem só na ablação e no catálogo do apêndice;
  - o híbrido com o Leiden e o Leiden-twins ganham uma seção própria nos resultados, sem virar parte do método;
  - a monografia fica em `monografia/` (um `.tex` por capítulo em `elementos-textuais/`); todo número citado deve vir da rodada final consolidada do `tcc.py` e trazer um comentário `% FONTE:`.
- **Consequências:** o default do código (P1A1I1S1) não muda; a rodada final deve executar explicitamente as três configurações. Fecha as Pendências 11, 12 e 14 para o texto. Pendências 4 (parâmetros do LFR1/LFR2) e 2 (relatório SOTA antigo) continuam abertas e afetam o capítulo de resultados.
- **Atualização (2026-11-27, Leiden-twins):** a pedido do autor, o Leiden-twins ganha destaque no texto como o teste que isola a função-objetivo (mesmo otimizador do Leiden, objetivo trocado). Reais: LT + filtro I4 0,525 contra Leiden 0,519, 6 de 7 grafos (p = 0,30), ~5 h contra 18 s; LT + I6 recupera os anéis (0,999). Pequenos: rodada nova `fin_ltf_pequenos` (10 grafos; regressão 16/16 idêntica a `p4_ltf_base`): 0,573/0,574, abaixo do Leiden (0,590) e do nosso (0,607). Continua fora do método (DEC-041).
- **Atualização (2026-11-27):** o autor decidiu que o SBM **não** entra como teste por ora; aparece só nos trabalhos relacionados e nos trabalhos futuros. A métrica principal do texto é o AMI (normalização pela média aritmética, como o NMI_avg), com NMI_avg e ARI como complementares.
- **Atualização (2026-11-27), escolha da principal:** rodadas `esc_pequenos(_r1)`, `esc_aneis(_r1)`, `esc_reais(_r1)` (A1I4, A1I6, A2I6, A3I4, A3I6, todas com o mesmo binário; o binário reproduz `m7_base43`/`m7_grandes` bit a bit). AMI médio com refino:
  - anéis (13): A3I6 0,999, A3I4 0,774, Louvain 0,783, Leiden 0,775 — a I6 vence 13/13 (Wilcoxon p < 0,001), único resultado estatisticamente significativo;
  - 8 pequenos: A3I6 0,617, A3I4 0,622 (difere só no LFR1), Leiden 0,589;
  - 7 reais: A3I6 0,496, A3I4 0,504 (A3I6 perde em 6/7, p = 0,22), Louvain 0,494, Leiden 0,519;
  - A1 × A3: empate em todos os conjuntos (reais 0,497 × 0,496; pequenos 0,616 × 0,617; anéis iguais); A2 é a mais fraca.
  - **Ressalva:** com I6 o K nos reais é 18–109 (Cora 76, PubMed 83, CoauthorPhysics 103) contra 13–28 com I4 e 14–40 do Leiden: a I6 não funde comunidades ligadas sem triângulo cruzado. Reportar K no texto.
  - Decisão: A3I6 + refino como principal (coerente com a tese e única vantagem significativa); I4 como variante na ablação.

---

### DEC-044
**Flags de ablação do modelo** · Vigente · 2026-11-27

- **Contexto:** a estrutura da monografia (DEC-043) pede uma seção de ablação do modelo: retirar a integridade, a atratividade, o refino, o 2-core e a insularidade. Só o refino (`--refino`, DEC-040) já tinha flag.
- **Decisão:** quatro flags no `optim`, todas desligadas por default:
  - `--sem-integridade`: σ ≡ 1 na otimização (Ω = τ);
  - `--sem-atratividade`: τ ≡ 1 na otimização (Ω = σ);
  - `--sem-2core`: sem a poda do 2-core; os vértices fora do núcleo viram órfãos da Etapa 2 (ou singletons em P2), e a Etapa 5 fica vazia;
  - `--sem-insularidade`: a Etapa 4 não roda; o ciclo 3↔4 vira só a Etapa 3 (a Etapa 6, se ligada, continua com suas próprias divisões e movimentos).
- **Implementação:** campos `no_*` em `PartitionerOptions`. σ e τ são substituídos em `eval_objective_live`, o único ponto em que o particionador forma Ω = σ·τ (variável de arquivo, definida e zerada em `partition_by_triangles`). As métricas impressas no fim (Q, Twins) continuam sendo as verdadeiras, para comparar as partições pelo mesmo critério. O `optim` recusa as duas primeiras juntas (Ω constante) e qualquer uma com `--leiden-twins`. No `tcc.py`, passam por `--optim-args`.
- **Regressão:** com as flags desligadas, o resultado é idêntico bit a bit ao das rodadas `esc_*` (DEC-015): `reg044_pequenos`, `reg044_pequenos_r1`, `reg044_aneis`, `reg044_aneis_r1` (5 variantes A1I4/A1I6/A2I6/A3I4/A3I6) deram 240 de 240 partições idênticas (`tcc.py compare`, 2026-11-27). Com isso, as rodadas `esc_*` valem como rodada final da configuração principal e da variante; só as ablações precisam rodar.
- **Resultados parciais (2026-11-27, rodadas `abl_*`, P1A3I6S3 + Etapa 6, AMI médio):**

  | Conjunto | Completo | Sem Etapa 6 | Sem integridade | Sem atratividade | Sem 2-core | Sem insularidade |
  |---|--:|--:|--:|--:|--:|--:|
  | 11 pequenos (8 principais + Celegans, Email, Polblogs) | 0,578 | 0,570 | **0,434** | 0,586 | 0,565 | **0,600** |
  | 10 pequenos (sem o C. elegans — decisão do autor, 2026-11-27: a partição de referência não é ground truth real; é o conjunto da monografia) | 0,607 | 0,597 | **0,463** | 0,603 | 0,592 | **0,621** |
  | 13 anéis (9 AnelST + F1, F1b, F1d, F2) | 0,999 | 0,999 | 0,997 | 0,999 | 0,999 | 0,999 |
  | 7 reais | 0,496 | 0,487 | 0,463 | 0,494 | 0,492 | **0,413** |
  | 7 reais, K (Cora / CoauthorCS / CoauthorPhysics) | 76 / 109 / 103 | 77 / 109 / 103 | 65 / 91 / 84 | 74 / 116 / 101 | 77 / 117 / 104 | 135 / 818 / 1.396 |
  | 7 reais, tempo total (s) | 1.095 | 427 | 1.139 | 904 | 1.048 | 2.018 |

  Leituras: (1) a integridade é indispensável (Email e LFR2 colapsam em K = 1; Karate 0,833); (2) **sem a insularidade, os anéis continuam em 0,999** — a proteção contra o limite de resolução vem de a I6 *não* fundir as cliques (a Etapa 1 já as entrega separadas), e não de uma fusão que a insularidade faça; (3) nos pequenos, tirar a insularidade *melhora* a média (0,600), com K maior (Celegans 19, Email 23, LFR2 16), e tirar a atratividade também (0,586: ganha em Celegans, LFR1, LFR2, Email; perde em Karate e LFR3); (4) o 2-core ajuda pouco (LFR3 0,384 → 0,291; LFR4 0,191 → 0,067 sem ele). Nos 7 reais (rodadas `abl_*_reais`, concluídas em 2026-11-27) a insularidade é a peça mais importante: sem ela o AMI cai de 0,496 para 0,413 e K explode (CoauthorPhysics 1.396; CoauthorCS 818), com o dobro do tempo. A integridade vem em seguida (0,463). A atratividade melhora 5 dos 7 reais (perde em CoauthorCS e AmazonPhoto) e 6 dos 11 pequenos, entre eles as cinco redes sociais clássicas (Karate, Dolphins, Polbooks, Football, Polblogs); a remoção só ajuda nos LFR1/2/4, Email-Eu-core e C. elegans. O 2-core pesa pouco nos reais (0,492) e a Etapa 6 soma +0,009. **Decisão do autor (2026-11-27):** o texto assume a leitura (2): nos anéis, a I6 vale por *não* fundir sem triângulo cruzado (a I4 erra por fundir); o papel positivo da insularidade (fundir) é o dos grafos reais.
- **Consequências:** nenhuma mudança no comportamento default. Teste rápido no Karate (P1A3I6S3 + Etapa 6): NMI 1,000 completo; 0,836 sem integridade; 0,837 sem atratividade; 1,000 sem 2-core e sem insularidade (o Karate tem um só vértice de grau 1 e a Etapa 1 já entrega K = 2).

### DEC-045
**Data:** 2026-11-28
**Decisão:** a integridade σ = (1/n) Σ_k n_k σ_k passa a ser somada em ponto fixo (escala 2^-ETA_FIXED_BITS, como a soma dos engajamentos, DEC-031/032): cada parcela n_k σ_k é arredondada com `llround` e somada em `long long` (`objective.c`, `integrity`).
**Motivo:** em ponto flutuante, a soma dependia da ordem dos rótulos; depois de uma compactação, a mesma partição podia receber Ω diferente no último dígito. Com a soma exata, Ω é função da partição (não da rotulagem), e a proposição de terminação do refino por Twins (Etapa 6 no código; Etapa 5 na monografia) vale para o programa, não só em aritmética exata.
**Regressão:** `results/reg045_fila.sh` (log em `results/reg045_fila.log`) contra esc_*, fin_didaticos*, fin_ltf_pequenos e fin_lfr_escala*. Resultado: 197/198 partições idênticas (pequenos, anéis, didáticos, Leiden-twins pequenos, reais e LFR de escala, com e sem `--refino`). A única diferença, P1A3I4S3 + `--refino` no AnelST-G-E6, tem K, Q, Ω, NMI, AMI e ARI idênticos: o binário antigo movia um bloco a mais na Etapa 6 (2 contra 1) por um ganho que era só erro de arredondamento. Nenhum número da monografia muda.

### DEC-046
**Data:** 2026-12-01
**Decisão:** complementa a DEC-014. Passam a ser versionados: `monografia/` (fontes `.tex`, `.bib`, tabelas geradas, figuras e `gerar_tabelas.py`), `leiden_twins.c/h`, `docs/prioridades/*.md` e o gerador `gerar_pdf.py`, `experiments/*.csv` novos, os `manifest.json`/`summary.csv` de todas as rodadas e os scripts de fila `results/*_fila.sh`, além de `rascunho.tex` e `evoluçãodospedidos.txt` (histórico do texto e dos pedidos do orientador). Ficam fora: `*.zip` (o modelo do curso e o pacote para o Overleaf, regeneráveis), PDFs gerados (`monografia/*.pdf`, `docs/prioridades/pdf/`), intermediários do LaTeX/bibtex/glossaries e logs das filas (`results/*.log`).
**Motivo:** pedido do autor para organizar o repositório em commits antes da versão final da monografia; o texto precisa ser rastreável junto com os resultados que cita.
**Consequências:** os commits do trabalho acumulado desde 2026-11-03 foram separados por tema (código e documentação; resultados; monografia). As entradas "[Não commitado]" do CHANGELOG passam a ter só a data.
**Autoria (2026-12-01):** os commits ainda não enviados ao GitHub (posteriores a `b3b0fa0`, o `main` remoto) foram reescritos com `git filter-branch --env-filter` para o autor "Luiz Brasil" com o e-mail noreply da conta do GitHub, configurado agora no `.git/config` do repositório; o e-mail anterior era o corporativo. As árvores são idênticas (conferido commit a commit). Os hashes citados em `manifest.json`, CHANGELOG e docs foram trocados pelos novos: `5da4d81` → `57dcfa7`, `be332e4` → `1f4959b`, `422faf9` → `ae0756c`, `1073219` → `64fc679`, `973cf1e` → `c26c3e9`, `5808e12` → `3a77969`, `427d397` → `cae85e8`, `7816bb4` → `821e411`, `b2b79e4` → `7ca9b3d`, `516a24b` → `f132d79`. Na mesma reescrita, as mensagens "a" e "b" de 2026-08-30 foram trocadas por descrições do conteúdo (variantes A1–A3/I1–I3). Os commits já publicados no `main` não foram alterados.

### DEC-047
**Data:** 2026-12-07
**Decisão:** para medir o peso da partição inicial (o fecho triangular da Etapa 1, o "chute"), o `optim` ganha `--so-chute`: devolve a partição da Etapa 1 com a poda do 2-core e para; os vértices sem rótulo (órfãos e periferia) ficam isolados, exatamente como na entrada do Leiden-twins (DEC-041). O `scripts/run_sota_baselines.py` ganha o modo `--chute RODADA:VARIANTE`, que roda o Leiden com modularidade (cdlib/leidenalg, resolução 1, 10 sementes) em dois braços com a mesma chamada: a partir de vértices isolados e com `initial_membership` = o chute gravado pela rodada. Estudo à parte: não muda o método.
**Desenho:** otimizador {Leiden-Q, Leiden-Ω, nosso pipeline} × início {vértices isolados, chute}, mais o chute sozinho, em pequenos (9), anéis e reais (7). Fila em `results/chute_fila.sh`.
**Regressão:** sem a flag o código é o mesmo (o bloco do Leiden-twins só ganhou um `if`). `reg047_pequenos`, `reg047_pequenos_r1` e `reg047_ltf_pequenos` contra as `reg045_*`: 60/60 partições idênticas.

### DEC-048
**Data:** 2026-12-09
**Contexto:** o orientador lembrou que a integridade combinada era a densidade (S2, Eqs. 2–3 do rascunho dele), que dá σ = 1 no anel de cliques particionado corretamente e não tem limite de resolução; a S3 (DEC-035) não tinha sido apresentada a ele explicitamente. Para decidir entre S2 e S3 no texto é preciso comparar as duas em todos os experimentos, inclusive no Leiden-twins, que só aceitava S3.
**Decisão:** `leiden_twins.c` passa a aceitar S2: `lt_term` calcula n_k·2m_k/(n_k(n_k−1)) (0 para comunidade de um vértice), na mesma forma de `objective.c`. Estudo à parte; o método não muda.
**Regressão:** com S3, `reg048_lt_pequenos`, `reg048_lt_aneis` e `reg048_ltf_pequenos` contra `chute_lt_pequenos`, `chute_lt_aneis` e `fin_ltf_pequenos`: 64/64 partições idênticas. Com S2, `GRAPH_STATS_SELF_CHECK=1` (σ incremental do Leiden contra a reconstrução a cada iteração) em 6 grafos × {sem filtro, filtro I4, filtro I6}: 0 divergências.
**Experimentos:** fila `results/s2_fila.sh` (pipeline com S2 + I2, a formulação original completa; Leiden-twins com S2 sem filtro e com filtros I4/I6).

### DEC-050
**Data:** 2026-12-10
**Contexto:** revisão crítica da monografia. O enunciado do problema (cap. 4) afirmava que o particionador encontra uma partição em equilíbrio (nenhuma migração melhora Ω; todos os pares vizinhos insulares), e um TODO desconfiava de que as Etapas 5 e 6 do texto (refino e periferia) violassem isso. A revisão pediu também testes de robustez: anéis cujas cliques compartilham triângulos, curva de mistura no LFR, sensibilidade à numeração e baselines estocásticos com 10 sementes.
**Decisão (ferramentas; o método não muda):**
- `sim --equilibrio`: para uma partição pronta, testa todas as migrações de vértices de borda para comunidades vizinhas (separando 2-core e periferia) e todos os pares de comunidades vizinhas contra I4 (g > 0) e I6 (g > 0 e T_cross > 0). Imprime a linha `EQUILIBRIO border_core bad_core border_per bad_per pairs i4 i6 maxgain`.
- `tcc.py gerar-anel --triangulos b`: b pontes triangulares por par de cliques vizinhas (vértice j liga-se a 2j e 2j+1 da clique seguinte). Grupo `aneis_t` (AnelT-K5-t1/t2, AnelT-K6-t1/t2/t3).
- `tcc.py permutar --grafo X --copias 10 --semente 1000`: cópias X-p1…p10 com vértices renumerados (semente 1000+i).
- Grupo `lfr_mu`: LFR-M{1..8}-s{1..5}, n = 1000, μ = m/10, semente 100·m + r (demais parâmetros como a curva de escala).
- `run_sota_baselines.py --multisementes LISTA --grafos ... --sementes 10`: Infomap e LPA também semeados; slug `<método>_ms`; AMI/NMI médios e desvio, ARI/K/Q da 1.ª semente. `gerar_tabelas.py` usa os `_ms` quando existem.
**Regressão:** `eq050_debug` (32 grafos × I4/I6, `--refino --debug`) reproduz as partições de `esc_*_r1`, exceto AnelST-G-E6 com I4 (partição diferente com K, Q, Ω e AMI idênticos, anel simétrico). `eq050_debug_reais` (Cora, LastFMAsia, PubMed): idênticas.
**Resultados:**
- Equilíbrio ao fim do ciclo Etapas 3–4 (último checkpoint fase3/fase4): 64/64 casos pequenos e anéis sem violação (62 sem o F1d); Cora 1/928 vértices de borda do 2-core com migração vantajosa (ganho 1,4e-5); LastFMAsia e PubMed 0; I6 nunca violada.
- Partição final: violações da condição 1 vêm da periferia (Etapa 6 do texto; a variante econômica tem contagens parecidas): PubMed 93 + 81, AmazonComputers 30 + 1, CoauthorCS 21 + 6, CoauthorPhysics 22 + 5, Cora 9 + 6, LastFMAsia 2 + 11, AmazonPhoto 2; LFR3 1, LFR4 (econ.) 2; ganhos ≤ 3,7e-4. Condição 2: o refino cria pares aceitos pela I6 em AmazonComputers (53), CoauthorPhysics (3) e PubMed (2), nenhum na econômica; com I4, em AnelST-A2 (6), A3 (24), G-A2 (4) e PubMed (3).
- AnelT: principal = variante base, AMI 0,64–0,86 (média 0,722); Louvain 0,733, Leiden 0,736, LPA 0,91–0,99. A proteção some quando as cliques compartilham triângulos.
- LFR-μ: μ ≤ 0,4 o principal perde para o Leiden em 19/20 (p < 1e-5); μ ≥ 0,5 vence em 20/20, com AMI ≤ 0,235 (Infomap e LPA dão K = 1).
- Permutações: média 0,615 contra 0,627 na numeração original; Karate, Dolphins e Polbooks invariantes; a numeração original é a melhor cópia em Football, LFR1, LFR4 e Polblogs.
- Baselines 10 sementes: pequenos Infomap 0,523, LPA 0,501 (a vantagem sobre o LPA deixa de ser significativa, p = 0,074); anéis LPA 0,936 (perde nos 13).
**Achado:** `Tests/F1d` é cópia byte a byte de `Tests/F1` (arestas e referência), criada para testar como o Twins avaliaria a partição. **Decisão do autor (2026-12-10):** o F1d sai do conjunto de anéis da monografia (12 anéis; `gerar_tabelas.py`, `ANEIS`). Efeitos: principal 0,999 → 0,998; Wilcoxon 13/13 p = 0,0002 → 12/12 p = 0,0005; LPA 0,936 → 0,931; Infomap 0,667 → 0,673; CPM γ = 0,05 0,851 → 0,839; teste da fusão por Twins (INV-006, R2) 0,995 → 0,818 vira 0,994 → 0,823 em F1, F1b e F2. As rodadas antigas continuam com o F1d.
**Monografia:** enunciado do problema reescrito com esses números; novas seções 5.x (anéis com triângulos, mistura no LFR, numeração); limitações e conclusão ajustadas. Rodadas: `eq050_*` (fila `results/eq050_fila.sh`). A fila rodou com o python do sistema, sem sklearn, e as rodadas `eq050_*` saíram sem AMI/ARI (só um aviso no stderr). Correção: `tcc.py run` e `tcc.py resumo --recalcular` (nova opção, que reavalia as partições gravadas) reexecutam com `.venv/bin/python` quando falta o sklearn, e abortam se não houver `.venv`. As `eq050_*` foram reavaliadas com `resumo --recalcular` (colunas 1–18 idênticas às da correção manual). 18 rodadas antigas de regressão (`antes_*`, `depois_*`, `chk_*`, ~7.600 partições, nenhuma citada na monografia) também não têm AMI; ficam como estão, porque reavaliá-las com o `sim` atual (ponto fixo, DEC-045) reescreveria Q/σ/Ω históricos.

**Adendo (2026-12-10, pedido do orientador): distância ao melhor resultado.** Para cada grafo, d_m = max AMI − AMI_m entre os cinco métodos executados em todos os conjuntos (principal, Louvain, Leiden, Infomap, LPA), nos 80 grafos com referência (anéis 12, pequenos 9, reais 7, LFR escala 7, LFR mistura 40, anéis com triângulos 5). `gerar_tabelas.py` → `tab_distancia.tex`; Seção sec:distancia do cap. 5 (referência: Dolan e Moré 2002, perfis de desempenho). Resultado: média 0,038 (Leiden 0,072, Louvain 0,080, LPA 0,106, Infomap 0,123); sem os anéis, 0,029 contra 0,031 do Leiden; máximo sem os anéis 0,198 (Leiden 0,329, Louvain 0,406, Infomap 0,577, LPA 0,678). A principal é a pior dos cinco em 14 grafos, todos LFR com μ ≤ 0,3 (margem máxima 0,168).

### DEC-051
**Data:** 2026-12-11. **Pedido do orientador (Ronald), aceito pelo autor:** os anéis com triângulos entre cliques (AnelT, rodada `eq050_aneis_t`) saem da monografia.
**Motivo (orientador):** os AnelT foram propostos para uma linha de investigação que partia da integridade antiga; com a integridade atual (S3) essa linha deixou de fazer sentido, e o conjunto não responde a nenhuma pergunta do texto. Fica como investigação futura.
**O que muda no texto:** sai a seção 5.x dos anéis com triângulos e as linhas do Apêndice C; a distância ao melhor passa a 75 grafos (principal 0,025 contra Leiden 0,062, Louvain 0,070, Infomap 0,100, LPA 0,113; maior distância do principal 0,198; contra o Leiden, mais perto em 46 e mais longe em 29, Wilcoxon p = 0,024; sem os anéis de cliques, inalterado: 0,029 × 0,031, p = 0,93). O mecanismo (comunidades vizinhas com triângulo cruzado satisfazem a condição T_cross > 0 e a fusão volta a ser decidida pelo ganho) continua dito no texto como limitação e trabalho futuro, sem os números.
**Preservado:** grafos em `Tests/AnelT-*`, rodada `eq050_aneis_t`, `experiments/ms_aneis_t.csv` e os resultados registrados na DEC-050 (principal = variante base, AMI 0,64–0,86).
**REVERTIDA no mesmo dia (2026-12-11, 18h, pedido do orientador):** o orientador reconsiderou: como a integridade S3 se comporta como uma modularidade ponderada, que tende a fundir comunidades, os anéis com triângulos tornam a comparação mais justa e mostram que o freio é a insularidade. Os AnelT voltam ao texto como na DEC-050 (seção 5.5, Apêndice C, distância com 80 grafos: 0,038; p = 0,041). Ficam da DEC-051 só as duas correções abaixo; a nota da Tabela de distâncias passa a dizer que "Sem anéis" exclui os dois conjuntos de anéis.
**Junto:** legenda da Tabela de distâncias reescrita (o orientador leu o valor entre parênteses como AMI) e a frase "raramente é o melhor" corrigida: fora dos anéis, o principal é o melhor em 26 de 63 grafos, 20 deles nos LFR com μ ≥ 0,5.
**Também (2026-12-11):** nova seção 6.5, uso de ferramentas de IA (Cursor e Claude Code), a pedido do autor; modelos a preencher pelo autor.

## Pendências e questões em aberto

Itens que dependem de decisão do autor. Ao decidir, criar a DEC correspondente e remover daqui.

1. **P2 degenera.** Com singletons, twins = 0 em todo lado e nenhuma migração acontece; I1 deixa tudo em singletons e I2/I3 colapsam o grafo em K = 1 (números em [variantes.md](variantes.md#achados-conhecidos-por-variante)). Opções: (a) aceitar e reportar como resultado negativo; (b) mudar o critério de aceitação da Etapa 3 quando twins = 0 (ex.: desempate por Q ou por arestas internas); (c) usar P2 só em conjunto com um passo de agregação prévio.
2. **`experiments/comparacao_sota.md`/`.tex` estão desatualizados e não são regeneráveis tal como estão.** Eles têm um layout (tabelas separadas para LFR2) que o gerador atual não produz, ou seja, foram editados à mão ou vieram de outra versão do script. Além disso, são anteriores às execuções de Polblogs de 02/10/2026: regenerando a partir de `legado_fast_S1`, só mudariam Polblogs A1I1 e A3I2 (ex.: NMI de A3I2 0,718 → 0,712). Decidir: (a) incorporar o layout LFR2 ao gerador e regenerar; ou (b) manter o arquivo atual como versão congelada.
3. **Debug × fast diferem em Polblogs.** `legado_debug_S1` e `legado_fast_S1` têm 394/396 partições idênticas; só Polblogs P1A1I1S1 e P1A3I2S1 divergem (o código mudou entre as rodadas). Para o texto, usar `legado_fast_S1` (mais recente) ou refazer.
4. ~~**Parâmetros de LFR1 e LFR2** não estão registrados.~~ **Resolvida (2026-11-27):** recuperados das conversas do Cursor e **confirmados regenerando os grafos** (`nx.LFR_benchmark_graph`, NetworkX 3.6.1; arestas idênticas às de `Tests/`, descontados os laços que o leitor descarta). LFR1/LFR3/LFR4: `generate_lfr.py` com os padrões — n = 100, τ1 = 2,5, τ2 = 1,5, grau médio-alvo 6, comunidade mínima 10, semente 7 — e μ = 0,1 / 0,3 / 0,5. LFR2: n = 500, τ1 = 2,5, τ2 = 1,5, **μ = 0,4**, grau médio-alvo 10, comunidade mínima 15, semente 33 (uma conversa dizia μ = 0,1 para o LFR2; está errado).
5. **`optim --debug` depende do diretório corrente** (chama `./eval_nmi` e `python3 plot_partition.py`). O `tcc.py` sempre executa a partir da raiz, então só afeta o uso manual.
6. **Backup dos datasets** de `Tests/`, que estão fora do git (DEC-014).
7. **I3 lê `cross_triangle_cut_edges` desatualizado no 1.º teste de cada chamada da Etapa 4** (encontrado em 2026-11-02). Os moves das Etapas 2 e 3 não mantêm essa matriz; ela só é recontada na 1.ª fusão. Logo, até a 1.ª fusão de cada chamada, os testes I3 usam valores do último rebuild/fusão, não da partição corrente. DEC-029 preserva esse comportamento de propósito. Corrigir (recontar no início de cada chamada) **muda resultados de I3** e exige DEC própria e nova rodada.
8. ~~**M6 como default?**~~ Resolvida por DEC-036. (2026-11-03) `--cand-vizinhos` melhorou o AMI em 18 de 21 pares nos grafos reais grandes e não piorou as variantes escolhidas nos benchmarks pequenos (DEC-034). Adotá-lo como default muda resultados já reportados, então precisa de decisão do autor e nova rodada de referência.
9. ~~**Nova integridade S3 com termo nulo?**~~ Implementada em DEC-035; avaliação em INV-002. (2026-11-03) INV-001 mostrou que twins com S2 premia a fragmentação: a nossa partição fragmentada tem twins 3–27× maior que a do GT e a do Leiden nos grafos reais grandes. A candidata σ_k = 2m_k/vol_k − vol_k/2m (só arestas, O(1) por comunidade) ordena Leiden acima da nossa partição nos 5 grafos testados e dá 0 para as partições triviais. Implementar como variante S3 e testar exige DEC própria.
10. **OgbnArxiv (169 mil vértices) não terminou** na rodada de 2026-11-03 (mais de 4,5 h por variante até a máquina reiniciar). Precisa de profiling (provável peso do laço de pares de vizinhos em grafos densos, M4) antes de nova tentativa.
11. **Qual insularidade adotar para as variantes do texto?** (2026-11-03, DEC-037) I4/I5 são as melhores nos grafos reais grandes e nos benchmarks principais, mas perdem nos sintéticos de anel de cliques (limite de resolução). I6 preserva os sintéticos e recupera parte do ganho nos reais. I3 continua melhor em Email-Eu-core. Escolha do autor; a recomendação registrada em INV-002 é P1A3I4S3 (reais) com I6 como variante robusta.
12. **Qual definição de t_{v,k} a atratividade do texto usa?** (2026-11-03, DEC-038, INV-004) A1–A3 contam os triângulos internos de C_k que tocam N[v] (alcance pela vizinhança); A4/A5 contam só os triângulos que contêm v. Com alcance, o τ prefere fundir comunidades vizinhas (inclusive cliques no anel), mas no pipeline atual A3 ainda dá o melhor AMI médio (0,494 contra 0,486–0,488). A4 é mais simples de explicar e 2–2,6× mais rápida. Escolha do autor; a proteção contra o limite de resolução vem da insularidade (I6) em qualquer dos casos.
13. **O método deve ser apresentado também como inicializador do Leiden?** (2026-11-04, INV-005, [proposta_hibrido.md](proposta_hibrido.md)) Partindo de P1A3I4S3, o Leiden chega a AMI médio 0,528 nos 7 grafos reais (Leiden do zero 0,519; 10 sementes), com variância menor. Em troca, o objetivo final vira modularidade, a proteção contra o limite de resolução se perde (anéis: 0,995 → 0,791) e os benchmarks pequenos pioram (0,609 → 0,591). Para discutir com o orientador.

14. **Adotar a Etapa 6 (`--refino`) nas variantes do texto?** (2026-11-04, DEC-040, INV-006) Com P1A3I4S3, o AMI médio nos 7 reais sobe de 0,494 para 0,504 (7/7 grafos; Louvain 0,494, Leiden 0,519) e nos 8 principais de 0,609 para 0,622, sem mudar os anéis de cliques com I6. Custo ~2× no tempo. É a alternativa ao híbrido da Pendência 13 que mantém o twins como critério final. Escolha do autor; recomendação: adotar com A3 (e A4); não usar com A5, que fragmenta.

Resolvidas em 2026-10-26: significado do prefixo `F` (= *fast*, DEC-025); pipeline SOTA apontando para pastas inexistentes (DEC-027); `matrix_summary.csv` sem P/S (substituído pelo `summary.csv` por rodada, DEC-025).
