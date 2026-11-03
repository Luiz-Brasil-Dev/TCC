# Registro de desempenho

Histórico das otimizações de desempenho do particionador: o que mudou, quanto ganhou e como se verificou que os resultados não mudaram. As decisões ficam em [decisoes.md](decisoes.md); a análise de complexidade do estado atual fica no artefato "Complexidade do Particionador Twins".

Regra para toda entrada: a otimização só é aceita se as partições continuarem **idênticas byte a byte** (DEC-015) e a ordem das operações de ponto flutuante for preservada (DEC-018).

---

## 2026-11-02 — G2, G3, G4 (DEC-029)

Contexto: S2 passou a ser a integridade principal (DEC-028). O BFS de S1 (gargalo G1) ficou fora de escopo.

### Mudanças

| ID | Onde | Antes | Depois |
|----|------|-------|--------|
| G2 | `bump_tvk_for_internal_triangle_signed` (`graph_stats.c`) | Para cada triângulo interno: concatena N(a)∪N(b)∪N(c), aplica `qsort`, remove duplicatas e faz 3 buscas binárias por elemento. O(Δ log Δ) por triângulo | Soma ±1 em cada vértice do triângulo e em cada vizinho dele (\|T ∩ N[x]\| = Σ_{a∈T}[x ∈ N[a]]). O(d_a + d_b + d_c). Buffer `tri_work` removido |
| G3 | `graph_stats_merge_communities` | Recontagem global de `cross_triangle_cut_edges` a cada fusão, nas três variantes I: O(Σd² log Δ + m + K²) | I1/I2: sem recontagem (o campo não é lido). I3: recontagem global só na 1.ª fusão de cada chamada da Etapa 4; delta local nas seguintes |
| G4 | Fim da Etapa 4 (`partitioner.c`) | Rebuild completo das estatísticas (`compute_graph_stats_from_graph`) após cada chamada com fusões | `graph_stats_compact_labels`: reindexa os campos pelo mapa da compactação, O(nK + K²), e recalcula E_k só das comunidades absorventes (S1) |

Efeito na complexidade: C_tri(v) passou de O(d_v² log Δ + t_v·Δ log Δ) para O(d_v² log Δ + t_v·Δ). O rebuild C_G agora roda uma única vez (no início). O custo fixo por fusão deixou de ser global.

### Verificação de resultados

| Verificação | Execuções | Resultado |
|-------------|-----------|-----------|
| `tcc.py compare antes_g234_rapido depois_g234_rapido` (grupo `rapido`, 36 variantes) | 576 | 576 idênticas |
| `tcc.py compare antes_g234_todos depois_g234_todos` (43 grafos, exceto Email-Eu-core e Polblogs, 36 variantes) | 1.548 | 1.548 idênticas |
| `antes_g234_grandes` × `depois_g234_grandes` (Email-Eu-core e Polblogs, P1, A1–A3 × I1–I3 × S1/S2) | 36 | 36 idênticas |
| Build `make asan` + `GRAPH_STATS_SELF_CHECK=1`: `graph_stats_assert_matches_rebuild` compara **todos** os campos de `GraphStats` (incluindo `tvk` e E_k) por igualdade exata com um rebuild, após cada fusão e após cada compactação. 20 grafos × 36 variantes | 720 | 0 falhas, 0 partições diferentes |

Linha de base: commit `7816bb4` (branch `otimizacoes-estatisticas`).

### Ganhos medidos

Tempo de parede em segundos, P1, modo fast. As duas rodadas usaram `-j 4`; parte da rodada "antes" dividiu a máquina com a verificação ASan, então os ganhos são aproximados.

**S2 (principal)**

| Variante | Email-Eu-core antes | depois | ganho | Polblogs antes | depois | ganho |
|----------|------:|------:|------:|------:|------:|------:|
| P1A1I1S2 | 179,5 | 34,1 | 5,3× | 200,7 | 13,1 | 15,4× |
| P1A1I2S2 | 296,2 | 36,0 | 8,2× | 308,2 | 14,8 | 20,9× |
| P1A1I3S2 | 229,6 | 43,1 | 5,3× | 308,2 | 15,7 | 19,6× |
| P1A2I1S2 | 257,0 | 43,8 | 5,9× | 190,5 | 14,0 | 13,6× |
| P1A2I2S2 | 255,4 | 44,7 | 5,7× | 266,4 | 15,1 | 17,6× |
| P1A2I3S2 | 257,5 | 55,2 | 4,7× | 209,8 | 16,9 | 12,4× |
| P1A3I1S2 | 150,1 | 35,8 | 4,2× | 160,1 | 13,9 | 11,5× |
| P1A3I2S2 | 202,2 | 36,7 | 5,5× | 238,9 | 15,6 | 15,3× |
| P1A3I3S2 | 201,5 | 48,3 | 4,2× | 215,2 | 17,3 | 12,5× |

