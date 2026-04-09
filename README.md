# Particionamento de grafos por triângulos (TCC)

Projeto que lê uma lista de arestas, constrói uma **partição em comunidades** em várias etapas baseadas em **participação em triângulos**, **objetivo twins (σ·τ)** e **insularidade por contagens de triângulos** na fase final. Inclui ferramentas auxiliares e testes em `Tests/`.

---

## Requisitos e compilação

- **GCC** com suporte a C11  
- **Make**

```bash
make          # gera `optim`, `sim` e `eval_nmi`
make clean    # remove *.o e executáveis
```

Os alvos `optim`, `sim` e `eval_nmi` estão definidos no `Makefile`. Os programas `conversor.c` e `generator.c` **não** entram no `Makefile`; compilam-se manualmente se precisares (`gcc -o conversor conversor.c`, etc.).

**Python (opcional)** — para `plot_partition.py`: `networkx`, `matplotlib`, `numpy` (por exemplo `pip install networkx matplotlib numpy`).

### Script `run_optim_plots.sh`

Ordem: **`./optim`** → **`eval_nmi`** (ground truth vs `partitions.txt` no diretório de saída, se houver ground truth) → **`plot_partition.py`** para `Fase1.png` … `Fase4.png` e `partitions.png` (não trata `Fase4_debug.txt`).

```bash
chmod +x run_optim_plots.sh   # uma vez
./run_optim_plots.sh edges.txt diretorio_saida/ [ground_truth.txt]
```

- **Ground truth** (opcional): ficheiro de uma comunidade por linha, mesma ordem de vértices que a partição. Se omitires o 3.º argumento e existir `communities.txt` na **mesma pasta** que `edges.txt`, esse ficheiro é usado.
- Sem ground truth: o script avisa e só corre `optim` e as figuras.
- Requer **`eval_nmi`** compilado (`make`).

Variável opcional: `PYTHON=/caminho/python3`. O script assume `optim`, `eval_nmi` e `plot_partition.py` na **raiz do repositório**.

---

## Formato dos ficheiros

### Arestas (`edges.txt`)

- Texto: **uma aresta por linha**, dois inteiros `u v` (vértices **0-based**).
- Laços `u u` são ignorados na leitura do particionador; o módulo `graph_stats` normaliza `(min(u,v), max(u,v))`, **remove duplicatas** e trabalha com um grafo simples.
- Opcional: ficheiro **binário** `.bin` com pares `int32_t` (u, v) em sequência — usado pelo mesmo pipeline de leitura onde aplicável.

### Partição (`partitions.txt`, `Fase1.txt` …)

- **Uma linha por vértice**; a linha **i** contém o **ID inteiro da comunidade** do vértice **i**.
- `Fase1.txt` pode gravar **`-1`** para órfãos (sem comunidade na fase inicial); depois o código atribui um rótulo provisório antes de métricas que exigem comunidades válidas.

---

## Executáveis principais

### `optim` — particionador completo

```text
./optim edges.txt diretorio_saida/
```

1. Chama `partition_by_triangles` (ver fluxo abaixo).
2. Se `diretorio_saida/` for passado, cria o diretório e grava as fases e a partição final.
3. Imprime no terminal **modularidade Q**, **twins (σ·τ)** e **triplete (σ·τ·ι)** sobre a partição **final**.

**Saídas** (quando o diretório é indicado):

| Ficheiro | Conteúdo |
|----------|----------|
| `Fase1.txt` … `Fase4.txt` | Partição após cada etapa (uma linha por vértice). |
| `partitions.txt` | Partição final (igual ao estado pós-Fase 4). |
| `Fase4_debug.txt` | Log das fusões da Fase 4 (pares, T_in, T_cross, decisão). |

### `sim` — avaliar uma partição existente

```text
./sim edges.txt communities.txt
```

Carrega uma partição já existente (`load_partition`), calcula `GraphStats` e imprime **Q**, **twins** e **triplete**. Não executa o particionador.

### `eval_nmi` — NMI face ao ground truth

```text
./eval_nmi ground_truth.txt particao.txt
```

Compara duas partições (mesmo número de linhas = vértices na mesma ordem). Calcula a informação mútua \(I(X;Y)\) e as entropias \(H(X)\), \(H(Y)\) (logaritmo natural) e imprime o **NMI** normalizado pela **média das entropias**:

\[
\text{NMI} = \frac{I(X;Y)}{(H(X)+H(Y))/2} = \frac{2\,I(X;Y)}{H(X)+H(Y)}
\]

Se \(H(X)+H(Y)=0\) (ambas as partições constantes), define-se NMI = 1. Os rótulos são **comprimidos** para \(0..K-1\) em cada ficheiro (equivalente por reetiquetagem).

---

## Fluxo do particionador (`partition_by_triangles`)

Implementação em `partitioner.c` / `partitioner.h`. Resumo:

1. **Leitura do grafo** — arestas únicas, vértices `0 … n-1`, listas de adjacência ordenadas (para triângulos e refinamento).
2. **Contagem de triângulos por vértice** — participação em triângulos (cada triângulo conta para os três vértices).
3. **Fase gulosa (forma comunidades iniciais)** — percorre vértices por ordem decrescente de participação em triângulos; cada semente ainda livre **com** triângulos abre uma comunidade com o **fecho triangular** (vértices ligados por triângulos à semente). Vértices sem triângulos ficam em órfãos (`-1` em `Fase1.txt` se gravado).
4. **Órfãos** — atribuição que **maximiza twins** (`eval_twins`) a cada órfão, testando todos os rótulos.
5. **Refinamento de bordas** — para vértices de fronteira, migrações que aumentam **twins** global (loop até estabilizar ou limite de iterações).
6. **Fase 4 — insularidade** — `refine_insularity_community_merges`: para cada par de comunidades com aresta entre si, compara **T_in** da comunidade **menor** (triângulos só dentro dela) com **T_cross** entre essa e a **maior** (triângulos que só usam vértices das duas comunidades e ligam ambas). Se **T_in &lt; T_cross**, candidata-se fusão **menor → maior**; em cada iteração escolhe-se uma fusão (maior margem **T_cross − T_in**). Repete-se até não haver candidatos ou limite de voltas.  
   Cada iteração **recomputa** `compute_graph_stats` com a partição atual (rótulos após `relabel_compact`).

No fim, `optim` chama `compute_graph_stats` + `objective_metrics` para as métricas finais no terminal.

---

## Métricas (`objective.c` / `objective.h`)

- **Modularidade Q** — definida clássica a partir de arestas internas e graus por comunidade.
- **Integridade σ** e **atratividade τ** — conforme implementação (integridade envolve arestas internas e tamanhos; atratividade usa `dvk`).
- **Twins** — σ·τ.
- **Triplete** — σ·τ·ι.

A Fase 4 **não** maximiza o triplete; as métricas servem **diagnóstico** e coerência com a literatura do código.

---

## Descrição dos ficheiros fonte

| Ficheiro | Função |
|----------|--------|
| `partitioner.c` | Núcleo: leitura de arestas, adjacências, triângulos, fases 1–4, `save_partition`, `partition_by_triangles`. |
| `partitioner.h` | API pública do particionador. |
| `graph_stats.c` | `compute_graph_stats`: arestas únicas, graus, `dvk`, arestas internas/corte, `inter_edges`, **triângulos internos e cruzados por par de comunidades**. |
| `graph_stats.h` | Estrutura `GraphStats` e protótipos. |
| `objective.c` | Q, σ, τ, ι, ψ por par, twins, triplete. |
| `objective.h` | Declarações das funções objetivo. |
| `reader.c` | `load_partition` / `free_partition` — lê ficheiros de uma linha por vértice. |
| `reader.h` | Tipo `Partition`. |
| `optim.c` | `main`: corre o particionador e imprime métricas finais. |
| `sim.c` | `main`: avalia partição existente. |
| `eval_nmi.c` | `main`: NMI entre ground truth e partição (média das entropias no denominador). |
| `conversor.c` | Utilitário: converte `edges.txt` texto para binário (pares de inteiros em sequência). |
| `generator.c` | Gera grafo sintético “anel de cliques” em `edges.txt` / `communities.txt` no diretório atual. |
| `plot_partition.py` | Visualização: grafo a partir de arestas, cores por comunidade; na figura os nós mostram **1…n** (ficheiros alinhados ao C: **0…n−1**). |
| `run_optim_plots.sh` | Chama `optim` + `plot_partition.py` para `Fase1`…`Fase4` e `partitions`. |
| `Makefile` | Compila `sim` e `optim`. |

---

## Pasta `Tests/`

Contém grafos de teste (ex.: `Karate/`, `F1/`, …), cada um tipicamente com `edges.txt` e, após correr `optim`, ficheiros de fase e `partitions.txt`. Serve para reproduzir resultados e depuração (`Fase4_debug.txt` no Karate, etc.).

---

## Exemplo rápido

```bash
make
./optim Tests/Karate/edges.txt saida_karate/
./sim Tests/Karate/edges.txt saida_karate/partitions.txt
```

Visualização (com ambiente Python configurado):

```bash
python3 plot_partition.py Tests/Karate/edges.txt saida_karate/partitions.txt -o fig.png
```

---

## Dependências entre módulos (resumo)

```
optim.c ──► partitioner.c ──► graph_stats.c, objective.c, reader.c
sim.c   ──► graph_stats.c, objective.c, reader.c
partitioner.c ──► reader (Partition), graph_stats, objective
objective.c ──► graph_stats.h
graph_stats.c ──► reader.h (Partition)
```
