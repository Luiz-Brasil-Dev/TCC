# Changelog

Histórico de mudanças do particionador. Entradas anteriores a 2026-10-26 foram reconstruídas a partir do histórico do git (mensagens de commit e diffs). Decisões detalhadas em [docs/decisoes.md](docs/decisoes.md).

## [Não commitado] — Atratividades A4, A5 e A6, em teste (2026-11-03)

- A6: η de A2 (ranking) com o t_{v,k} de triângulos próprios de A4 (DEC-038).

- A4: t_{v,k} só com triângulos que contêm v; η de A1. A5: fração própria menos vol_k/vol(R_k), com R_k = C_k e as comunidades adjacentes (DEC-038). A1–A3 e o default inalterados.

## [Não commitado] — Atratividades candidatas, só avaliação (2026-11-03)

- `sim --tau-alt` imprime τ e twins de atratividades candidatas com triângulos próprios e/ou termo nulo (`tau_alt.c`). Só avaliação: o `optim` não usa, e a saída do `sim` sem a flag não muda. Investigação em `docs/investigacoes.md` (INV-003, INV-004).

## [Não commitado] — S3, M6 default e insularidades I4–I6 (2026-11-03)

- Integridade S3 = 2m_k/vol_k − vol_k/2m (DEC-035).
- M6 passa a ser o default; `--cand-todas` reproduz o comportamento anterior (DEC-036).
- Insularidades I4 (termo nulo), I5 (ganho de S3) e I6 (termo nulo com triângulo cruzado) (DEC-037). Nos grafos reais grandes, K cai de centenas para 11–50 e o AMI sobe de 0,05 a 0,14; LastFMAsia supera o Leiden.
- Investigação em `docs/investigacoes.md` (INV-002). `tcc.py` aceita S3 e I4–I6.

## [Não commitado] — τ incremental, `tvk` esparso, heaps, M6 e grafos reais grandes (2026-11-03)

- τ mantido incrementalmente em ponto fixo (DEC-032). Muda só desempates exatos em A2; LFR com n = 4.000 cai de 423 s para 1,2 s.
- `tvk` esparso, heaps com o mesmo desempate e índice de membros dinâmico (DEC-033). Partições idênticas.
- Opção `--cand-vizinhos` (M6, DEC-034): Etapas 2 e 5 testam só as comunidades dos vizinhos. Default inalterado. +0,020 de AMI médio nos grafos reais grandes.
- `scripts/tcc.py run --optim-args=…` e `scripts/run_sota_baselines.py --grafos/--csv/--sem-tex/--sim-baselines=…`.
- Primeira rodada nos grafos reais grandes (DEC-031) contra os SOTA: `experiments/sota_reais_grandes.csv`. Investigação da fragmentação em `docs/investigacoes.md` (INV-001).

## [Não commitado] — `tvk` agregado por vértice (2026-11-03)

- `delta_triangles_at_vertex` agrega a atualização de `tvk` de todos os triângulos internos de v: O(d_v + Σ_a d_a) em vez de O(t_v·Δ) (DEC-030). Partições idênticas; S2 1,5–2,2× mais rápido nos grafos grandes. Detalhes em [docs/desempenho.md](docs/desempenho.md).

## [Não commitado] — otimizações das estatísticas incrementais (2026-11-02)

Sem mudança de resultados (partições idênticas em todas as rodadas de verificação). Detalhes e ganhos em [docs/desempenho.md](docs/desempenho.md).

- S2 passa a ser a integridade principal; o custo de S1 (BFS) não será otimizado (DEC-028).
- G2: `tvk` atualizado por soma direta nos vizinhos, sem `qsort` por triângulo (DEC-029).
- G3: `cross_triangle_cut_edges` só é mantido em I3 (global na 1.ª fusão de cada chamada da Etapa 4, delta local nas seguintes) (DEC-029).
- G4: sem rebuild completo após a Etapa 4; `graph_stats_compact_labels` reindexa as estatísticas (DEC-029).
- `make asan`: `graph_stats_assert_matches_rebuild` compara todos os campos por igualdade exata.
- Ganho em S2: 4,2–8,2× em Email-Eu-core e 11,5–20,9× em Polblogs.

## [Não commitado] — scripts de teste unificados (2026-10-26)

- Novo `scripts/tcc.py` (`run`, `compare`, `list`, `resumo`): rodadas em `results/<rodada>/<P?A?I?S?>/<grafo>/` com `manifest.json` e `summary.csv` (DEC-024, DEC-025).
- Removidos (arquivados em `results/legado_arquivo/`): `run_optim_plots.sh`, `run_tests_matrix.sh`, `run_matrix_rerun_compare.sh`, `scripts/run_matrix_s2.sh`, `scripts/snapshot_matrix_metrics.py`, `scripts/compare_matrix_snapshots.py`, `scripts/regression_check.sh`.
- Pastas `Tests*` migradas para rodadas `legado_*`; `Tests/<grafo>/` passa a conter só dados (DEC-026).
- SOTA: `run_sota_baselines.py`, `generate_comparacao_sota_md.py`, `ensure_sota_extras.sh` e `run_sota_compare.sh` leem o nosso método de uma rodada (`--rodada`, default `legado_fast_S1`) (DEC-027).

## [Não commitado] — organização do repositório (2026-10-26)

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

## [Não commitado] — trabalho anterior a 2026-10-26

Presente na árvore de trabalho no início da organização, sem commit:
- Variantes de integridade **S1/S2** (`--S1|--S2`) e de partição inicial **P1/P2** (`--P1|--P2`).
- Estatísticas incrementais (`graph_stats_move_vertex*`, `graph_stats_merge_communities`) e workspace de buffers.
- Etapa 4 em varredura sequencial (comunidades menor → maior, várias fusões por chamada).
- Scripts de matriz, baselines SOTA e relatórios (`run_tests_matrix.sh`, `run_sota_compare.sh`, `scripts/`).

## 2026-08-30 — `516a24b`, `b2b79e4`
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
