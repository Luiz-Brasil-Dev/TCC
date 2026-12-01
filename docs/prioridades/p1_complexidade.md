# Prioridade 1 — Complexidade dos algoritmos da solução

**Pedido da ata:** incorporar ao texto a análise de complexidade de cada algoritmo da solução, individualmente, incluindo o twins e a insularidade.

**Estado do código analisado:** branch `otimizacoes-estatisticas`, com M7 (DEC-039), Etapa 6 (DEC-040) e o modo sem matrizes K×K (DEC-041). Os custos vêm da leitura do código. Os tempos citados são medições das rodadas indicadas.

## 1. Notação

| Símbolo | Significado |
|---|---|
| n, m, d̄ | vértices, arestas e grau médio (2m/n) |
| d_v, Δ | grau de v; grau máximo |
| t_v, T | triângulos que contêm v; total de triângulos do grafo |
| K, K₀ | número de comunidades (atual; logo após a Etapa 1) |
| n_k, m_k, vol_k | tamanho, arestas internas e soma dos graus de C_k |
| κ_v | comunidades distintas entre os vizinhos de v (candidatas de um movimento) |
| nnz_v | entradas não nulas da linha esparsa t_{v,·} (comunidades "vistas" por v) |
| D_v | vértices cuja linha t_{x,·} muda quando v troca de comunidade |
| R | voltas do ciclo das Etapas 3↔4 (limite 512) |

## Complexidade total do particionador (resumo)

> **Versão detalhada** (pipeline completo; derivação nas Seções 2 a 6):
>
> ```
> T(G) = O(m log m + Σ_v d_v² log Δ)                    leitura, triângulos, Etapa 1
>      + O(Σ_v d_v² log Δ + T·Δ + m + K₀²)               construção das estatísticas
>      + Σ_{v órfão ou fora do 2-core} κ_v·(2·C_mov(v) + K)    Etapas 2 e 5
>      + Σ_{r=1..R} [ E3_r + E4_r ]                      ciclo das Etapas 3↔4
>      + E6                                              Etapa 6 (só com --refino)
>
> C_mov(v) = O(t_v + d_v + |D_v|·nnz)                    mover um vértice (ou desfazer)
> E3 = Σ_varreduras Σ_{v na fila} [(2κ_v + 2)·C_mov(v) + κ_v·K]
> E4 = Σ_passagens O(K² + K log K) + Σ_{v movidos} C_mov(v) + O(n + Σ nnz + K²)
> E6 = Σ_passagens Σ_C [ O(Σ_{v∈C} t_v + e(C)) + Σ_S (1 + κ_S)·(2·Σ_{v∈S} C_mov(v) + K) ]
> |D_v| ≤ d_v + Σ_{a∈N(v)} d_a  (A1–A3)        |D_v| ≤ 2·t_v  (A4–A6)
> ```
>
> **Versão aproximada** (κ_v e nnz limitados por uma constante pequena; V = número total de varreduras das Etapas 2, 3, 5 e 6, pequeno na prática):
>
> ```
> A1–A3:  T(G) ≈ O(Σ_v d_v² log Δ) + O(V·(Σ_v d_v² + n·K))
> A4–A6:  T(G) ≈ O(Σ_v d_v² log Δ) + O(V·(T + m + n·K))
> ```
>
> **Em uma frase:** o custo é o número de varreduras vezes Σ_v d_v² (ou o número de triângulos, com A4–A6), mais um termo n·K da soma da integridade σ. Por isso ele cresce com a **densidade** do grafo, e não só com n.
>
> **Pior caso formal** (guardas de 4n varreduras por chamada da Etapa 3 e 512 voltas do ciclo, nunca atingidas nos testes): O(R · n · m · (Δ²·K + K)), polinomial.
>
> **Medido:** em LFR com grau médio 10 (n de 1 mil a 64 mil), o tempo de P1A3I4S3 cresce de 2,3 a 2,8 vezes a cada vez que n dobra (≈ n^1,4); em 64 mil vértices leva 12,5 s, contra 9,7 s do Leiden ([Prioridade 2](p2_escala_ground_truth.md)).

## 2. As duas operações de base

Todas as etapas que usam o twins se reduzem a duas operações sobre uma estrutura incremental (`GraphStats`). Por isso o custo de cada etapa é **número de avaliações × custo de uma avaliação**.

**Mover um vértice, C_mov(v)** (`graph_stats_move_vertex_structural`):

