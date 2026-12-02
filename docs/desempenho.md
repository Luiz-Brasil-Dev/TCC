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

Linha de base: commit `821e411` (branch `otimizacoes-estatisticas`).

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

LFR do networkx (`tau1=3, tau2=1.5, mu=0.1, average_degree=10, max_degree=50, min_community=20, max_community=100, seed=42`), commit `cae85e8`, execuções sequenciais.

| n | m | P1A3I3S2 | P1A2I3S2 | P1A3I2S2 | AMI |
|--:|--:|--:|--:|--:|--:|
| 1.000 | 5.376 | 1,9 s | 1,6 s | 1,9 s | 0,97–0,98 |
| 2.000 | 10.804 | 21,7 s | 17,4 s | 21,1 s | 0,99 |
| 4.000 | 20.610 | 423 s | 288 s | 450 s | 0,985–0,989 |

Crescimento ≈ n⁴. Perfil (gprof, n = 2.000): ~99% em `objective_metrics` → `attractivity` (τ em O(n·K) por trial, com K crescendo com n). Em escala, o gargalo 2 (termos O(n·K)) passa a dominar. Plano em [plano_escala.md](plano_escala.md).

---

## 2026-11-03 — τ incremental em ponto fixo (DEC-032)

### Mudança

| Onde | Antes | Depois |
|------|-------|--------|
| `objective_metrics` → `attractivity` (`objective.c`) | τ recalculado inteiro a cada trial: percorre n vértices para cada uma das K comunidades, η em O(K). O(n·K) por trial | τ = `eta_total`·2⁻⁴⁰ / n, O(1). `eta_fixed[v]` (η em ponto fixo, inteiro de 64 bits) é mantido por vértice |
| `graph_stats_move_vertex_structural` (`graph_stats.c`) | — | Os deltas de triângulos marcam os vértices cuja linha de `tvk` mudou; ao fim do move, só esses (mais v) têm η recalculado, em O(K) cada |
| `graph_stats_compact_labels` | — | Recalcula todos os η uma vez (A2 depende de K) |

σ não mudou (laço O(K) por avaliação, bit a bit igual).

### Verificação de resultados

| Verificação | Execuções | Resultado |
|-------------|-----------|-----------|
| `make asan` + `GRAPH_STATS_SELF_CHECK=1`, `eta_fixed`/`eta_total` comparados por igualdade exata com o rebuild | 720 | 0 falhas |
| `tcc.py compare depois_g1tvk_rapido depois_tauinc_rapido` | 576 | 549 idênticas, 27 diferentes (todas A2) |
| `tcc.py compare depois_g1tvk_todos depois_tauinc_base43` | 1.548 | 1.503 idênticas, 45 diferentes (todas A2: 43 em P2, 2 em P1) |
| `tcc.py compare depois_g1tvk_grandes depois_tauinc_grandes` (P1, S2) | 18 | 18 idênticas |
| Curva LFR, n = 1.000 a 4.000, três variantes escolhidas | 9 | 9 idênticas |

As diferenças são empates exatos que a soma antiga em `double` desempatava por arredondamento. Um binário de controle, com o código novo e o τ antigo, reproduz as partições antigas. Detalhes em DEC-032. As variantes escolhidas (P1A3I3S2, P1A2I3S2, P1A3I2S2) não mudaram em nenhum grafo.

### Ganhos medidos

**Grafos reais (P1, S2, `-j 4`):** 1,0–1,4× (Email-Eu-core 17,8–29,3 s; Polblogs 6,7–9,9 s). O ganho é pequeno porque ali K ≤ 30 e o laço de pares de vizinhos dominava.

**Curva de escala** (LFR do networkx: τ₁ = 3, τ₂ = 1,5, μ = 0,1, grau médio 10, grau máximo 50, comunidades de 20 a 100, semente 42; execuções sequenciais; memória = pico de RSS):

