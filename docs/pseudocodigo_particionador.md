# Pseudocódigo do particionador (com complexidade)

Alinhado a `partition_by_triangles` em `partitioner.c` / `partitioner.h`.

**Notação**

| Símbolo | Significado |
|---------|-------------|
| \(n\) | número de vértices |
| \(m\) | número de arestas |
| \(d_u\) | grau do vértice \(u\) |
| \(\Delta\) | grau máximo |
| \(K\) | número de comunidades |
| \(R\) | voltas do ciclo Etapa 3 ↔ Etapa 4 (\(R \le 512\)) |
| \(\mathrm{Cost}(G)\) | custo de uma avaliação completa de twins (\(\sigma\cdot\tau\)) ≈ reconstruir `GraphStats` (`compute_graph_stats_from_graph`) + métricas |

---

## Pseudocódigo

### f0 — Carregar grafo e adjacências

**Complexidade:** \(O(m\log\Delta)\) (ordenar listas) + \(O(n+m)\) (graus/pares)

```
ler arestas → densificar IDs 0..n-1, remover laços/duplicatas
para cada aresta (u,v):
  deg[u]++, deg[v]++
construir adj[u] ordenado (para busca binária depois)
```

---

### f1 — Contar triângulos por vértice

**Complexidade:** \(O\!\big(\sum_u \binom{d_u}{2}\log\Delta\big) \approx O(m\,\bar{d}\,\log\Delta)\)

```
tri_count[·] ← 0
para cada u ∈ V:
  para cada par de vizinhos (v,w) de u com v < w e v,w > u:
    se existe aresta v–w:                    # busca binária em adj[v]
      tri_count[u]++, tri_count[v]++, tri_count[w]++
```

---

### f2 — Fase gulosa (fecho triangular + re-ranking no subgrafo restante)

**Complexidade:** \(O\!\big(\sum_{\mathrm{semente}} (n + \binom{d_u}{2}\log\Delta + |{\mathrm{fecho}}|\cdot\binom{d}{2}\log\Delta)\big)\)  
cada semente: argmax linear em \(n\), fecho no induzido por `alive`, remoção com delta de triângulos nos vizinhos vivos.

```
assigned[·] ← -1
alive[v] ← true para todo v
K ← 0
enquanto existe v alive com tri_count[v] > 0:
  u ← argmax tri_count entre alive (empate: menor índice)
  mark ← {u} ∪ {v,w vivos : (u,v,w) é triângulo no restante}
  atribuir livres do mark a comunidade K
  K ← K + 1
  para cada v ∈ mark:
    alive[v] ← false
    para cada par de vizinhos vivos (a,b) de v com aresta a–b:
      tri_count[a]--, tri_count[b]--
órfãos ← vértices ainda com assigned = -1
```

---

### f3 — 2-core

**Complexidade:** \(O(n+m)\)

```
fila ← {v : grau(v) < 2}
enquanto fila não vazia:
  remover v
  para cada vizinho u ainda no núcleo:
    grau[u]--
    se grau[u] < 2: enfileirar u
vértices fora do 2-core → community = -1
  (excluídos das etapas 2–4; atribuídos só no fim)
```

---

### f4 — Etapa 2: órfãos por twins (todas as comunidades)

**Complexidade (implementação actual):**  
\(1\times\mathrm{Cost}(G)\) após 2-core + \(O(n + m + O_{\mathrm{órfãos}}\cdot K\cdot\mathrm{Cost}(\Delta v))\),  
com \(\mathrm{Cost}(\Delta v) = O\big(\binom{d_v}{2}\log\Delta + E_{\mathrm{old}} + E_{\mathrm{new}} + nK\big)\).

**GraphStats vivo:** uma vez `compute_graph_stats_from_graph`; cada trial usa `graph_stats_move_vertex` (delta) + `objective_metrics`, com undo entre candidaturas.

```
live ← GraphStats completo (órfãos ainda em -1)
inicializar gray_nbr / assigned_nbr dos órfãos
enquanto há órfãos pendentes:
  escolher v com menor gray_nbr
  old ← community[v]
  para cada comunidade c = 0 .. K-1:
    graph_stats_move_vertex(live, v, c)
    twins ← σ·τ via objective_metrics(live)
    graph_stats_move_vertex(live, v, old)    # undo trial
  graph_stats_move_vertex(live, v, best)     # commit
  atualizar contadores dos vizinhos pendentes
```

---

