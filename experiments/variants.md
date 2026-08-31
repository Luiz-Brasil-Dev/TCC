# Variantes de atratividade e insularidade

Registo das definições usadas na matriz de experimentos (permutação 3×3). Cada combinação `(A*, I*)` corresponde a um run completo do particionador com flags distintas.

| Código | Estado |
|--------|--------|
| **A1** — Atratividade 1 | Especificada (substituída por A2 no código activo) |
| **A2** — Atratividade 2 | Implementada (critério activo em objective.c) |
| **A3** — Atratividade 3 | Especificada (η/τ iguais a A1; muda o conjunto de triângulos em `tvk`) |
| **I1** — Insularidade 1 | Implementada (critério activo na Etapa 4) |
| **I2** — Insularidade 2 | Especificada (substituída por I1 no código activo) |
| **I3** — Insularidade 3 | Especificada (substituída por I1 no código activo) |

Convenção de pastas de saída sugerida: `results/<instância>/A1_I1/`, `A1_I2/`, `A3_I1/`, …

---

## Atratividade 1 (A1) — definição original

**Estado no código:** especificada neste documento; substituída por A2 como critério activo.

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

**Onde:** [`objective.c`](../objective.c) (previsto); alimenta **twins = σ·τ** nas Etapas 2, 3 e nas métricas finais, tal como A1.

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

**Estado no código:** implementada em [`objective.c`](../objective.c) (`community_attractivity_k`); critério activo para twins nas Etapas 2, 3 e métricas finais.

---

## Atratividade 3 (A3) — ativismo com triângulos «quase contidos»

**Estado no código:** especificada neste documento; ainda não activa. η e agregação τ são **idênticas a A1**; a mudança está só em como se constrói \(t_{v,k}\).

**Onde (previsto):** [`graph_stats.c`](../graph_stats.c) (construção de `tvk`); [`objective.c`](../objective.c) reutiliza o mesmo `community_attractivity_k` de A1.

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
t_{v,k} = 3\binom{V_k-1}{2},
\]

máximo dos triângulos que contêm \(v\) na comunidade. Valores podem ser elevados: manter acumulação em `double` (como A1); evitar inteiros estreitos no simulador (risco de overflow).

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

## Insularidade 1 (I1) — implementação atual

**Onde:** Etapa 4, [`refine_insularity_community_merges`](../partitioner.c). Atua apenas como **filtro de fusão**; não produz valor numérico agregado.

**Pré-requisitos estatísticos** (snapshot único por chamada à Etapa 4):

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

### Lote disjunto

- Candidatos aprovados ordenados por margem \(T_{\mathrm{cross}} - T_{\mathrm{in}}\) decrescente (empate: rótulos `from`, `into`).
- Cada comunidade participa de **no máximo uma fusão** por chamada.
- Após o lote: uma única compactação de rótulos (`relabel_compact_map`).

**Estado no código:** implementada em `refine_insularity_community_merges` (critério activo na Etapa 4).

---

## Insularidade 2 (I2) — arestas internas vs arestas de corte

**Onde:** Etapa 4 (mesmo ponto que I1: [`refine_insularity_community_merges`](../partitioner.c)). Também actua apenas como **filtro de fusão**, sem valor numérico agregado.

**Ideia:** em vez de triângulos, compara a **densidade estrutural por arestas** — se uma comunidade está mais ligada à vizinha do que consolidada internamente, o par funde-se.

**Pré-requisitos estatísticos** (snapshot único por chamada à Etapa 4):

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

Forma equivalente com margem para ordenação do lote:

\[
\text{margin} = e_{\mathrm{from},\mathrm{into}} - E_{\mathrm{in}}(\mathrm{from}) \geq 0.
\]

### Lote disjunto

Mesma regra operacional de I1:

- Candidatos aprovados ordenados por **margem** \(e_{\mathrm{from},\mathrm{into}} - E_{\mathrm{in}}(\mathrm{from})\) decrescente (empate: rótulos `from`, `into`).
- Cada comunidade participa de **no máximo uma fusão** por chamada.
- Após o lote: uma única compactação de rótulos (`relabel_compact_map`).

### Relação com I1