1. Percorre a lista pré-computada dos t_v triângulos de v (M7) e atualiza triângulos internos e cruzados: O(t_v).
2. Atualiza arestas internas, arestas entre comunidades e volumes: O(d_v).
3. Atualiza a intensidade triangular t_{x,k} de cada vértice afetado e recalcula o engajamento η desses vértices, em O(nnz_x) cada: O(|D_v| · nnz).

Desfazer um movimento custa o mesmo. Uma avaliação de candidato (mover, ler o twins, voltar) custa **2·C_mov(v) + C_obj**.

**Ler o twins, C_obj** (`objective_metrics`): σ é somado sobre as K comunidades, em O(K). τ = (Σ_v η_v)/n é mantido como soma inteira em ponto fixo (DEC-032) e sai em O(1).

## 3. Twins = σ · τ

### Integridade σ (por variante)

| Variante | σ_k | Custo por comunidade | Atualização num movimento |
|---|---|---|---|
| S1 | eficiência de Latora–Marchiori do subgrafo induzido | BFS de cada membro: O(n_k (n_k + m_k)) | refaz o BFS das duas comunidades: inviável em escala (fora de escopo) |
| S2 | densidade 2m_k / (n_k(n_k−1)) | O(1) | O(1), a partir de m_k e n_k |
| S3 | 2m_k/vol_k − vol_k/2m | O(1) | O(1), a partir de m_k e vol_k |

Com S2 ou S3, o σ global é uma soma de K termos O(1). É o único termo que ainda depende de K a cada avaliação, e pesa 0,6% do tempo medido (gprof, AmazonPhoto).

### Atratividade τ (por variante)

O custo de τ está em manter t_{v,k} e η quando um vértice se move. Ele depende de **quais vértices enxergam** um triângulo:

| Variante | t_{v,k} conta | D_v (vértices afetados por mover v) | η de um vértice |
|---|---|---|---|
| A1, A2 | triângulos internos de C_k que tocam N[v] | N[v] e as vizinhanças dos vértices dos triângulos internos de v: até d_v + Σ_a d_a | O(nnz) |
| A3 | A1 + triângulos {v, a, b} com a, b ∈ C_k | igual a A1 | O(nnz) |
| A4, A6 | só triângulos que contêm v (o_{v,k}) | só os vértices dos triângulos de v: ≤ 2 t_v | O(nnz) |
| A5 | o_{v,k} com termo regional vol_k/vol(R_k) | ≤ 2 t_v, + O(K) para o volume regional | O(nnz); τ em O(K) por avaliação |

- **A2 e A6** contam K na definição de η (empates com t = 0), então toda compactação de rótulos recalcula η de todos os vértices: O(n + Σ nnz).
- **A1–A3 custam mais que A4–A6 por definição**, não por implementação. O alcance pela vizinhança fechada faz um movimento propagar-se aos vizinhos dos vértices dos triângulos. No AmazonComputers (d̄ = 37), P1A3I4S3 leva 418 s e P1A4I4S3 34 s (rodada `m7_reais`).

### Custo de uma avaliação de twins

| Caso | Custo |
|---|---|
| Do zero (reconstrução completa, uma vez por execução) | O(Σ_v d_v² log Δ + T·Δ + m + K²) para triângulos, arestas e t_{v,k}; S1 soma os BFS |
| Incremental, por candidato testado | 2·[O(t_v + d_v) + O(D_v · nnz)] + O(K) |

## 4. Insularidade (Etapa 4)

A insularidade não é uma função objetivo: é um **filtro de fusão** entre pares de comunidades vizinhas. Cada teste é O(1), porque usa contagens que a estrutura incremental já mantém:

| Variante | Fundir c e j se… | Contagens lidas | Custo do teste |
|---|---|---|---|
| I1 | T_in(c) < T_cross(c, j) | triângulos internos e cruzados | O(1) |
| I2 | E_in(c) ≤ e(c, j) | arestas internas e de corte | O(1) |
| I3 | T_in(c) ≤ arestas de c para vértices em triângulo interno de j | matriz de corte triangular | O(1) + manutenção da matriz |
| I4 | 2m·e(c, j) − vol_c·vol_j > 0 (maior ganho) | arestas de corte e volumes | O(1) |
| I5 | ganho de Σ n_k σ_k (fórmula de S3) > 0 | arestas, volumes, tamanhos | O(1) |
| I6 | I4 e T_cross(c, j) > 0 | I4 + triângulos cruzados | O(1) |