### f5 — Ciclo Etapa 3 ↔ Etapa 4 (até \(R \le 512\))

Repete enquanto houver migração na Etapa 3 **ou** fusão na Etapa 4.

#### f5a — Etapa 3: refino de bordas

**Complexidade por volta (implementação actual):**  
\(O(\sum_s q_s \log q_s)\) para montar filas sujas + \(\sum_v (\kappa_v + 1)\) BFS comunitárias (detach + trials + commit), com \(\kappa_v\) comunidades-vizinho; trials usam delta estrutural + rollback de \(E_c\) sem BFS no undo.

```
índice de membros por comunidade (actualizado a cada migração)
enquanto houver mudança e varreduras < 4n:
  fila ← membros(affected) ∪ vizinhos, filtrar borda, ordenar por ID
  para cada v na fila (ordem crescente de ID):
    medir twins de ficar (cache σ·τ)
    destacar v → -1 uma vez; BFS só em C_origem
    para cada comunidade c de vizinho:
      anexar v em c (delta); BFS só em C_c; twins
      rollback estrutural; restaurar E_c guardado
    commit em best ou reattach em cur (+ restaurar E_origem)
    se migrou: marcar origem; inserir vizinhos u>v elegíveis na fila
  affected ← comunidades de origem que migraram
```

Com `--debug` em `Fase3_debug.txt`: candidatos sujos, trials e contagem de BFS por ciclo externo.

#### f5b — Etapa 4: fusões por insularidade (varredura sequencial)

**Complexidade por chamada:** passagens até estabilizar × \(O(K^2 \log K)\) + \(F\) fusões × \(O(n + \sum_{v\in\mathrm{from}} \mathrm{Cost}(\Delta v))\); em I3, 1 recontagem global de `cross_triangle_cut_edges` (\(O(\sum d^2\log\Delta + m)\)) na 1.ª fusão e delta local nas seguintes; ao fim, se \(F>0\), `graph_stats_compact_labels` (\(O(nK + K^2)\) + BFS só das comunidades absorventes em S1). Sem rebuild completo (DEC-029).

```
live ← GraphStats vivo (pós Etapa 3)
repetir passagem:
  fundiu ← false
  ordenar comunidades activas por tamanho asc (empate: menor índice)
  para cada c na ordem:
    ordenar vizinhos j (inter_edges[c][j] > 0) por tamanho desc
    para cada nb na ordem:
      from, into ← orientar par (c, nb) pela menor cardinalidade
      se I1/I2/I3 aprova (from, into):
        graph_stats_merge_communities(live, from → into)
        fundiu ← true; sair dos vizinhos de c
  até fundiu = false
compactar rótulos uma vez (relabel_compact_map)
affected ← comunidades que absorveram (into sobrevivente)
graph_stats_compact_labels(live): reindexa; E_k só das absorventes (S1)
```

---

### f6 — Etapa final: fora do 2-core por twins

**Complexidade:** igual a f4 (mesmo `live` + `move_vertex` por trial).

---

### Decomposição de \(\mathrm{Cost}(G)\) (rebuild completo)

`compute_graph_stats_from_graph` (usado na inicialização de `live` e em `sim`/`optim` final; desde DEC-029 **não** é mais chamado após as fusões da Etapa 4):

| Subpasso | O que faz | Complexidade estimada |
|----------|-----------|------------------------|
| **G.tri** | Enumerar triângulos + `tvk` | \(O\!\big(\sum\binom{d}{2}\log\Delta + T_{\mathrm{int}}\cdot\bar{d}\big)\) |
| **G.cut** | 2ª passagem de triângulos p/ corte triangular | \(O\!\big(\sum\binom{d}{2}\log\Delta\big)\) |
| **G.edges** | arestas internas, `inter_edges`, soma de graus | \(O(m + K^2)\) |
| **G.eff** | Eficiência LM (só S1): BFS por membro em cada \(C_k\) | \(O\!\big(\sum_k n_k(n_k+m_k)\big)\) → pior \(O(n(n+m))\); S2 dispensa |
| **G.obj** | \(\sigma\), \(\tau\) a partir de `tvk` / \(E_k\) | \(O(nK)\) |

Na prática: \(\mathrm{Cost}(G) \approx \mathbf{G.eff} + \mathbf{G.tri}\).

### \(\mathrm{Cost}(\Delta v)\) — `graph_stats_move_vertex`