**S1 (referência; G1 não foi tratado)**

| Variante | Email-Eu-core antes | depois | ganho | Polblogs antes | depois | ganho |
|----------|------:|------:|------:|------:|------:|------:|
| P1A1I1S1 | 582,1 | 285,9 | 2,0× | 682,5 | 301,0 | 2,3× |
| P1A1I2S1 | 595,3 | 285,4 | 2,1× | 765,6 | 325,1 | 2,4× |
| P1A1I3S1 | 598,0 | 282,9 | 2,1× | 781,9 | 328,3 | 2,4× |
| P1A2I1S1 | 865,3 | 433,7 | 2,0× | 1.081,4 | 476,0 | 2,3× |
| P1A2I2S1 | 799,3 | 442,9 | 1,8× | 897,2 | 449,6 | 2,0× |
| P1A2I3S1 | 933,6 | 570,7 | 1,6× | 857,6 | 456,0 | 1,9× |
| P1A3I1S1 | 560,0 | 321,7 | 1,7× | 578,7 | 301,5 | 1,9× |
| P1A3I2S1 | 522,2 | 334,6 | 1,6× | 540,8 | 339,3 | 1,6× |
| P1A3I3S1 | 391,4 | 328,4 | 1,2× | 426,3 | 326,1 | 1,3× |

Nos demais grafos, todas as execuções já levavam menos de 20 s. Depois das mudanças, S1 leva de 6,6 a 34 vezes o tempo de S2 na mesma combinação.

### Observações

- Email-Eu-core continua de 2,5 a 3× mais lento que Polblogs em S2, embora os dois grafos tenham n, m, Δ e T parecidos. A hipótese é a trajetória (mais trials e fusões), mas isso não foi medido. É o primeiro alvo de profiling.
- Encontrado durante o trabalho: em I3, o 1.º teste de cada chamada da Etapa 4 lê `cross_triangle_cut_edges` desatualizado. O comportamento foi preservado e está registrado como Pendência 7 em [decisoes.md](decisoes.md).

---

## 2026-11-03 — `tvk` agregado por vértice (DEC-030)

### Mudança

| Onde | Antes | Depois |
|------|-------|--------|
| `delta_triangles_at_vertex` (`graph_stats.c`) | Para cada triângulo interno {v,a,b}: soma ±1 em T ∪ N(T). O(t_v·Δ) por move | Conta t e c_a no laço de pares e aplica `tvk[x] += sign·(t·[x ∈ N[v]] + Σ_a c_a·[x ∈ N[a]])`. O(d_v + Σ_{a: c_a>0} d_a) por move |

C_tri(v) passou de O(d_v² log Δ + t_v·Δ) para O(d_v² log Δ + d_v + Σ_{a ∈ N_int(v)} d_a).

### Verificação de resultados

| Verificação | Execuções | Resultado |
|-------------|-----------|-----------|
| `tcc.py compare antes_g234_rapido depois_g1tvk_rapido` | 576 | 576 idênticas |
| `tcc.py compare antes_g234_todos depois_g1tvk_todos` | 1.548 | 1.548 idênticas |
| `tcc.py compare antes_g234_grandes depois_g1tvk_grandes` (Email-Eu-core, Polblogs, P1, S2) | 18 | 18 idênticas |
| Build `make asan` + `GRAPH_STATS_SELF_CHECK=1`, comparação exata contra rebuild, 20 grafos × 36 variantes | 720 | 0 falhas, 0 partições diferentes |

S1 nos grafos grandes não foi rodada de novo (fora de escopo, DEC-028). S1 está coberta pelas rodadas `rapido` e `todos`.

### Ganhos medidos (S2)

Tempo de parede em segundos, P1, modo fast, `-j 4`. "DEC-029" é a rodada `depois_g234_grandes`; "total" compara com a linha de base `antes_g234_grandes`.