**Manutenção das contagens.** e(c, j) e T_cross(c, j) ficam em matrizes K×K, atualizadas dentro de C_mov(v) em O(d_v + t_v). A matriz da I3 é recontada uma vez por chamada da Etapa 4, em O(Σ d² log Δ + m + K²), e atualizada por delta local nas fusões seguintes (DEC-029).

**Uma chamada da Etapa 4.** Cada passagem ordena as comunidades (O(K log K)) e lê a linha de vizinhas de cada uma (O(K) por comunidade, O(K²) por passagem). Cada fusão move os vértices da menor comunidade (Σ_{v ∈ from} C_mov(v)). No fim há uma compactação de rótulos em O(n + Σ nnz + K²).

## 5. Custo por etapa do pipeline

| Etapa | O que faz | Custo |
|---|---|---|
| 0. Leitura | arestas únicas, adjacências ordenadas, triângulos por vértice e lista de triângulos de cada vértice (M7) | O(m log m + Σ_v d_v² log Δ); memória O(n + m + T) |
| 1. Partição inicial P1 | semente = vértice vivo com mais triângulos (heap); o fecho triangular vira comunidade; contagens atualizadas por delta | O(n log n + Σ_v d_v² log Δ) |
| 1. Partição inicial P2 | cada vértice do 2-core isolado | O(n + m), mas K₀ ≈ n (ver Seção 7) |
| 2-core | remoção iterativa de grau < 2 | O(n + m) |
| Construção das estatísticas | contagens, t_{v,k} e η de todos | O(Σ_v d_v² log Δ + T·Δ + m + K₀²) |
| 2. Órfãos de triângulo | cada órfão testa as comunidades dos vizinhos (M6) | Σ_{v órfão} κ_v · (2·C_mov(v) + K) |
| 3. Refino de bordas | por varredura, cada vértice de borda testa as comunidades vizinhas | Σ_{varreduras} Σ_{v na fila} [(2κ_v + 2)·C_mov(v) + κ_v·K] |
| 4. Fusões por insularidade | Seção 4 | Σ_{passagens} O(K² + K log K) + Σ_{v movidos} C_mov(v) + compactação |
| 6. Refino por twins (opcional) | por comunidade C: fragmentos por fecho triangular dentro de C, aglomeração pelo critério da I4 e testes de mover cada subcomunidade S | por passagem: Σ_C [O(Σ_{v∈C} t_v + e(C)) + Σ_S (1 + κ_S)·(2·Σ_{v∈S} C_mov(v) + K)]; ≤ 32 passagens, cada uma seguida da Etapa 3 |
| 5. Fora do 2-core | como a Etapa 2 | Σ_{v fora} κ_v · (2·C_mov(v) + K) |

O ciclo 3↔4 repete até não haver migração nem fusão (R ≤ 512 voltas; a Etapa 3 tem no máximo 4n varreduras por chamada).

## 6. Complexidade total: derivação e tempos medidos

O resumo está no quadro do início do documento. A forma completa, termo a termo:

```
T(G) = O(m log m + Σ_v d_v² log Δ)                   leitura, triângulos, Etapa 1
     + O(K₀²)                                         estatísticas iniciais
     + Σ_{v ∉ núcleo inicial} κ_v·(2·C_mov(v) + K)    Etapas 2 e 5
     + Σ_{r=1..R} [ E3_r + E4_r ]                     ciclo 3↔4
     + [refino] E6                                    Etapa 6
com C_mov(v) = O(t_v + d_v + |D_v|·nnz)
```

**Da forma detalhada à aproximada.** Uma varredura da Etapa 3 testa Σ_v κ_v ≤ 2m candidatos, e cada teste custa O(t_v + |D_v|·nnz) + O(K). Em A1–A3, somando |D_v| ≤ d_v + Σ_{a∈N(v)} d_a sobre todos os vértices, cada vizinho a é contado d_a vezes, o que dá Σ_v |D_v| = O(Σ_v d_v²). Em A4–A6, Σ_v |D_v| ≤ 2·Σ_v t_v = 6T. O termo O(K) da leitura de σ, somado sobre os n vértices, dá n·K. Com κ_v e nnz limitados, uma varredura custa O(Σ_v d_v² + n·K) em A1–A3 e O(T + m + n·K) em A4–A6. Σ_v d_v² é grande quando há vértices de grau alto. Por isso o tempo acompanha a **densidade**, não o n: PubMed (n = 19.717, d̄ = 4,5) roda em 2,3 s e AmazonComputers (n = 13.381, d̄ = 37) em 418 s com A3.