Por mudança de rótulo de um nó (trial ou commit):

| Passo | Complexidade |
|-------|----------------|
| Triângulos incidentes a \(v\) | \(O\!\big(\binom{d_v}{2}\log\Delta\big)\) |
| `tvk` dos triângulos internos de \(v\) | \(O(d_v + \sum_{a\in N_{\mathrm{int}}(v)} d_a)\), agregado por vértice (DEC-030; era \(O(t_v\cdot\Delta)\) em DEC-029 e \(O(t_v\cdot\Delta\log\Delta)\) antes) |
| Arestas incidentes a \(v\) | \(O(d_v)\) |
| BFS eficiência \(E_{\mathrm{old}}\), \(E_{\mathrm{new}}\) (S1) | \(O(n + n_c(n + \mathrm{vol}_c))\) por comunidade (varredura de membros e `dist` zerado em \(n\) por origem) |
| `objective_metrics` | \(O(nK)\) |

Diagnóstico: `GRAPH_STATS_SELF_CHECK=1 ./optim ...` compara σ/τ do `live` com rebuild (`1e-9`).

---

### Gargalos (resumo)

1. **BFS em \(E_c\)** por trial — domina se comunidades forem grandes.
2. **Triângulos em \(v\)** na Etapa 3 — órfãos (Etapa 2) têm `tri_count=0`, passo vazio.
3. **f2 gulosa** — argmax \(O(n)\) por semente + delta de triângulos (secundário face a Etapa 3).
4. **f5b fusões** — várias passagens × vizinhos; em I3, recontagem global de `cross_triangle_cut_edges` só na 1.ª fusão da chamada (DEC-029).

---

## Explicação textual de cada parte

### f0 — Carregar grafo e adjacências

O algoritmo começa lendo o ficheiro de arestas. IDs podem ser quaisquer inteiros; internamente os vértices são renumerados de forma densa (`0 … n−1`). Laços e arestas duplicadas são removidos. A partir das arestas únicas calcula-se o grau de cada vértice e montam-se listas de adjacência **ordenadas**, para que testes de aresta e enumeração de triângulos usem busca binária.

### f1 — Contar triângulos por vértice

Para cada vértice, percorrem-se pares de vizinhos e verifica-se se esses dois vizinhos também estão ligados. Cada triângulo encontrado incrementa a contagem dos três vértices envolvidos (participação, não “triângulos únicos por vértice”). Essa contagem inicial alimenta a gulosa; durante f2 o `tri_count` dos vértices ainda no subgrafo restante é actualizado por **delta** quando triângulos são destruídos (sem recontagem global).

### f2 — Fase gulosa (fecho triangular + re-ranking)

É o passo que cria as primeiras comunidades a partir dos triângulos.

Todos começam sem comunidade. Enquanto existir vértice **vivo** (`alive`) com `tri_count > 0` no subgrafo restante:

1. **Semente.** Escolhe-se o vértice vivo com maior `tri_count` (empate: menor índice).
2. **Fecho triangular.** No restante, monta-se o conjunto formado por \(u\) e por todos os pares de vizinhos **vivos** que formam triângulo com \(u\).
3. **Nova comunidade.** Os vértices livres do fecho recebem uma nova comunidade \(K\); \(K\) incrementa.
4. **Remoção e delta.** Cada vértice do fecho sai do restante; para cada um, decrementa-se `tri_count` de pares de vizinhos vivos que formavam triângulo com ele (cada triângulo perdido afecta os outros dois vértices ainda vivos exactamente uma vez).

Vértices que ficam no restante com **zero triângulos** não viram semente e ficam órfãos (`-1`) até a Etapa 2.

### f3 — 2-core

Remove-se iterativamente qualquer vértice cujo grau no subgrafo restante seja menor que 2 (pontas, cadeias, folhas). O que sobra é o 2-núcleo: a parte “ciclicamente densa” do grafo. Quem fica de fora recebe `community = -1` e **não** participa das etapas 2–4 (órfãos por twins, refino de bordas, fusões). Só no final do pipeline esses vértices são atribuídos.

### f4 — Etapa 2: órfãos por twins

Os órfãos de triângulo (ainda `-1`, mas dentro do 2-core) precisam de uma comunidade. A ordem não é arbitrária: usa-se uma **fronteira dinâmica**. Em cada passo processa-se o órfão com menos vizinhos ainda sem rótulo (`gray_nbr`); em empate, o que já tem mais vizinhos atribuídos. A ideia é ir “fechando” a fronteira do que já está rotulado.

