# Changelog

Histórico de mudanças do particionador. Entradas anteriores a 2026-10-26 foram reconstruídas a partir do histórico do git (mensagens de commit e diffs). Decisões detalhadas em [docs/decisoes.md](docs/decisoes.md).

## 2026-12-11 — Legenda da tabela de distâncias e seção sobre uso de IA
- Anéis AnelT retirados e, no mesmo dia, devolvidos a pedido do orientador (DEC-051, revertida). Ficam a legenda nova da tabela de distâncias e a seção 6.5 sobre o uso de IA.

## 2026-12-10 — Verificação do equilíbrio e testes de robustez
- `sim --equilibrio` (DEC-050); `tcc.py gerar-anel --triangulos`, `tcc.py permutar`, grupos `aneis_t` e `lfr_mu`; `run_sota_baselines.py --multisementes`. O particionador não muda (regressão `eq050_debug*`).
- `tcc.py run` e `tcc.py resumo --recalcular` reexecutam com o `.venv` quando falta o sklearn (antes gravavam rodadas sem AMI/ARI).
- Monografia: F1d (cópia do F1) retirado do conjunto de anéis.

## 2026-12-09 — Integridade original (S2) no Leiden-twins
- `leiden_twins.c` aceita S2 (DEC-048), para comparar S2 e S3 em todos os experimentos. S3 inalterada (64/64 idênticas).

## 2026-12-07 — Estudo do chute inicial
- `optim --so-chute` (só a Etapa 1) e `run_sota_baselines.py --chute` (Leiden com modularidade a partir de vértices isolados e a partir do chute), DEC-047. Default inalterado (60/60 idênticas).

## 2026-12-01 — Organização do repositório
- DEC-046: `.gitignore` cobre zips, PDFs gerados, intermediários do LaTeX e logs das filas; monografia, resultados agregados e scripts de fila passam a ser versionados.
- Rodada `arxiv_final`: configuração principal e variante base com refino no OgbnArxiv.

## 2026-11-28 — Integridade em ponto fixo e debate do anel
- DEC-045: soma da integridade em ponto fixo (`objective.c`); Ω passa a ser função da partição. Regressão 197/198 idênticas (a diferença é um movimento por erro de arredondamento, sem efeito nas métricas).
- INV-008: limiar de q a partir do qual o Twins prefere pares no anel de K5 (14, contra 24 da modularidade).

## 2026-11-27 — Monografia, escolha da configuração e flags de ablação
- `monografia/` criada a partir do modelo do curso (DEC-043); configuração principal P1A3I6S3 + Etapa 6 (rodadas `esc_*`).
- `optim`: `--sem-integridade`, `--sem-atratividade`, `--sem-2core`, `--sem-insularidade` (DEC-044); default inalterado.
- `tcc.py`: aviso quando o sklearn falta e o AMI/ARI não é calculado.
- `docs/variantes.md`: corrigido t_{v,k} numa clique para 3·C(n_k,3) (A3).

## 2026-11-04 — Prioridades da reunião com o orientador

- Documentos por prioridade em `docs/prioridades/` (complexidade, escala com ground truth, chute com vértices isolados, Leiden-twins, anéis sem triângulo, paralelismo).
- Estudo à parte `--leiden-twins` / `--leiden-twins-filtro` / `--semente=N` (`leiden_twins.c`, DEC-041): Leiden com twins como qualidade no lugar das Etapas 2–6. Não muda o método.
- `graph_stats_set_pair_matrices(0)`: construção sem as matrizes K×K, usada pelo Leiden-twins e pela avaliação final do `optim`/`sim` (exceto A5). Partições e métricas idênticas (DEC-041).
- `tcc.py gerar-anel` e `tcc.py gerar-lfr`; grupos `aneis_st` e `lfr_escala` (DEC-042).

## 2026-11-04 — Etapa 6 opcional: refino por twins

- `--refino` (R1, DEC-040): depois do ciclo 3↔4, divide comunidades em subcomunidades e move-as inteiras (para comunidade nova ou vizinha) quando o twins melhora; intercalada com a Etapa 3. Default desligado; sem a flag, partições idênticas. P1A3I4S3: AMI médio nos 7 reais 0,494 → 0,504 (7/7), 8 principais 0,609 → 0,622, anéis com I6 inalterados; ~2× o tempo. Investigação em INV-006.
- `--refino-fusao` (R2): R1 + fusão de comunidades inteiras por twins. Rejeitada (anéis com I6: 0,995 → 0,818).

## 2026-11-03 — M7 e agregação do delta de `tvk`