| n | m | K (GT) | P1A3I3S2 antes | P1A3I3S2 agora | P1A2I3S2 agora | P1A3I2S2 agora | Memória | AMI |
|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| 1.000 | 5.376 | 22 | 1,9 s | 0,13 s | 0,11 s | 0,13 s | 3 MB | 0,97–0,98 |
| 2.000 | 10.804 | 50 | 21,7 s | 0,34 s | 0,29 s | 0,32 s | 5 MB | 0,99 |
| 4.000 | 20.610 | 94 | 423 s | 1,21 s | 0,82 s | 1,18 s | 13 MB | 0,985–0,989 |
| 8.000 | 41.257 | 172 | — | 5,2 s | 4,0 s | 5,0 s | 42 MB | 0,986–0,992 |
| 16.000 | 83.800 | 369 | — | 22,3 s | 16,2 s | 21,7 s | 146 MB | 0,984–0,993 |
| 32.000 | 166.895 | 742 | — | 124 s | 89 s | 123 s | 503 MB | 0,986–0,994 |
| 64.000 | 335.049 | 1.433 | — | 757 s | 569 s | 742 s | 1,9 GB | 0,987–0,993 |

Com n = 4.000, o ganho é de ~350×. O crescimento passou de ≈ n⁴ para ~4–6× por duplicação de n (pouco acima de n²). A memória também cresce ≈ n², por causa de `tvk` (n·K doubles): 1,9 GB com n = 64.000, o que torna M1 (`tvk` esparso) necessário antes de n ≈ 10⁵.

### Perfil após a mudança

gprof, LFR n = 8.000, P1A3I3S2:

| Função | Fração | O que é |
|--------|------:|---------|
| `objective_engagement` | 64% | recálculo de η dos vértices afetados: varre as K colunas de `tvk[x][·]` para achar t_max (A1/A3) ou contar t_i ≥ t_k (A2) |
| `community_integrity_k` + `attractivity` | ~18% | σ: laço sobre as K comunidades a cada avaliação (o gprof divide o código inlined entre os dois símbolos) |
| `sorted_contains` + `delta_triangles_at_vertex` | ~11% | laço de pares de vizinhos e aplicação de `tvk` |

---

## 2026-11-03 — `tvk` esparso, heaps e índice dinâmico (M1–M3, DEC-033) e candidatas restritas (M6, DEC-034)

### Mudanças

| ID | Onde | Antes | Depois |
|----|------|-------|--------|
| M1 | `GraphStats.tvk`, `objective_engagement` | `tvk` denso n·K; η varre as K colunas | Linha esparsa por vértice (só t ≠ 0); η em O(nnz) |
| M2 | Etapa 1, Etapas 2/5, Etapa 3 | argmax e fronteira por varredura O(n); fecho com `memset` + varredura de n; fila com inserção ordenada | Heaps com remoção preguiçosa e o mesmo desempate; fecho como lista ordenada |
| M3 | Índice de membros da Etapa 3 | K listas de capacidade n por chamada; `calloc(K)` por candidato | Listas de capacidade dinâmica (O(n + K)); vetor de carimbos |
| M6 | Etapas 2 e 5, com `--cand-vizinhos` | Todas as K comunidades por vértice | Só as comunidades dos vizinhos rotulados (todas se não houver). Opcional; muda resultados |

### Verificação de resultados

| Verificação | Execuções | Resultado |
|-------------|-----------|-----------|
| M1 sozinho: `compare depois_tauinc_rapido chk_m1_rapido` | 576 | 576 idênticas |
| M1–M3: `compare depois_tauinc_rapido depois_m123_rapido` | 576 | 576 idênticas |
| M1–M3: `compare depois_tauinc_base43 depois_m123_base43` | 1.548 | 1.548 idênticas |
| M1–M3: `compare depois_tauinc_grandes depois_m123_grandes` | 18 | 18 idênticas |
| M1–M3: `make asan` + `GRAPH_STATS_SELF_CHECK=1`, comparação exata (inclusive das linhas esparsas) | 720 | 0 falhas, 0 diferenças |
| Binário com M6, sem a flag: `compare depois_m123_rapido chk_m6off_rapido` | 576 | 576 idênticas |
| M6 ligado: `make asan` + `GRAPH_STATS_SELF_CHECK=1` | 720 | 0 falhas |