Para cada órfão escolhido, **testam-se todas as comunidades existentes**. Cada candidatura aplica um delta local em `GraphStats` (`graph_stats_move_vertex`), lê \(\sigma\cdot\tau\) e desfaz o trial; no fim confirma-se a melhor comunidade. Depois atualizam-se os contadores dos vizinhos pendentes.

### f5a — Etapa 3: refino de bordas

Só entram **vértices de borda** (têm pelo menos um vizinho noutra comunidade) e que toquem o conjunto de **comunidades afetadas**. Na primeira volta externa, todas as comunidades estão afetadas; depois de uma fusão, só as que absorveram outra semeiam a próxima rodada.

Para cada candidato, os destinos possíveis são **apenas as comunidades dos vizinhos diretos** (não se testa o universo inteiro de \(K\)). Move-se o vértice se twins global aumentar. Quando há migração, a comunidade de origem entra na próxima varredura interna, propagando o efeito localmente até estabilizar (com limite de \(4n\) varreduras por chamada).

Candidatos vêm de **filas geracionais** (só quem toca comunidades afetadas), não de varredura em \(0..n-1\). Cada vértice usa **detach único** da origem e trials com rollback barato de \(E_c\).

### f5b — Etapa 4: fusões por insularidade

Usa-se o **`GraphStats` vivo** (`live`). Repetem-se **passagens** até nenhuma fusão: comunidades activas da **menor para a maior**; para cada uma, vizinhos com aresta de corte da **maior para a menor**. Para o par `(c, nb)`, orienta-se `from` / `into` pela **menor cardinalidade** (empate: menor índice) e aplica-se **I1/I2/I3**:

| Variante | Fundir quando |
|----------|----------------|
| **I1** | \(T_{\mathrm{in}}(\mathrm{from}) < T_{\mathrm{cross}}(\mathrm{from},\mathrm{into})\) |
| **I2** | \(E_{\mathrm{in}}(\mathrm{from}) \le e_{\mathrm{from},\mathrm{into}}\) |
| **I3** | \(T_{\mathrm{in}}(\mathrm{from}) \le E_{\mathrm{tri}}(\mathrm{from},\mathrm{into})\) |

Na **primeira** aprovação para a comunidade `c` da ordem externa, executa-se `graph_stats_merge_communities` (menor → maior) e passa-se à próxima comunidade. Várias fusões por chamada são permitidas (sem matching disjunto). Entre fusões, stats actualizadas incrementalmente; compactação única no fim, com reindexação de `live` (`graph_stats_compact_labels`) em vez de rebuild. Comunidades absorventes (`into`) semeiam a Etapa 3 seguinte.

O ciclo 3↔4 continua enquanto houver migração de borda **ou** fusão (até 512 voltas).

### f6 — Etapa final: fora do 2-core

Os vértices que o 2-core tinha deixado de fora ainda estão com `-1`. Agora, com a partição já refinada, cada um é atribuído pela mesma lógica de f4: ordem por fronteira dinâmica e escolha, entre **todas** as comunidades, da que maximiza twins. No fim grava-se `partitions.txt` com a partição completa.

### \(\mathrm{Cost}(G)\) — o que cada avaliação twins realmente faz

Nas Etapas 2, 3 e 5 mantém-se um **`GraphStats` vivo**: o rebuild completo ocorre no início (pós 2-core) e nos utilitários `sim`/`optim` finais. Na Etapa 4, **entre fusões da mesma chamada**, usa-se `graph_stats_merge_communities` (delta estrutural; em I3, `cross_triangle_cut_edges` global na 1.ª fusão e local nas seguintes) e, ao fim, `graph_stats_compact_labels`. Nas Etapas 2/3/5, `graph_stats_move_vertex` actualiza triângulos/arestas incidentes a \(v\) e recalcula \(E_k\); `objective_metrics` agrega \(\sigma\) e \(\tau\) em \(O(nK)\).

Diagnóstico opcional: `-DPARTITIONER_GREEDY_SELF_CHECK` (f2) e `-DPARTITIONER_MERGE_SELF_CHECK` (f5b) validam deltas face a rebuild.

---

*Documento alinhado a `partitioner.c`, `graph_stats.c` e `objective.c` (revisto em 2026-11-02, DEC-029). Visão narrativa do pipeline: [algoritmo.md](algoritmo.md).*