| Variante | Email DEC-029 | DEC-030 | ganho | total | Polblogs DEC-029 | DEC-030 | ganho | total |
|----------|------:|------:|------:|------:|------:|------:|------:|------:|
| P1A1I1S2 | 34,1 | 20,9 | 1,6× | 8,6× | 13,1 | 8,1 | 1,6× | 24,6× |
| P1A1I2S2 | 36,0 | 23,1 | 1,6× | 12,8× | 14,8 | 9,0 | 1,6× | 34,1× |
| P1A1I3S2 | 43,1 | 26,6 | 1,6× | 8,6× | 15,7 | 9,6 | 1,6× | 32,3× |
| P1A2I1S2 | 43,8 | 28,3 | 1,6× | 9,1× | 14,0 | 9,6 | 1,5× | 19,8× |
| P1A2I2S2 | 44,7 | 27,1 | 1,6× | 9,4× | 15,1 | 9,3 | 1,6× | 28,7× |
| P1A2I3S2 | 55,2 | 30,9 | 1,8× | 8,3× | 16,9 | 9,7 | 1,7× | 21,6× |
| P1A3I1S2 | 35,8 | 22,9 | 1,6× | 6,6× | 13,9 | 9,4 | 1,5× | 17,1× |
| P1A3I2S2 | 36,7 | 22,4 | 1,6× | 9,0× | 15,6 | 10,7 | 1,5× | 22,3× |
| P1A3I3S2 | 48,3 | 21,9 | 2,2× | 9,2× | 17,3 | 8,2 | 2,1× | 26,2× |

### Perfil após a mudança

gprof (`-O2 -pg`, P1A1I1S2, execução única), fração do tempo próprio:

| Função | Polblogs | Email-Eu-core | O que é |
|--------|------:|------:|---------|
| `sorted_contains` | 61% | 60% | busca binária do laço de pares de vizinhos em `delta_triangles_at_vertex` (d_v² log Δ) |
| `community_integrity_k` | 18% | 17% | cálculo de σ·τ em `objective.c` (o gprof atribui a este símbolo código inlined de τ) |
| `delta_triangles_at_vertex` | 17% | 19% | laço de pares e aplicação agregada de `tvk` |
| `apply_cross_triangle_delta` | 3% | 3% | triângulos cruzados |

---

## 2026-11-03 — curva de escala em LFR (medição, sem mudança de código)

LFR do networkx (`tau1=3, tau2=1.5, mu=0.1, average_degree=10, max_degree=50, min_community=20, max_community=100, seed=42`), commit `427d397`, execuções sequenciais.

| n | m | P1A3I3S2 | P1A2I3S2 | P1A3I2S2 | AMI |
|--:|--:|--:|--:|--:|--:|
| 1.000 | 5.376 | 1,9 s | 1,6 s | 1,9 s | 0,97–0,98 |
| 2.000 | 10.804 | 21,7 s | 17,4 s | 21,1 s | 0,99 |
| 4.000 | 20.610 | 423 s | 288 s | 450 s | 0,985–0,989 |

Crescimento ≈ n⁴. Perfil (gprof, n = 2.000): ~99% em `objective_metrics` → `attractivity` (τ em O(n·K) por trial, com K crescendo com n). Em escala, o gargalo 2 (termos O(n·K)) passa a dominar. Plano em [plano_escala.md](plano_escala.md).

---

## Gargalos em aberto

Identificados na análise de 2026-11-02 e ainda não tratados:

| ID | Descrição | Prioridade (S2) |
|----|-----------|-----------------|
| — | Laço de pares de vizinhos com busca binária em `delta_triangles_at_vertex`: O(d_v² log Δ), ~60% do tempo em S2 (perfil de 2026-11-03). Ideia: marcar N(v) num vetor de carimbos e percorrer adj[a] para cada a ∈ N(v), O(Σ_{a∈N(v)} d_a) | Alta |
| G5 | Termos O(n·K): τ percorre n vértices por comunidade; índice de membros da Etapa 3 com K listas de capacidade n; `calloc(K)` por candidato | ~18% nos grafos atuais; **~99% em escala** (LFR n ≥ 2.000) e dominante em P2. Bloqueia testes com dezenas de milhares de vértices |
| G6 | Seleções por varredura linear: argmax da gulosa, escolha de fronteira nas Etapas 2/5, inserção ordenada na fila da Etapa 3 | Baixa |
| G7 | Guardas de 4n varreduras × 512 voltas (só pior caso) | Diagnóstico |
| G1 | BFS de E_k em S1 | Fora de escopo (DEC-028) |