- Triângulos de cada vértice pré-computados (M7) e delta de `tvk` agregado por vértice; peso 3 constante dos triângulos quase contidos de A3 (DEC-039). Partições idênticas; P1A3I4S3 1,6–4,6× mais rápida (AmazonComputers 1.937 → 418 s), A4/A6 até 22× (748 → 34 s).

## 2026-11-03 — Atratividades A4, A5 e A6, em teste

- A6: η de A2 (ranking) com o t_{v,k} de triângulos próprios de A4 (DEC-038).

- A4: t_{v,k} só com triângulos que contêm v; η de A1. A5: fração própria menos vol_k/vol(R_k), com R_k = C_k e as comunidades adjacentes (DEC-038). A1–A3 e o default inalterados.

## 2026-11-03 — Atratividades candidatas, só avaliação

- `sim --tau-alt` imprime τ e twins de atratividades candidatas com triângulos próprios e/ou termo nulo (`tau_alt.c`). Só avaliação: o `optim` não usa, e a saída do `sim` sem a flag não muda. Investigação em `docs/investigacoes.md` (INV-003, INV-004).

## 2026-11-03 — S3, M6 default e insularidades I4–I6

- Integridade S3 = 2m_k/vol_k − vol_k/2m (DEC-035).
- M6 passa a ser o default; `--cand-todas` reproduz o comportamento anterior (DEC-036).
- Insularidades I4 (termo nulo), I5 (ganho de S3) e I6 (termo nulo com triângulo cruzado) (DEC-037). Nos grafos reais grandes, K cai de centenas para 11–50 e o AMI sobe de 0,05 a 0,14; LastFMAsia supera o Leiden.
- Investigação em `docs/investigacoes.md` (INV-002). `tcc.py` aceita S3 e I4–I6.

## 2026-11-03 — τ incremental, `tvk` esparso, heaps, M6 e grafos reais grandes

- τ mantido incrementalmente em ponto fixo (DEC-032). Muda só desempates exatos em A2; LFR com n = 4.000 cai de 423 s para 1,2 s.
- `tvk` esparso, heaps com o mesmo desempate e índice de membros dinâmico (DEC-033). Partições idênticas.
- Opção `--cand-vizinhos` (M6, DEC-034): Etapas 2 e 5 testam só as comunidades dos vizinhos. Default inalterado. +0,020 de AMI médio nos grafos reais grandes.
- `scripts/tcc.py run --optim-args=…` e `scripts/run_sota_baselines.py --grafos/--csv/--sem-tex/--sim-baselines=…`.
- Primeira rodada nos grafos reais grandes (DEC-031) contra os SOTA: `experiments/sota_reais_grandes.csv`. Investigação da fragmentação em `docs/investigacoes.md` (INV-001).

## 2026-11-03 — `tvk` agregado por vértice

- `delta_triangles_at_vertex` agrega a atualização de `tvk` de todos os triângulos internos de v: O(d_v + Σ_a d_a) em vez de O(t_v·Δ) (DEC-030). Partições idênticas; S2 1,5–2,2× mais rápido nos grafos grandes. Detalhes em [docs/desempenho.md](docs/desempenho.md).

## 2026-11-02 — otimizações das estatísticas incrementais

Sem mudança de resultados (partições idênticas em todas as rodadas de verificação). Detalhes e ganhos em [docs/desempenho.md](docs/desempenho.md).

- S2 passa a ser a integridade principal; o custo de S1 (BFS) não será otimizado (DEC-028).
- G2: `tvk` atualizado por soma direta nos vizinhos, sem `qsort` por triângulo (DEC-029).
- G3: `cross_triangle_cut_edges` só é mantido em I3 (global na 1.ª fusão de cada chamada da Etapa 4, delta local nas seguintes) (DEC-029).
- G4: sem rebuild completo após a Etapa 4; `graph_stats_compact_labels` reindexa as estatísticas (DEC-029).
- `make asan`: `graph_stats_assert_matches_rebuild` compara todos os campos por igualdade exata.
- Ganho em S2: 4,2–8,2× em Email-Eu-core e 11,5–20,9× em Polblogs.

## 2026-10-26 — scripts de teste unificados