**Pior caso formal.** Com as guardas de 4n varreduras por chamada da Etapa 3 e 512 voltas do ciclo, o limite é polinomial, da ordem de O(R · n · m · (Δ²·K + K)). É um limite folgado: as guardas não foram atingidas nos grafos testados.

**Tempos medidos** (segundos; P1, S3, 3 execuções em paralelo; rodadas `m7_reais` e `r1_reais`; Leiden de `experiments/sota_reais_grandes.csv`):

| Grafo | n | d̄ | P1A3I4S3 | + Etapa 6 | P1A4I4S3 | Leiden |
|---|--:|--:|--:|--:|--:|--:|
| Cora | 2.485 | 4,1 | 0,1 | 0,2 | 0,0 | 0,17 |
| LastFMAsia | 7.624 | 7,3 | 1,1 | 5,0 | 0,5 | 0,53 |
| PubMed | 19.717 | 4,5 | 2,3 | 13 | 1,5 | 1,4 |
| CoauthorCS | 18.333 | 8,9 | 15 | 51 | 4,7 | 2,0 |
| AmazonPhoto | 7.487 | 31,8 | 26 | 51 | 6,9 | 1,6 |
| CoauthorPhysics | 34.493 | 14,4 | 125 | 286 | 36 | 6,1 |
| AmazonComputers | 13.381 | 36,7 | 418 | 867 | 34 | 5,6 |

A curva de escala em LFR e o OgbnArxiv estão em [p2_escala_ground_truth.md](p2_escala_ground_truth.md).

## 7. Memória

| Estrutura | Tamanho | Observação |
|---|---|---|
| Grafo (adjacências, graus, pares) | O(n + m) | |
| Triângulos de cada vértice (M7) | 3T pares de inteiros | 2–37 MB nos grafos reais |
| t_{v,k} esparso | Σ_v nnz_v | pico do processo: 34 MB no AmazonPhoto (P1A3I4S3) |
| η em ponto fixo | n inteiros de 64 bits | |
| e(c, j), T_cross(c, j), matriz de corte da I3 | 3·K² inteiros | **dominam quando K₀ é grande** |

As matrizes K×K são o limite atual de memória. Com P1, K₀ fica entre 2% e 10% de n e elas são pequenas. Com P2 (cada vértice isolado), K₀ ≈ n e elas ocupam 3·8·n² bytes: 27 GB no CoauthorPhysics, o que impede a P2 nesse grafo ([p3_chute_singletons.md](p3_chute_singletons.md)). Quem não usa a insularidade nem A5 (o estudo Leiden-twins e a reavaliação de partições pelo `sim`) usa o modo sem essas matrizes (DEC-041), com memória O(n + m + T + Σ nnz).

## 8. Comparação com os métodos de referência

| Método | Complexidade (literatura) | Observação |
|---|---|---|
| Louvain | cada passada de movimento local é O(m); os autores relatam comportamento quase linear em grafos esparsos (Blondel et al., 2008) | sem garantia de conexidade das comunidades |
| Leiden | mesma ordem do Louvain por passada, com a fase extra de refinamento (Traag, Waltman e van Eck, 2019) | |
| Nosso método (A3) | cada teste custa O(t_v + D_v·nnz), não O(1) como no ganho de modularidade | o twins precisa dos triângulos de cada vértice; a modularidade só de graus e arestas |

A diferença estrutural: o ganho de modularidade de mover v é calculado em O(1) a partir de contagens de arestas. O ganho de twins exige atualizar os triângulos que v forma e os η dos vértices que enxergam esses triângulos. Essa é a razão de fundo para A4–A6 (triângulos próprios) serem 3–12× mais baratas que A3 nos grafos com d̄ ≥ 8, e o ponto de partida da discussão de paralelismo em [p6_paralelismo.md](p6_paralelismo.md).

## Referências internas

- Pseudocódigo antigo (com S1 e τ em O(nK)): [pseudocodigo_particionador.md](../pseudocodigo_particionador.md). Está desatualizado; este documento o substitui.
- Histórico das otimizações e perfis: [desempenho.md](../desempenho.md).
- Página interativa "Complexidade do Particionador Twins" (2026-11-03), com o custo por combinação de variantes.
