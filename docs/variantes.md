# Registro de variantes do particionador

Este documento é o **registro oficial** das variantes implementadas: definição matemática, estado no código, flag de linha de comando e onde cada uma atua no pipeline ([algoritmo.md](algoritmo.md)). Toda variante nova deve ser registrada aqui (ver [Como adicionar uma variante](#como-adicionar-uma-variante)) e a decisão correspondente em [decisoes.md](decisoes.md).

## Visão geral

O particionador tem **quatro eixos independentes**. Uma execução escolhe exatamente uma variante por eixo; o código completo de uma execução é `P?A?I?S?` (ex.: `P1A1I1S1`, o default).

| Eixo | O que muda | Variantes | Default | Etapas afetadas | Código |
|------|-----------|-----------|---------|-----------------|--------|
| **P** — partição inicial | Como nascem as comunidades | P1, P2 | P1 | Etapa 1 | `partitioner.c` (`partition_by_triangles`) |
| **A** — atratividade τ | Intensidade triangular `tvk` e engajamento η | A1, A2, A3 | A1 | 2, 3, 5 e métricas finais (via twins) | `graph_stats.c` (`tvk`), `objective.c` (`engagement_eta`) |
| **I** — insularidade | Critério de fusão de comunidades | I1–I6 | I1 | Etapa 4 | `partitioner.c` (`insularity_merge_ok`) |
| **S** — integridade σ | Coesão interna de cada comunidade | S1, S2, S3 | S1 | 2, 3, 5 e métricas finais (via twins) | `graph_stats.c` (E_k), `objective.c` (`community_integrity_k`) |

Total: 2 × 3 × 3 × 2 = **36 combinações**. Todas são exercitadas pelo teste de regressão (`scripts/tcc.py run --todas-variantes`, ver [experimentos.md](experimentos.md#teste-de-regressão-antes-de-alterar-o-código)).

| Código | Nome | Estado | Flag | Resumo |
|--------|------|--------|------|--------|
| **P1** | Fecho triangular guloso | Implementada (default) | `--P1` | Semente = vértice com mais triângulos; o seu fecho triangular vira uma comunidade |
| **P2** | Singletons no 2-core | Implementada — **ver achado abaixo** | `--P2` | Cada vértice do 2-core começa sozinho |
| **A1** | η por razão | Implementada (default) | `--A1` | η = t_{v,k} / (t_{v,k} + t_v^max) |
| **A2** | η por empates | Implementada | `--A2` | η = 1 / #{i : t_{v,i} ≥ t_{v,k}} |
| **A3** | `tvk` com triângulos quase contidos | Implementada | `--A3` | `tvk` de A1 + 3 por wedge de v para dentro de C_k; η = A1 |
| **A4** | Triângulos próprios | Implementada (em teste, DEC-038) | `--A4` | o_{v,k} = triângulos que contêm v com os outros dois em C_k; η = o_{v,k}/(o_{v,k} + o_v^max) |
| **A5** | Triângulos próprios com termo regional | Implementada (em teste, DEC-038) | `--A5` | τ_k = max(0, média de o_{v,k}/Σ_i o_{v,i} − vol_k/vol(R_k)), R_k = C_k ∪ comunidades adjacentes |
| **A6** | Triângulos próprios por empates | Implementada (em teste, DEC-038) | `--A6` | o_{v,k} de A4; η = 1 / #{i : o_{v,i} ≥ o_{v,k}} (forma de A2) |
| **I1** | Triângulos internos × cruzados | Implementada (default) | `--I1` | Funde se T_in(from) < T_cross(from,into) |
| **I2** | Arestas internas × de corte | Implementada | `--I2` | Funde se E_in(from) ≤ e(from,into) |
| **I3** | Triângulos internos × arestas para triângulos | Implementada | `--I3` | Funde se T_in(from) ≤ E_tri(from,into) |
| **S1** | Eficiência global (Latora–Marchiori) | Implementada (default) | `--S1` | σ_k = E_k (BFS no subgrafo induzido) |
| **S2** | Densidade interna | Implementada | `--S2` | σ_k = 2m_k / (n_k(n_k−1)) |

**Opções de etapa (fora dos eixos, via `--optim-args=…` no `tcc.py`):** `--cand-todas` (desliga M6, DEC-036); `--refino` (Etapa 6, R1: divisão e movimento de blocos guiados por twins, DEC-040; em teste) e `--refino-fusao` (R2, rejeitada). Ver [algoritmo.md › Etapa 6](algoritmo.md#etapa-6--refino-por-twins-com-divisão-e-movimento-de-blocos-opcional---refino). **Estudo à parte, fora do método (DEC-041):** `--leiden-twins` substitui as Etapas 2–6 pelo algoritmo de Leiden com twins como qualidade, partindo da Etapa 1 (P1: fecho triangular; P2: todos os vértices isolados; o eixo I não é usado); `--leiden-twins-filtro` acrescenta o filtro de insularidade (I4 ou I6) nos movimentos de nós agregados; `--semente=N` fixa a ordem aleatória. Exige S2 ou S3 (S2 desde DEC-048) e A1, A3 ou A4. Ver [prioridades/p4_leiden_twins.md](prioridades/p4_leiden_twins.md). **Ablações do modelo (DEC-044):** `--sem-integridade` (σ ≡ 1), `--sem-atratividade` (τ ≡ 1), `--sem-2core` e `--sem-insularidade` (sem Etapa 4); só para a seção de ablação da monografia.

**Onde cada flag é aceita:** `optim` (todas), `scripts/tcc.py` (por eixo: `--A 1,3`, ou código completo: `--variantes P1A3I2S1`), `sim` (só `--A*` e `--S*`, pois só reavalia σ/τ de uma partição pronta). Flags repetidas no mesmo eixo com valores diferentes são erro.

### Achados conhecidos por variante

- **P2 degenera nos grafos de teste (registrado em 2026-10-26).** Com P2, todas as comunidades iniciais são singletons, logo não há triângulos internos: `tvk` é zero, τ = 0 e twins = 0 para qualquer movimento, e a Etapa 3 (que só aceita melhoria estrita) não move ninguém. O resultado depende então apenas da insularidade:
  - **P2 + I1:** T_cross também é zero (triângulos com três rótulos distintos são ignorados), então nada se funde e a saída fica quase toda em singletons (ex.: Karate K = 33, Celegans K = 445, Q < 0).
  - **P2 + I2 / I3:** E_in = 0 e T_in = 0 satisfazem trivialmente `≤`, e as fusões em cascata tendem a colapsar o grafo numa comunidade (K = 1 em Dolphins, Football, Polbooks e Celegans).
  Ainda não há decisão sobre como tratar isso (ver “Pendências” em [decisoes.md](decisoes.md)).
- **I1, I2 e I3 coincidem com P1** em vários grafos (Karate, Dolphins, Football): as fusões da Etapa 4 só divergem quando há comunidades pequenas e pouco insulares após a Etapa 3.

Convenção de pastas de saída: ver [experimentos.md](experimentos.md#pastas-de-resultados).

---

## Partição inicial 1 (P1) — fecho triangular guloso

**Estado no código:** implementada (`--P1`; default); fase gulosa em [`partitioner.c`](../partitioner.c).

No subgrafo restante, semente = maior participação em triângulos (empate: menor índice); o **fecho triangular** da semente (ela própria + todo par de vizinhos vivos adjacentes entre si) vira uma nova comunidade e sai do restante; as contagens de triângulos dos vizinhos são atualizadas por delta; repete enquanto houver vértice vivo com triângulos. Órfãos de triângulo ficam `-1` até a Etapa 2.

---

## Partição inicial 2 (P2) — singletons no 2-core

**Estado no código:** implementada (`--P2`).

Antes de atribuir rótulos, calcula-se o 2-core. Cada vértice **dentro** do núcleo recebe a sua própria comunidade (rótulos densos `0 … n_core−1`, na ordem dos índices). Vértices **fora** do 2-core **não** recebem comunidade nesta fase (`-1`), para a Etapa final (Fase 5) manter a ordem por vizinhos cinza. Etapas 2–4 seguem iguais ao pipeline P1 (a Etapa 2 fica vazia, pois não há órfãos no núcleo).

**Atenção:** ver o achado sobre degeneração de P2 em [Achados conhecidos](#achados-conhecidos-por-variante).

---

## Integridade 1 (S1) — eficiência global (Latora–Marchiori)

**Estado no código:** implementada (`--S1`; default); \(E_k\) em [`graph_stats.c`](../graph_stats.c); agregação em [`objective.c`](../objective.c).

Por comunidade \(C_k\), \(E_k\) é a eficiência global no subgrafo induzido (média de \(1/\ell(u,v)\) sobre pares conectados, normalizada por \(n_k(n_k-1)\)); \(n_k \le 1 \Rightarrow E_k = 0\).

\[
\sigma = \frac{1}{n}\sum_{k=1}^{c} n_k E_k
\]

Cada migração de vértice recalcula \(E_k\) nas comunidades afectadas (BFS no induzido).

---

## Integridade 2 (S2) — densidade interna

**Estado no código:** implementada (`--S2`); usa `internal_edges[k]` (\(m_k\)) e `community_size[k]` já actualizados incrementalmente em `graph_stats_move_vertex`.

\[
\rho_k =
\begin{cases}
0 & n_k \le 1 \\
\dfrac{2m_k}{n_k(n_k-1)} & \text{caso contrário}
\end{cases}
\qquad
\sigma = \frac{1}{n}\sum_{k=1}^{c} n_k \rho_k
\]

**Incremental:** não corre BFS em migrações; σ depende só de contagens de arestas internas e tamanhos de comunidade (O(1) por comunidade afectada após o delta estrutural). A atratividade τ **não muda** entre S1 e S2.

---

## Integridade 3 (S3) — fração interna do grau menos a esperada

**Estado no código:** implementada (`--S3`, DEC-035); usa `internal_edges[k]` (\(m_k\)), `degree_sum[k]` (\(\mathrm{vol}_k\), soma dos graus no grafo completo) e o total de arestas do grafo \(m\) (`m_total`), todos já mantidos.

\[
\sigma_k =
\begin{cases}
0 & \mathrm{vol}_k = 0 \\
\dfrac{2m_k}{\mathrm{vol}_k} - \dfrac{\mathrm{vol}_k}{2m} & \text{caso contrário}
\end{cases}
\qquad
\sigma = \frac{1}{n}\sum_{k=1}^{c} n_k \sigma_k
\]

**Motivação ([investigacoes.md › INV-001](investigacoes.md#inv-001--por-que-o-método-fragmenta-os-grafos-reais-grandes)):** a densidade de S2 cai com o tamanho da comunidade, então twins com S2 premia fragmentar (nos grafos reais grandes, a partição fragmentada tinha twins 3–27× maior que a do GT). A fração interna \(2m_k/\mathrm{vol}_k\) não cai com o tamanho, mas sozinha é máxima com uma só comunidade (σ = 1). O termo \(\mathrm{vol}_k/2m\) é a fração esperada ao acaso (modelo de configuração): com K = 1 dá σ = 0, e com singletons dá σ ≈ 0. Com peso \(\mathrm{vol}_k/2m\) em vez de \(n_k/n\), a soma seria exatamente a modularidade; aqui o peso é o mesmo de S1/S2 (vértices).

**Incremental:** O(1) por comunidade, sem BFS, como S2. τ não muda.

---

## Atratividade 1 (A1) — definição original

**Estado no código:** implementada (`--A1`; default); η em [`objective.c`](../objective.c); `tvk` em [`graph_stats.c`](../graph_stats.c).

**Onde:** [`objective.c`](../objective.c) (`community_attractivity_k`, `attractivity`); alimenta **twins = σ·τ** nas Etapas 2, 3 e nas métricas finais.

**Pré-requisito:** matriz `tvk[v][k]` em [`graph_stats.c`](../graph_stats.c). Para cada triângulo interno \(T\) de \(C_k\), incrementa-se \(t_{v,k}\) em todos os vértices \(v\) cuja vizinhança fechada intersecta \(T\), pelo valor \(|\,T \cap N[v]\,|\) (entre 1 e 3).

### Intensidade triangular

\[
t_{v,k}
=
\sum_{T \in \mathcal{T}_k}
\bigl|T \cap N[v]\bigr|
\]

em que \(\mathcal{T}_k\) é o conjunto de triângulos totalmente contidos em \(C_k\) e \(N[v]\) é a vizinhança fechada de \(v\).

### Engajamento estrutural

\[
t_v^{\max} = \max_{i \neq k} t_{v,i}
\]

\[
\eta_{v,k}
=
\begin{cases}
\dfrac{t_{v,k}}{t_{v,k} + t_v^{\max}},
& \text{se } t_{v,k} + t_v^{\max} > 0,\\[6pt]
0, & \text{caso contrário.}
\end{cases}
\]

Por construção, \(0 \leq \eta_{v,k} \leq 1\).

### Atratividade comunitária e global

\[
\tau_k = \frac{1}{n_k} \sum_{v \in C_k} \eta_{v,k}
\]

Vértices sem evidência triangular permanecem no denominador e contribuem com zero.

\[
\tau = \frac{1}{n} \sum_{k=1}^{c} n_k \, \tau_k
\]

**Tipo numérico:** `tvk` acumula em `double`; η e τ são `double`.

---

## Atratividade 2 (A2) — engajamento por cardinalidade de empates

**Onde:** [`objective.c`](../objective.c) (`engagement_eta`); alimenta **twins = σ·τ** nas Etapas 2, 3 e nas métricas finais, tal como A1.

**Pré-requisito:** mesma matriz \(t_{v,k}\) (`tvk`) de A1 — a intensidade triangular **não muda**; só muda a forma de calcular η a partir dela.

### Intensidade triangular

Idêntica a A1:

\[
t_{v,k}
=
\sum_{T \in \mathcal{T}_k}
\bigl|T \cap N[v]\bigr|
\]

### Engajamento estrutural

Para um vértice \(v \in C_k\), conta-se em quantas comunidades a intensidade triangular de \(v\) é **maior ou igual** à intensidade na comunidade actual:

\[
N_{v,k}
=
\bigl|\{\, i \in \{0,\ldots,c-1\} : t_{v,i} \geq t_{v,k} \,\}\bigr|
\]

\[
\eta_{v,k} = \frac{1}{N_{v,k}}
\]

**Observações:**

- \(k \in N_{v,k}\) sempre, pois \(t_{v,k} \geq t_{v,k}\); logo \(N_{v,k} \geq 1\) e \(\eta_{v,k} \leq 1\).
- Se \(t_{v,k}\) **domina** estritamente todas as outras (\(t_{v,k} > t_{v,i}\) para \(i \neq k\)), então \(N_{v,k} = 1\) e \(\eta_{v,k} = 1\).
- Se várias comunidades empatam no máximo (\(t_{v,i} = t_{v,k}\) para \(m\) comunidades), então \(N_{v,k} = m\) e \(\eta_{v,k} = 1/m\).
- Se \(t_{v,k} = 0\) e todas as \(t_{v,i} = 0\), **todas** as comunidades satisfazem \(t_{v,i} \geq t_{v,k}\); neste caso \(N_{v,k} = c\) e \(\eta_{v,k} = 1/c\) (não zero, ao contrário de A1).

### Atratividade comunitária e global

Agregação igual a A1:

\[
\tau_k = \frac{1}{n_k} \sum_{v \in C_k} \eta_{v,k}
\]

\[
\tau = \frac{1}{n} \sum_{k=1}^{c} n_k \, \tau_k
\]

### Relação com A1

| | A1 | A2 |
|--|----|----|
| Intensidade \(t_{v,k}\) | `tvk` (triângulos internos) | Igual |
| Engajamento η | \(t_{v,k}/(t_{v,k}+t_v^{\max})\) | \(1 / N_{v,k}\) com \(N_{v,k} = \#\{i : t_{v,i} \geq t_{v,k}\}\) |
| Vértice sem evidência (\(t_{v,\cdot}=0\)) | η = 0 | η = \(1/c\) |
| Interpretação | Quão perto está \(C_k\) de ser a única dominante | Inverso do nº de comunidades “competitivas” para \(v\) |

**Estado no código:** implementada (`--A2`) em [`objective.c`](../objective.c) (`engagement_eta`); mesma `tvk` de A1.

---

## Atratividade 3 (A3) — ativismo com triângulos «quase contidos»

**Estado no código:** implementada (`--A3`) em [`graph_stats.c`](../graph_stats.c) (`count_partition_triangles`); η igual a A1 em [`objective.c`](../objective.c).

**Onde:** [`graph_stats.c`](../graph_stats.c) (construção de `tvk`); [`objective.c`](../objective.c) reutiliza η de A1.

**Ideia:** além dos triângulos já internos a \(C_k\), conta-se o ativismo de \(v\) também sobre triângulos que **contêm \(v\)** e cuja restante parte já está em \(C_k\) — estruturas que ficariam totalmente contidas em \(C_k\) caso \(v\) integrasse a comunidade.

### Intensidade triangular (ativismo comunitário)

\[
t_{v,k}
=
\sum_{\substack{
T\in\mathcal{T}(G)\\
T\subseteq C_k
\;\lor\;
\left(v\in T\land T\setminus\{v\}\subseteq C_k\right)
}}
\bigl|T \cap N[v]\bigr|
\]

em que \(\mathcal{T}(G)\) é o conjunto de todos os triângulos do grafo e \(N[v]\) a vizinhança fechada de \(v\).

Cada triângulo considerado contribui com um valor em \(\{0,1,2,3\}\):

- Triângulo \(T\subseteq C_k\): contribui \(1\), \(2\) ou \(3\) conforme \(v\) se liga a um, dois ou três dos seus vértices (via \(N[v]\)).
- Triângulo com \(v\in T\) e \(T\setminus\{v\}\subseteq C_k\): como \(v\in N[v]\) e os outros dois vértices são vizinhos de \(v\), a contribuição é sempre \(3\). Se \(v\in C_k\), este caso já está coberto por \(T\subseteq C_k\) (sem dupla contagem na união das condições).

**Nota (rascunho TeX):** um texto preliminar falava em contribuição \(2\) quando \(v\notin C_k\); isso **não** segue de \(|T\cap N[v]|\) (que dá \(3\)). A equação acima é a definição canónica.

Em particular, se \(v\in C_k\) e \(C_k\) é uma clique de tamanho \(V_k\),

\[
t_{v,k} = 3\binom{V_k}{3},
\]

pois todo vértice da clique está em \(N[v]\) e cada um dos \(\binom{V_k}{3}\) triângulos internos contribui com \(3\) (inclusive os que não contêm \(v\)); ex.: \(K_5\) dá \(t=30\). Conferido em `bump_tvk_for_internal_triangle_signed` (`graph_stats.c`), que soma \(1\) a cada vértice de \(N[a]\) para cada \(a\in T\). (Versão anterior deste doc dizia \(3\binom{V_k-1}{2}\), que conta só os triângulos que contêm \(v\).) Valores podem ser elevados: manter acumulação em `double` (como A1); evitar inteiros estreitos no simulador (risco de overflow).

### Engajamento estrutural

Idêntico a A1:

\[
t_v^{\max} = \max_{i \neq k} t_{v,i}
\]

\[
\eta_{v,k}
=
\begin{cases}
\dfrac{t_{v,k}}{t_{v,k} + t_v^{\max}},
& \text{se } t_{v,k} + t_v^{\max} > 0,\\[6pt]
0, & \text{caso contrário.}
\end{cases}
\]

### Atratividade comunitária e global

Agregação igual a A1:

\[
\tau_k = \frac{1}{n_k} \sum_{v \in C_k} \eta_{v,k}
\]

\[
\tau = \frac{1}{n} \sum_{k=1}^{c} n_k \, \tau_k
\]

### Relação com A1 e propriedade útil à otimização

Para \(v\in C_k\), a condição extra \(v\in T\land T\setminus\{v\}\subseteq C_k\) implica \(T\subseteq C_k\). Logo:

\[
t_{v,k}^{\mathrm{A3}} = t_{v,k}^{\mathrm{A1}}
\quad\text{quando } v\in C_k.
\]

A diferença aparece em \(t_{v,i}\) para **outras** comunidades \(i\neq k\): A3 acrescenta os triângulos \(\{v,a,b\}\) com \(a,b\in C_i\). Como \(\tau_k\) só média η sobre membros de \(C_k\), o efeito prático é aumentar \(t_v^{\max}\) (e baixar η) quando \(v\) fecha triângulos com comunidades rivais.

| | A1 | A3 |
|--|----|----|
| Triângulos em \(t_{v,k}\) | só \(T\subseteq C_k\) | \(T\subseteq C_k\) **ou** \(v\in T\) com \(T\setminus\{v\}\subseteq C_k\) |
| Engajamento η | \(t_{v,k}/(t_{v,k}+t_v^{\max})\) | Igual |
| \(t_{v,k}\) se \(v\in C_k\) | — | Igual a A1 |
| \(t_{v,i}\) se \(v\notin C_i\) | só toque a triângulos internos de \(C_i\) | + wedges \(\{v\}\cup\{a,b\}\subseteq C_i\) |

**Otimização local (mover \(v\)):** o termo extra em \(t_{v,k}\) para \(v\notin C_k\) é exactamente \(3\) vezes o número de wedges de \(v\) para dentro de \(C_k\). Ao avaliar o «puxão» triangular de \(C_k\) sem simular a inserção, esse contador local (pares de vizinhos de \(v\) que estão em \(C_k\) e são adjacentes) actualiza o delta de ativismo sem recontar todos os triângulos internos de \(C_k\).

**Tipo numérico:** igual a A1 (`tvk` em `double`).

---

## Atratividades 4, 5 e 6 (A4, A5, A6) — triângulos próprios

**Estado no código:** implementadas (`--A4`, `--A5`) em [`graph_stats.c`](../graph_stats.c) (construção e atualização de `tvk`, volume regional) e [`objective.c`](../objective.c) (η e τ). Em teste: DEC-038, investigação em [investigacoes.md › INV-004](investigacoes.md).

**Motivação:** em A1–A3, \(t_{v,k}\) soma os triângulos internos de \(C_k\) que **tocam a vizinhança fechada** de \(v\). Um vértice "enxerga" triângulos de comunidades vizinhas mesmo sem participar deles, e fundir duas comunidades elimina a rival \(t_v^{\max}\). No anel de cliques, isso faz o τ preferir juntar cliques vizinhas (INV-004).

### Intensidade triangular própria (A4 e A5)

\[
o_{v,k} = \bigl|\{\{a,b\} \subseteq N(v) : (a,b) \in E,\; a \in C_k,\; b \in C_k\}\bigr|
\]

é o número de triângulos que **contêm** \(v\) e cujos outros dois vértices estão em \(C_k\). Não depende do rótulo do próprio \(v\): se \(v \in C_k\), são os triângulos internos de \(C_k\) que contêm \(v\); se \(v \notin C_k\), são os triângulos que ficariam internos se \(v\) entrasse em \(C_k\). Triângulos com os três vértices em comunidades diferentes, ou com os outros dois em comunidades diferentes entre si, não contam para nenhuma comunidade.

Comparação com A3: A3 também conta os triângulos "quase contidos" (\(v\) mais dois de \(C_k\)), mas com peso 3, e soma os triângulos internos de \(C_k\) que tocam \(N[v]\) sem conter \(v\). A4/A5 ficam só com a primeira parte, com peso 1.

### A4 — engajamento por rival (forma de A1)

\[
o_v^{\max} = \max_{i \neq k} o_{v,i}, \qquad
\eta_{v,k} = \frac{o_{v,k}}{o_{v,k} + o_v^{\max}} \quad (0 \text{ se o denominador for } 0)
\]

\(\tau = \frac{1}{n}\sum_v \eta_{v,c(v)}\), como em A1. Puramente local: só olha os triângulos de \(v\). No anel de cliques, a aresta-ponte não está em nenhum triângulo, então τ = 1 com as cliques separadas ou fundidas (neutra).

### A5 — fração própria menos o termo regional

\[
\eta_{v,k} = \frac{o_{v,k}}{\sum_i o_{v,i}} - \frac{\mathrm{vol}_k}{\mathrm{vol}(R_k)},
\qquad R_k = C_k \cup \{C_j : e(k,j) > 0\},
\qquad \mathrm{vol}(R_k) = \mathrm{vol}_k + \sum_{j:\,e(k,j)>0} \mathrm{vol}_j
\]

(primeiro termo 0 se \(v\) não tem triângulos). O termo subtraído é a fatia que \(C_k\) ocupa **na sua região** (ela e as comunidades com que tem arestas), não no grafo inteiro: a ideia da modularidade local de Muff, Rao e Caflisch (2005). Com K = 1, η = 1 − 1 = 0; fundir duas comunidades aumenta \(\mathrm{vol}_k/\mathrm{vol}(R_k)\) para os vértices fundidos, então a fusão só compensa se os triângulos deles cruzarem a fronteira de forma desproporcional.

**Truncamento por comunidade.** A diferença pode ser negativa. Como o objetivo é o produto σ·τ, com τ < 0 o otimizador passa a ganhar ao **diminuir** σ (no LFR4, a Etapa 3 chegou a σ = −0,13 e τ = −0,42, twins = +0,055, e a I4 fundiu tudo em K = 1). Por isso a atratividade de cada comunidade é truncada em 0:

\[
\tau_k = \max\Bigl(0,\; \frac{1}{n_k}\sum_{v\in C_k} \frac{o_{v,k}}{\sum_i o_{v,i}} - \frac{\mathrm{vol}_k}{\mathrm{vol}(R_k)}\Bigr),
\qquad
\tau = \frac{1}{n}\sum_k n_k\,\tau_k \;\ge 0
\]

Uma comunidade que não concentra os triângulos dos seus vértices mais do que o seu peso na região contribui com 0, nunca negativo. A primeira versão, sem truncamento, está nas rodadas `a45_*`; a truncada, em `a5t_*`. `sim --tau-alt` (O2) continua sem truncamento.

### A6 — engajamento por empates (forma de A2)

\[
\eta_{v,k} = \frac{1}{\#\{i : o_{v,i} \ge o_{v,k}\}}
\]

com a mesma convenção de A2 quando \(o_{v,k} = 0\) (todas as K comunidades empatam, η = 1/K). Fecha a comparação 2 × 2 entre a forma de η (razão A1/A3/A4 ou ranking A2/A6) e o t_{v,k} (alcance por N[v] em A1–A3 ou triângulos próprios em A4–A6).

### Custo

- **A4/A5/A6, `tvk`:** mover \(v\) muda só \(o_{a,c}\) e \(o_{b,c}\) dos triângulos \(\{v,a,b\}\) de \(v\) (antigo e novo rótulo de \(v\)); \(o_{v,\cdot}\) não muda. Não há a propagação aos vizinhos dos vértices do triângulo que A1/A3 fazem.
- **A5, região:** \(\mathrm{vol}(R_k)\) é mantido por move: O(K) para a mudança de volume de \(C_{\text{antiga}}\) e \(C_{\text{nova}}\) (varre uma linha de `inter_edges`) e O(1) por par de comunidades que passa a ser (ou deixa de ser) adjacente. O termo regional de τ é somado em O(K) por avaliação, como σ.

---

## Insularidade 1 (I1) — triângulos internos vs triângulos cruzados

**Onde:** Etapa 4, [`refine_insularity_community_merges`](../partitioner.c) / `insularity_merge_ok`. Atua apenas como **filtro de fusão**; não produz valor numérico agregado.

**Pré-requisitos estatísticos** (`GraphStats` vivo, actualizado incrementalmente entre fusões):

| Símbolo | Definição |
|---------|-----------|
| \(T_{\mathrm{in}}(k)\) | Número de triângulos com os três vértices em \(C_k\) |
| \(T_{\mathrm{cross}}(k,j)\) | Triângulos com vértices **apenas** em \(C_k \cup C_j\) e rótulos de **ambas** as comunidades presentes (2 numa, 1 na outra) |
| \(e_{kj}\) | Arestas entre \(C_k\) e \(C_j\) |

Contagens em `long` (`internal_triangles`, `cross_triangles`); ver [`graph_stats.c`](../graph_stats.c).

### Orientação do par

Para cada par de comunidades \((k,j)\) com \(k < j\):

- **`from`** = comunidade de **menor cardinalidade** (empate: menor índice \(k\));
- **`into`** = a outra.

### Condição de fusão

O par \((k,j)\) é candidato **se e só se**:

1. \(e_{kj} > 0\) (existe aresta entre as comunidades), **e**
2. \(T_{\mathrm{in}}(\mathrm{from}) < T_{\mathrm{cross}}(\mathrm{from}, \mathrm{into})\).

### Varredura sequencial

- Comunidades activas **menor → maior**; vizinhos com aresta **maior → menor**; passagens até estabilizar.
- Primeira fusão aprovada para cada `c` na ordem externa; várias fusões por chamada (sem matching disjunto).
- Compactação única de rótulos no fim da chamada (`relabel_compact_map`).

**Estado no código:** implementada (`--I1`) em `refine_insularity_community_merges`.

---

## Insularidade 2 (I2) — arestas internas vs arestas de corte

**Onde:** Etapa 4 (mesmo ponto que I1: [`refine_insularity_community_merges`](../partitioner.c)). Também actua apenas como **filtro de fusão**, sem valor numérico agregado.

**Ideia:** em vez de triângulos, compara a **densidade estrutural por arestas** — se uma comunidade está mais ligada à vizinha do que consolidada internamente, o par funde-se.

**Pré-requisitos estatísticos** (`GraphStats` vivo):

| Símbolo | Definição |
|---------|-----------|
| \(E_{\mathrm{in}}(k)\) | Arestas **internas** de \(C_k\) (ambos os extremos em \(C_k\)) |
| \(e_{kj}\) | Arestas **entre** \(C_k\) e \(C_j\) (`inter_edges[k][j]`) |

Contagens em `long` (`internal_edges`, `inter_edges`); ver [`graph_stats.c`](../graph_stats.c).

### Orientação do par

Igual a I1: para cada par \((k,j)\) com aresta de corte,

- **`from`** = comunidade de **menor cardinalidade** (empate: menor índice);
- **`into`** = a outra.

A comparação usa sempre a comunidade **`from`** (a menor), analogamente a I1 usar \(T_{\mathrm{in}}(\mathrm{from})\).

### Condição de fusão

O par \((k,j)\) é candidato **se e só se**:

1. \(e_{kj} > 0\) (existe aresta entre as comunidades), **e**
2. \(e_{\mathrm{from},\mathrm{into}} \geq E_{\mathrm{in}}(\mathrm{from})\).

Em palavras: **se as arestas entre a comunidade menor e a sua vizinha forem maiores ou iguais às arestas internas dessa comunidade, há fusão.**

### Varredura sequencial

Mesma ordem operacional de I1 (comunidades menor → maior; vizinhos maior → menor; passagens até estabilizar).

### Relação com I1

| | I1 (triângulos) | I2 (arestas) |
|--|-----------------|--------------|
| Estrutura interna | \(T_{\mathrm{in}}(\mathrm{from})\) | \(E_{\mathrm{in}}(\mathrm{from})\) |
| Ligação ao par | \(T_{\mathrm{cross}}(\mathrm{from},\mathrm{into})\) | \(e_{\mathrm{from},\mathrm{into}}\) |
| Fusão quando | \(T_{\mathrm{in}} < T_{\mathrm{cross}}\) (estrita) | \(E_{\mathrm{in}} \leq e_{\mathrm{from},\mathrm{into}}\) (fraca ou igual) |

**Estado no código:** implementada (`--I2`) em `refine_insularity_community_merges`.

---

## Insularidade 3 (I3) — triângulos internos vs arestas a triângulos na outra comunidade

**Onde:** Etapa 4 (mesmo ponto que I1/I2: [`refine_insularity_community_merges`](../partitioner.c)). Filtro de fusão sem valor numérico agregado.

**Ideia:** mede o quanto a comunidade menor está **estruturalmente ancorada em triângulos internos** face ao quanto se liga, por arestas de corte, a vértices que **participam de triângulos internos** da comunidade vizinha.

**Pré-requisitos estatísticos** (`GraphStats` vivo; `cross_triangle_cut_edges` recontado na 1.ª fusão de cada chamada da Etapa 4 e atualizado por delta nas seguintes, DEC-029):

| Símbolo | Definição |
|---------|-----------|
| \(T_{\mathrm{in}}(k)\) | Triângulos com os três vértices em \(C_k\) |
| \(E_{\mathrm{tri}}(k,j)\) | Arestas \(u \in C_k\), \(v \in C_j\) em que \(v\) pertence a **algum triângulo interno** de \(C_j\) |
| \(e_{kj}\) | Arestas entre \(C_k\) e \(C_j\) (pré-condição de contacto) |

No código, \(E_{\mathrm{tri}}(k,j)\) corresponde a `cross_triangle_cut_edges[k][j]`, já calculado em [`graph_stats.c`](../graph_stats.c) (`count_cut_edges_to_internal_triangle_vertices`).

### Orientação do par

Igual a I1 e I2:

- **`from`** = comunidade de **menor cardinalidade** (empate: menor índice);
- **`into`** = a outra.

A comparação usa \(T_{\mathrm{in}}(\mathrm{from})\) e as arestas de **`from`** para vértices triangulares em **`into`**: \(E_{\mathrm{tri}}(\mathrm{from},\mathrm{into})\).

### Condição de fusão

O par \((k,j)\) é candidato **se e só se**:

1. \(e_{kj} > 0\) (existe aresta entre as comunidades), **e**
2. \(E_{\mathrm{tri}}(\mathrm{from},\mathrm{into}) \geq T_{\mathrm{in}}(\mathrm{from})\).

Em palavras: **se a quantidade de arestas que ligam a comunidade menor a triângulos internos da vizinha for maior ou igual à quantidade de triângulos internos dessa comunidade, há fusão.**

### Varredura sequencial

Mesma ordem operacional de I1/I2.

### Relação entre as três insularidades

| | Estrutura interna (`from`) | Ligação ao par | Fusão quando |
|--|---------------------------|----------------|--------------|
| **I1** | \(T_{\mathrm{in}}(\mathrm{from})\) | \(T_{\mathrm{cross}}(\mathrm{from},\mathrm{into})\) | \(T_{\mathrm{in}} < T_{\mathrm{cross}}\) |
| **I2** | \(E_{\mathrm{in}}(\mathrm{from})\) | \(e_{\mathrm{from},\mathrm{into}}\) | \(E_{\mathrm{in}} \leq e_{\mathrm{from},\mathrm{into}}\) |
| **I3** | \(T_{\mathrm{in}}(\mathrm{from})\) | \(E_{\mathrm{tri}}(\mathrm{from},\mathrm{into})\) | \(T_{\mathrm{in}} \leq E_{\mathrm{tri}}(\mathrm{from},\mathrm{into})\) |

I1 compara triângulo com triângulo cruzado; I3 compara triângulos internos com **arestas** que tocam a malha triangular da outra comunidade.

**Estado no código:** implementada (`--I3`) em `refine_insularity_community_merges`.

---

## Insularidades 4, 5 e 6 (I4, I5, I6) — fusões com termo nulo

**Estado no código:** implementadas (`--I4`, `--I5`, `--I6`, DEC-037) em `partitioner.c` (`insularity_merge_gain`). Mesma varredura da Etapa 4 (comunidades da menor para a maior), mas cada comunidade c funde com o vizinho de **maior ganho** entre os de ganho estritamente positivo, em vez do primeiro aprovado.

| Variante | Ganho de fundir c e j | Leitura |
|----------|-----------------------|---------|
| I4 | \(2m\,e(c,j) - \mathrm{vol}_c\,\mathrm{vol}_j\) | ligação acima da esperada ao acaso (> 0 ⇔ ganho de modularidade do par > 0) |
| I5 | \(\Delta \sum_k n_k \sigma_k\) com a fórmula de S3 | a fusão aumenta a integridade S3 ponderada por vértices |
| I6 | o de I4, só se \(T_{\mathrm{cross}}(c,j) > 0\) | termo nulo com evidência triangular entre as duas |

**Motivação ([investigacoes.md › INV-002](investigacoes.md#inv-002--a-s3-corrige-a-fragmentação-e-o-que-falta-na-insularidade)):** I1–I3 comparam contagens absolutas e recusam fundir comunidades pequenas e densas, que é o que gera a fragmentação nos grafos reais. I4/I5 têm o limite de resolução do termo nulo (anel de cliques); I6 o evita quando as cliques se ligam por arestas sem triângulo.

---

## Exemplos de linha de comando

```bash
./optim Tests/Karate/edges.txt saida/Karate/ --A3 --I2            # P1, S1 implícitos
./optim Tests/Karate/edges.txt saida/Karate/ --P2 --A2 --I3 --S2
.venv/bin/python scripts/tcc.py run --rodada exemplo --grafos Karate --variantes P1A1I1S2 --plots
./sim Tests/Karate/edges.txt saida/Karate/partitions.txt --A2 --S2  # só reavalia σ, τ, twins e Q
```

Default sem flags: **P1 × A1 × I1 × S1**.

---

## Matrizes de experimentos já executadas

| Rodada (`results/`) | Eixos variados | Fixos | Grafos | Modo |
|---------------------|----------------|-------|--------|------|
| `legado_fast_S1` | A1–A3 × I1–I3 | P1, S1 | 44 (todos de `Tests/`) | fast |
| `legado_debug_S1` | A1–A3 × I1–I3 | P1, S1 | 44 | debug |
| `legado_fast_S2` | A1–A3 × I1–I3 | P1, S2 | 10 principais | fast |

Nenhuma rodada completa ainda varia **P** (a P2 só foi exercitada no teste de regressão de 2026-10-26).

Detalhes, histórico das pastas e como reproduzir: [experimentos.md](experimentos.md).

**Efeito de cada eixo no pipeline:**

- **P*** altera só o ponto de partida (Etapa 1); tudo o resto é igual.
- **A*** altera twins (σ·τ) nas Etapas 2, 3 e 5 e a τ reportada no fim.
  - A1 vs A2: mesma `tvk`, muda η.
  - A1 vs A3: mesma η, muda o conjunto de triângulos em `tvk`.
- **S*** altera twins (σ) nas mesmas etapas que A*; S2 dispensa BFS e é bem mais rápida.
- **I*** altera apenas as fusões da Etapa 4.

---

## Referências no código

| Variante | Arquivo / função |
|----------|------------------|
| P1 | `partitioner.c` — `pick_max_tri_alive`, `mark_triangle_closure`, `remove_vertex_from_triangle_counts` |
| P2 | `partitioner.c` — ramo `INITIAL_P2` em `partition_by_triangles` |
| A1 | `objective.c` (`engagement_eta`, razão); `graph_stats.c` (`tvk` por triângulos internos) |
| A2 | `objective.c` (`engagement_eta`, 1/N); mesma `tvk` de A1 |
| A3 | `graph_stats.c` (`count_partition_triangles` / `apply_one_triangle_delta`: `tvk` + wedges); η = A1 |
| I1, I2, I3 | `partitioner.c` — `insularity_merge_ok` |
| S1 | `graph_stats.c` (`community_efficiency_k_bufs`); `objective.c` (`community_integrity_k`) |
| S2 | `objective.c` (`community_integrity_k`, a partir de `internal_edges` e `community_size`) |
| S3 | `objective.c` (`community_integrity_k`, a partir de `internal_edges`, `degree_sum` e `m_total`) |
| Flags | `variants.h` (`parse_variant_flag`), `optim.c`, `sim.c`, `scripts/tcc.py` (`AXES`, `CODE_RE`) |

---

## Como adicionar uma variante

1. **`variants.h`:** novo valor no enum do eixo, nome em `variant_code_name` e, se o eixo crescer, o máximo em `variant_axis_max`.
2. **Implementação:** no ponto indicado na tabela acima (ex.: novo critério em `insularity_merge_ok`). Se a variante exigir uma estatística nova em `GraphStats`, ela precisa ser mantida **incrementalmente** em `graph_stats_move_vertex_structural` / `graph_stats_merge_communities` e conferida por `graph_stats_self_check_objective` (rodar com `GRAPH_STATS_SELF_CHECK=1`) e pelo build `make asan`.
3. **Regressão:** rodada `antes` com `--todas-variantes` *antes* da mudança, rodada `depois` em seguida, e `tcc.py compare antes depois` — as combinações já existentes devem continuar idênticas (ver [experimentos.md](experimentos.md#teste-de-regressão-antes-de-alterar-o-código)).
4. **`scripts/tcc.py`:** acrescentar o valor em `AXES` e na expressão `CODE_RE`.
5. **Registro:** nova linha nas tabelas deste documento, seção com a definição formal, entrada em [decisoes.md](decisoes.md) e no [CHANGELOG](../CHANGELOG.md).