- Novo `scripts/tcc.py` (`run`, `compare`, `list`, `resumo`): rodadas em `results/<rodada>/<P?A?I?S?>/<grafo>/` com `manifest.json` e `summary.csv` (DEC-024, DEC-025).
- Removidos (arquivados em `results/legado_arquivo/`): `run_optim_plots.sh`, `run_tests_matrix.sh`, `run_matrix_rerun_compare.sh`, `scripts/run_matrix_s2.sh`, `scripts/snapshot_matrix_metrics.py`, `scripts/compare_matrix_snapshots.py`, `scripts/regression_check.sh`.
- Pastas `Tests*` migradas para rodadas `legado_*`; `Tests/<grafo>/` passa a conter só dados (DEC-026).
- SOTA: `run_sota_baselines.py`, `generate_comparacao_sota_md.py`, `ensure_sota_extras.sh` e `run_sota_compare.sh` leem o nosso método de uma rodada (`--rodada`, default `legado_fast_S1`) (DEC-027).

## 2026-10-26 — organização do repositório

Sem mudança de resultados: 648 execuções (18 grafos × 36 combinações de variantes) idênticas byte a byte à versão anterior (DEC-015).

### Código
- Novo `util.c`/`util.h` com funções antes duplicadas em 5 arquivos (DEC-012).
- `GraphStats`: removidos `dvk`, `cut_edges`, `n_labeled`, `degree`, nunca lidos (DEC-016).
- `graph_stats_move_vertex` recebe workspace; um único workspace por execução (DEC-017).
- `graph_load.c`: aceita linhas `#` e avisa ao encontrar token inválido em vez de truncar em silêncio (DEC-019).
- `variants.h`: `VariantSet` e `parse_variant_flag`, parse de flags compartilhado por `optim` e `sim` (DEC-020).
- `Makefile`: dependências automáticas de header, alvos `tools` e `asan` (DEC-013).

### Scripts
- `run_tests_matrix.sh` / `snapshot_matrix_metrics.py` / `run_matrix_rerun_compare.sh`: prefixo de pasta único (`--prefix`, default `TestsF`); o snapshot lia pastas inexistentes (DEC-021).
- `run_optim_plots.sh`: uso documenta `--S1|--S2`.
- Novo `scripts/regression_check.sh` (DEC-015).

### Repositório e documentação
- `.gitignore`: todas as pastas `Tests*`, `Benchmarks/`, `experiments/runs/`, intermediários LaTeX; binários `eval_nmi` e `optim_asan` deixam de ser versionados (DEC-014).
- Documentação reorganizada em `docs/` (DEC-022): `algoritmo.md`, `arquitetura.md`, `variantes.md`, `experimentos.md`, `decisoes.md`, `grafos_de_teste.md`, pseudocódigo.
- `requirements.txt` (DEC-023).

## Trabalho anterior a 2026-10-26

Presente na árvore de trabalho no início da organização, sem commit:
- Variantes de integridade **S1/S2** (`--S1|--S2`) e de partição inicial **P1/P2** (`--P1|--P2`).
- Estatísticas incrementais (`graph_stats_move_vertex*`, `graph_stats_merge_communities`) e workspace de buffers.
- Etapa 4 em varredura sequencial (comunidades menor → maior, várias fusões por chamada).
- Scripts de matriz, baselines SOTA e relatórios (`run_tests_matrix.sh`, `run_sota_compare.sh`, `scripts/`).

## 2026-08-30 — `f132d79`, `7ca9b3d`
- Variantes de atratividade **A1/A2/A3** e insularidade **I1/I2/I3** com flags; `variants.h`; registro em `experiments/variants.md`.

## 2026-08-05 — `d63e049`, `b3b0fa0`
- Integridade reformulada como eficiência global de Latora–Marchiori (atual S1).
- Atribuição de órfãos (Etapas 2 e final) por fronteira dinâmica.

## 2026-08-03 — `50ba6d8`
- Atratividade reformulada; remoção do "triplete"; Etapa 3 restrita a comunidades afetadas.

## 2026-07-30 — `40511a4`
- Integridade e atratividade por comunidade no `sim`; debug desligado por padrão; ciclo Etapas 3–4 melhorado.

## 2026-07-02 — `3e10dab`
- Flag `--debug`; gerador `generate_lfr.py`.

## 2026-06-18 — `61a3f67`
- Melhorias de debug; alteração da atratividade.

## 2026-05-07 — `930ac44`
- Grafo denso com `vertex_ids.txt` (`graph_load.c`), formato de partição em duas colunas com leitura do legado, 2-core, limite de 512 voltas.

## 2026-04-09 — `6752823`
- Insularidade alterada; `eval_nmi`; `plot_partition.py`.

## 2026-03-26 — `154f7c4`
- Primeira implementação do particionador.

## 2026-03-25 — commits iniciais
- Simulador (`sim`), leitura de partições, `Tests/` retirada do versionamento.