Efeito do M6 na qualidade em [decisoes.md › DEC-034](decisoes.md#dec-034).

### Tempos medidos

**Email-Eu-core / Polblogs** (P1, S2, `-j 4`; DEC-032 → M1–M3 → M1–M3 + M6), em segundos:

| Variante | Email-Eu-core | Polblogs |
|----------|--------------:|---------:|
| P1A3I3S2 | 22,2 → 23,6 → 21,4 | 8,5 → 9,1 → 8,4 |
| P1A2I3S2 | 29,3 → 28,7 → 26,3 | 8,7 → 9,0 → 8,7 |
| P1A3I2S2 | 22,4 → 21,7 → 20,1 | 9,9 → 10,0 → 9,1 |

Com K pequeno, M1–M3 não mudam o tempo (o laço de pares de vizinhos domina), e M6 ganha 3–10%.

**Grafos reais grandes** (rodadas `reais_grandes_m123` / `reais_grandes_m6`, `-j 3`), em segundos, sem M6 / com M6:

| Grafo | n | m | P1A3I3S2 | P1A2I3S2 | P1A3I2S2 |
|-------|--:|--:|--:|--:|--:|
| Cora | 2.485 | 5.069 | 0,1 / 0,1 | 0,1 / 0,1 | 0,1 / 0,1 |
| LastFMAsia | 7.624 | 27.806 | 3,3 / 2,6 | 2,7 / 2,1 | 3,2 / 2,9 |
| PubMed | 19.717 | 44.324 | 4,3 / 2,2 | 4,1 / 2,5 | 6,3 / 3,5 |
| CoauthorCS | 18.333 | 81.894 | 33,5 / 19,2 | 31,0 / 13,6 | 34,7 / 22,8 |
| AmazonPhoto | 7.487 | 119.043 | 192 / 231 | 220 / 179 | 186 / 219 |
| CoauthorPhysics | 34.493 | 247.962 | 366 / 339 | 215 / 154 | 227 / 166 |
| AmazonComputers | 13.381 | 245.778 | 2.103 / 1.937 | 2.326 / 1.700 | 1.839 / 1.501 |
| OgbnArxiv | 169.343 | 1.157.799 | não terminou (> 4,5 h) | não terminou | não terminou |

Referência: antes de DEC-032, LastFMAsia passava de 10 min (P1A1I1S1). Os baselines SOTA levam de 0,1 a 12 s nesses grafos (Leiden 5,6 s em AmazonComputers), com exceção de GreedyModularity (110 s em AmazonPhoto).

O tempo agora acompanha a **densidade**, não n: PubMed (n = 19.717, grau médio 4,5) roda em 2–6 s, e AmazonComputers (n = 13.381, grau médio 37) em 1.500–2.300 s. Isso aponta para o laço de pares de vizinhos, O(d_v² log Δ) por move (M4), como próximo gargalo. Ainda não foi perfilado.

A curva de escala em LFR com M1–M3 e M6 foi agendada para a madrugada de 2026-11-03, mas não rodou: a máquina reiniciou e apagou o `/tmp` (scripts e LFR gerados). Os números de LFR acima (DEC-032) continuam válidos para comparação.

---

## 2026-11-03 — perfil com S3, I4 e M6 (medição, sem mudança de código)

gprof de P1A3I4S3 em AmazonPhoto (n = 7.487, d̄ = 31,8; 110 s, pico de RSS 17 MB), binário `-pg` separado:

| Função | Tempo | Observação |
|--------|------:|------------|
| `sorted_contains` | 64% | 3,2·10⁹ buscas binárias de a–b para os pares de vizinhos |
| `delta_triangles_at_vertex` | 18% | O laço de pares de vizinhos |
| `tvk_row_add` | 8,6% | Busca linear na linha esparsa |
| `objective_engagement` | 4,4% | η dos afetados |
| `community_integrity_k` | 0,2% | σ em O(K): deixou de importar |

O laço de pares de vizinhos é **82%** do tempo, e o custo por varredura fica em O(Σ_v d_v³ log Δ): o tempo acompanha a densidade (AmazonComputers, d̄ = 36,7: 1.937 s; PubMed, d̄ = 4,5: 4 s). Contra o Leiden (`experiments/sota_reais_grandes.csv`): 0,5–4× nos grafos com d̄ < 8 e 12–345× nos densos.

**M7 (nova, substitui M4):** pré-computar a lista de triângulos de cada vértice uma vez (o grafo é fixo). Cada move passa a percorrer os t_v triângulos de v, sem busca binária: O(t_v) em vez de O(d_v² log Δ), com memória de 3T pares. As contagens são inteiras e a ordem não afeta `tvk` nem `eta_total`, então o resultado deve ser idêntico (validar bit a bit).

---

## 2026-11-03 — M7 e agregação do delta de `tvk` (DEC-039)

### Mudanças

| Onde | Antes | Depois |
|------|-------|--------|
| `delta_triangles_at_vertex` | d_v²/2 pares de vizinhos, busca binária por par | Lista de triângulos de v pré-computada (M7): O(t_v), sem busca |
| Delta de `tvk` em A1–A3 | Um `tvk_row_add` por ocorrência de x (N[v] e vizinhanças dos vértices dos triângulos) | Deltas somados por x, um `tvk_row_add` por vértice distinto |
| A3, triângulo "quase contido" | 3 buscas binárias para \|T ∩ N[singleton]\| | Constante 3 (sempre vale 3) |

Verificação bit a bit e ASan em [decisoes.md › DEC-039](decisoes.md#dec-039): todas as partições idênticas.

### Tempos medidos

Grafos reais, P1, S3, `-j 3`, em segundos (antes → depois); rodadas anteriores → `m7_reais`:

| Variante | Cora | LastFMAsia | PubMed | CoauthorCS | AmazonPhoto | CoauthorPhysics | AmazonComputers |
|----------|-----:|-----:|-----:|-----:|-----:|-----:|-----:|
| P1A3I4S3 | 0,1 → 0,1 | 2,2 → 1,1 | 3,8 → 2,3 | 25 → 15 | 117 → 26 | 288 → 125 | 1.937 → 418 |
| P1A3I6S3 | 0,2 → 0,0 | 2,6 → 1,1 | 4,0 → 2,3 | 24 → 15 | 94 → 27 | 255 → 122 | 1.996 → 436 |
| P1A2I4S3 | 0,1 → 0,1 | 2,1 → 1,1 | 4,4 → 2,5 | 14 → 9,1 | 114 → 27 | 190 → 80 | 1.613 → 379 |
| P1A4I4S3 | 0,1 → 0,0 | 2,6 → 0,5 | 4,3 → 1,5 | 12 → 4,7 | 76 → 6,9 | 130 → 36 | 748 → 34 |
| P1A5I4S3 | 0,1 → 0,1 | 2,7 → 0,8 | 5,5 → 3,8 | 15 → 12 | 184 → 13 | 222 → 92 | 1.221 → 81 |
| P1A6I4S3 | 0,1 → 0,0 | 2,1 → 0,5 | 3,6 → 1,4 | 8,0 → 3,9 | 65 → 6,6 | 134 → 35 | 661 → 39 |

A1–A3 ganham 1,5–4,6×; A4–A6 ganham até 22×, porque nelas o delta só toca os vértices dos triângulos de v. Em A1–A3, o delta ainda se propaga a N[v] e às vizinhanças dos vértices dos triângulos internos (o alcance por N[v] da definição), e cada vértice tocado recalcula η: esse conjunto D_v é agora o custo dominante.

Contra o Leiden (5,6 s em AmazonComputers): P1A3I4S3 75×, P1A4I4S3 6×.

### Perfil após a mudança

gprof de P1A3I4S3 em AmazonPhoto (18,8 s no binário `-pg`): `delta_triangles_at_vertex` 25%, `objective_engagement` 25% (η dos vértices tocados), `tvk_row_add` 23% (1,02·10⁹ chamadas, antes 1,52·10⁹), `graph_stats_move_vertex_structural` 6,6%, `sorted_contains` 5,8% (construção da lista e Etapa 1), `update_edges_for_vertex_community` 5,3%.

---

## Etapa 6 opcional (`--refino`, DEC-040) — custo medido (2026-11-04)

Grafos reais, P1, S3, `-j 3`, em segundos (sem → com `--refino`; `m7_reais` → `r1_reais`):

| Variante | Cora | LastFMAsia | PubMed | CoauthorCS | AmazonPhoto | CoauthorPhysics | AmazonComputers |
|----------|-----:|-----:|-----:|-----:|-----:|-----:|-----:|
| P1A3I4S3 | 0,1 → 0,2 | 1,1 → 5,0 | 2,3 → 13 | 15 → 51 | 26 → 51 | 125 → 286 | 418 → 867 |
| P1A3I6S3 | 0,0 → 0,2 | 1,1 → 3,8 | 2,3 → 9,9 | 15 → 28 | 27 → 44 | 122 → 312 | 436 → 775 |
| P1A4I4S3 | 0,0 → 0,1 | 0,5 → 1,9 | 1,5 → 3,4 | 4,7 → 10 | 6,9 → 18 | 36 → 62 | 34 → 79 |

Cerca de 2× no total (P1A3I4S3: 588 → 1.273 s nos 7 grafos). Cada teste move o bloco inteiro e desfaz, pelos moves incrementais; o custo cresce com o número de testes (CoauthorCS: ~14 mil; AmazonComputers: ~7 mil). A rodada `r1_reais` dividiu a máquina com outros processos no início, então os tempos dos grafos pequenos são aproximados. Possível redução, se a etapa for adotada: avaliar o ganho de um bloco por delta agregado (só arestas e triângulos de fronteira) em vez de mover vértice a vértice.

## Melhorias possíveis

> **Situação em 2026-11-03:** M1, M2, M3 e M7 feitos (DEC-033, DEC-039, exatos); M6 feito e default (DEC-034, DEC-036). Em A1–A3 o custo dominante passou a ser a propagação do delta de `tvk` pelo alcance N[v] (D_v vértices tocados e η recalculado em cada um); é inerente à definição, e A4–A6 não o têm. M5 (σ incremental) só importa com K grande.

Atualizado em 2026-11-03, depois de DEC-032. O que ainda faz o custo crescer acima de n²: (a) cada recálculo de η custa O(K); (b) σ custa O(K) por avaliação; (c) nas Etapas 2 e 5, cada órfão testa todas as K comunidades, um total de |O|·K ∝ n² trials; (d) varreduras lineares O(n) por órfão e por semente; (e) estruturas n·K (`tvk`, índice de membros da Etapa 3).

### A. Sem mudança de resultado (validação bit a bit, DEC-015)

| ID | Melhoria | Efeito esperado |
|----|----------|-----------------|
| M1 | **`tvk` esparso**: por vértice, só as comunidades com t > 0 (em geral poucas: as que tocam N²(v)). η passa a custar O(nnz) em vez de O(K); em A2, se t_k = 0 então n_ge = K, senão basta contar entre os não nulos. Os valores são os mesmos inteiros, então o resultado é idêntico | Remove o fator K de (a), hoje 64% do tempo. Memória de n·K para Σ nnz (hoje 503 MB com n = 32.000) |
| M2 | **Bucket queue / heap** com o mesmo desempate para o argmax da gulosa (Etapa 1) e para a fronteira das Etapas 2 e 5; heap mínimo na fila da Etapa 3 | Remove (d): O(K₀·n) e O(\|O\|·n) viram O(n log n) |
| M3 | **Índice de membros em CSR** e `seen` com carimbo de geração na Etapa 3 | Remove a parte de (e) que é realocada a cada chamada da Etapa 3, O(n·K) |
| M4 | Laço de pares de vizinhos sem busca binária: marcar N(v) num vetor de carimbos e percorrer adj[a] para cada a ∈ N(v), O(Σ_{a∈N(v)} d_a) | Domina com K pequeno (~60% em Email-Eu-core/Polblogs); volta a importar depois de M1 |

Com M1–M3, o custo de cada trial deixa de depender de K, mas ainda sobram |O|·K trials nas Etapas 2 e 5. Estimativa para n = 50.000 (|O| ≈ 30%, K ≈ 2,5%): ~2·10⁷ trials baratos, viável.

### B. Pode mudar desempates exatos (como DEC-032)

| ID | Melhoria | Efeito esperado |
|----|----------|-----------------|
| M5 | **σ incremental em ponto fixo**: manter Σ_k n_k·σ_k (em S2, n_k·σ_k = 2m_k/(n_k−1)) como soma de inteiros, atualizada só nas comunidades de origem e destino | Remove (b), ~18% do tempo. Exige DEC e rodada; espera-se o mesmo padrão de DEC-032 (diferenças só em empates exatos) |

### C. Mudança de método (DEC própria, atrás de flag, sem mudar o default)

| ID | Melhoria | Efeito esperado |
|----|----------|-----------------|
| M6 | **Etapas 2 e 5 testam só as comunidades dos vizinhos** (como a Etapa 3), com volta a testar todas quando o vértice não tem vizinho rotulado | Remove (c): os trials caem de \|O\|·K para Σ d_v, e o custo total fica perto de O(m·d̄) por varredura, abaixo de n² |

Medição de risco para M6 (2026-11-03, código com DEC-032; binário instrumentado em scratch): quantas escolhas das Etapas 2 e 5 caem numa comunidade que **não** é de nenhum vizinho do vértice, por variante (P1A3I3S2 / P1A2I3S2 / P1A3I2S2):

| Grafo | Escolhas | Fora dos vizinhos | Sem vizinho rotulado |
|-------|------:|------:|------:|
| Karate, Football, Dolphins, Polbooks, LFR2, LFR4, Celegans | 5–205 | 0 / 0 / 0 | 0 |
| LFR1 | 44 | 1 / 1 / 1 | 0 |
| LFR3 | 74 | 0 / 0 / 2 | 0 |
| Email-Eu-core | 321 | 23 / 41 / 5 (2–13%) | 0 |
| Polblogs | 516 | 7 / 7 / 4 (~1%) | 1 |
| LFR n = 4.000 | 1.105 | 0 / 0 / 0 | 0 |
| LFR n = 8.000 | 2.266 | 1 / 1 / 1 | 0 |

Na maioria dos grafos, M6 não mudaria nenhuma escolha. Onde muda, a escolha fora dos vizinhos é provavelmente um artefato de S2: um vértice sem arestas numa comunidade reduz n_k·σ_k em exatamente σ_k (a densidade dela), então a "melhor" comunidade não adjacente tende a ser simplesmente a mais esparsa. M6 pode até melhorar o AMI em Email-Eu-core, mas isso precisa de rodada de comparação.

### Ordem sugerida

1. M1 + M2 + M3 (exatos), validados bit a bit.
2. Repetir a curva de escala até n = 64.000 (tempo e memória).
3. M6 atrás de uma flag nova, com rodada de AMI em todos os grafos com GT.
4. M5 se σ ainda aparecer no perfil.

### Fora de escopo

| ID | Descrição | Situação |
|----|-----------|----------|
| G1 | BFS de E_k em S1 | DEC-028 |
| G7 | Guardas de 4n varreduras × 512 voltas | Só diagnóstico |

## 2026-12-02 — OgbnArxiv com a configuração da monografia

Rodada `arxiv_final` (commit `ae0756c`, `-j 2`, timeout 57.600 s): P1A3I6S3 e P1A3I4S3, ambas com `--refino`, **estouraram as 16 h** sem gravar partição. Referência anterior: P1A3I4S3 sem `--refino` terminou em 6.839 s (AMI 0,362; `p2_arxiv`, binário anterior à DEC-045); Leiden 25 s, Infomap 41 s, Louvain 98 s. A Etapa 6 (refino; Etapa 5 na monografia) é, portanto, o que torna o método inviável nessa escala; falta perfilar onde ela gasta o tempo (provável: muitas comunidades × divisões testadas por passagem). Variante econômica (P1A3I6S3 sem `--refino`, rodada `arxiv_eco`, commit `c9d2507`, `-j 1`): **13.249 s (3 h 41 min)**, K = 1.283, Q = 0,6535, Ω = 0,6174, AMI 0,364, NMI 0,379, ARI 0,307 (Leiden: 0,397/0,399/0,246, K = 133).