| | I1 (triângulos) | I2 (arestas) |
|--|-----------------|--------------|
| Estrutura interna | \(T_{\mathrm{in}}(\mathrm{from})\) | \(E_{\mathrm{in}}(\mathrm{from})\) |
| Ligação ao par | \(T_{\mathrm{cross}}(\mathrm{from},\mathrm{into})\) | \(e_{\mathrm{from},\mathrm{into}}\) |
| Fusão quando | \(T_{\mathrm{in}} < T_{\mathrm{cross}}\) (estrita) | \(E_{\mathrm{in}} \leq e_{\mathrm{from},\mathrm{into}}\) (fraca ou igual) |

**Estado no código:** especificada neste documento; substituída por I1 como critério activo na Etapa 4.

---

## Insularidade 3 (I3) — triângulos internos vs arestas a triângulos na outra comunidade

**Onde:** Etapa 4 (mesmo ponto que I1/I2: [`refine_insularity_community_merges`](../partitioner.c)). Filtro de fusão sem valor numérico agregado.

**Ideia:** mede o quanto a comunidade menor está **estruturalmente ancorada em triângulos internos** face ao quanto se liga, por arestas de corte, a vértices que **participam de triângulos internos** da comunidade vizinha.

**Pré-requisitos estatísticos** (snapshot único por chamada à Etapa 4):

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

Margem para ordenação do lote:

\[
\text{margin} = E_{\mathrm{tri}}(\mathrm{from},\mathrm{into}) - T_{\mathrm{in}}(\mathrm{from}) \geq 0.
\]

### Lote disjunto

Mesma regra operacional de I1/I2:

- Candidatos ordenados por margem decrescente (empate: rótulos `from`, `into`).
- No máximo **uma fusão** por comunidade por chamada.
- Compactação única de rótulos após o lote.

### Relação entre as três insularidades

| | Estrutura interna (`from`) | Ligação ao par | Fusão quando |
|--|---------------------------|----------------|--------------|
| **I1** | \(T_{\mathrm{in}}(\mathrm{from})\) | \(T_{\mathrm{cross}}(\mathrm{from},\mathrm{into})\) | \(T_{\mathrm{in}} < T_{\mathrm{cross}}\) |
| **I2** | \(E_{\mathrm{in}}(\mathrm{from})\) | \(e_{\mathrm{from},\mathrm{into}}\) | \(E_{\mathrm{in}} \leq e_{\mathrm{from},\mathrm{into}}\) |
| **I3** | \(T_{\mathrm{in}}(\mathrm{from})\) | \(E_{\mathrm{tri}}(\mathrm{from},\mathrm{into})\) | \(T_{\mathrm{in}} \leq E_{\mathrm{tri}}(\mathrm{from},\mathrm{into})\) |

I1 compara triângulo com triângulo cruzado; I3 compara triângulos internos com **arestas** que tocam a malha triangular da outra comunidade.

**Estado no código:** especificada neste documento; substituída por I1 como critério activo na Etapa 4.

---

## Matriz de experimentos (9 combinações)

| Run | Atratividade | Insularidade | Partição | Notas |
|-----|--------------|--------------|----------|-------|
| A1_I1 | A1 | I1 | baseline | Configuração actual do repositório |
| A1_I2 | A1 | I2 | | |
| A1_I3 | A1 | I3 | | |
| A2_I1 | A2 | I1 | | |
| A2_I2 | A2 | I2 | | |
| A2_I3 | A2 | I3 | | |
| A3_I1 | A3 | I1 | | mesma η que A1; `tvk` alargado |
| A3_I2 | A3 | I2 | | |
| A3_I3 | A3 | I3 | | |

**Efeito no pipeline:**

- **A*** altera twins (σ·τ) nas Etapas 2 e 3 e a τ reportada no fim.
  - A1 vs A2: mesma `tvk`, muda η.
  - A1 vs A3: mesma η, muda o conjunto de triângulos em `tvk`.
- **I*** altera apenas fusões na Etapa 4.

---

## Referências no código

| Variante | Ficheiro principal |
|----------|-------------------|
| A1 | `objective.c`, `graph_stats.c` (`tvk`) |
| A2 | `objective.c` (`community_attractivity_k`); mesma `tvk` de A1 |
| A3 | `graph_stats.c` (`tvk` alargado, previsto); `objective.c` igual a A1 |
| I1 | `partitioner.c` (`refine_insularity_community_merges`) |
| I2 | `partitioner.c` (previsto); `graph_stats.c` (`internal_edges`, `inter_edges`) |
| I3 | `partitioner.c` (`refine_insularity_community_merges`); `graph_stats.c` (`internal_triangles`, `cross_triangle_cut_edges`) |
