# Particionamento de grafos por triângulos (TCC)

Projeto que lê uma lista de arestas, constrói uma **partição em comunidades** em várias etapas baseadas em **participação em triângulos**, **objetivo twins (σ·τ)** e **insularidade por contagens de triângulos** na fase final. Inclui ferramentas auxiliares e testes em `Tests/`.

**Registo de mudanças recentes** (formatos de ficheiro, índices densos, compatibilidade): [`CHANGELOG.md`](CHANGELOG.md).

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

Ordem: **`./optim`** → **`eval_nmi`** (ground truth vs `partitions.txt` no diretório de saída, se houver ground truth) → **`plot_partition.py`** para `Fase1.png`, `Fase2.png` e `partitions.png` (final; não gera `Fase3.png`/`Fase4.png` — o `optim` já grava `fase3_loopNN.*` / `fase4_loopNN.*`). Ficheiros `Fase1_debug.txt`, `Fase2_debug.txt`, `Fase3_debug.txt` e `Fase4_debug.txt` são só texto para análise.

```bash
chmod +x run_optim_plots.sh   # uma vez
./run_optim_plots.sh edges.txt diretorio_saida/ [ground_truth.txt]
```

- **Ground truth** (opcional): mesmo formato que `partitions.txt` — **uma linha por vértice denso** `índice comunidade` (cada índice `0 … n−1` uma vez). Se omitires o 3.º argumento e existir `communities.txt` na **mesma pasta** que `edges.txt`, esse ficheiro é usado.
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

- **Duas colunas por linha:** `índice_denso comunidade` (`índice_denso` ∈ `0 … n−1`, cada índice **uma vez**; ordem das linhas irrelevante na leitura). O índice denso corresponde ao vértice interno do grafo após remapeamento; **`vertex_ids.txt`** (no mesmo diretório, quando gravado pelo `optim`) mapeia esse índice para o ID original no ficheiro de arestas.
- **`load_partition` / `sim` / `eval_nmi`:** também aceitam o **formato antigo** (uma comunidade por linha, vértice implícito pela ordem), para compatibilidade com dados já existentes (ex.: pastas em `Tests/`).
- `Fase1.txt` grava **`-1`** onde ainda não há comunidade estável: órfãos da gulosa (sem triângulos na fase inicial) **e** vértices **fora do 2-core**. Os órfãos permanecem `-1` até à **Etapa 2** (não há atribuição provisória a 0).

---

## Executáveis principais

### `optim` — particionador completo

```text
./optim edges.txt diretorio_saida/ [--debug|-d]
```

1. Chama `partition_by_triangles` (ver fluxo abaixo).
2. Se `diretorio_saida/` for passado, cria o diretório e grava `partitions.txt` (sempre) e, com **`--debug`**, fases intermédias, loops e figuras.
3. Imprime no terminal **modularidade Q** e **twins (σ·τ)** sobre a partição **final** (com `--debug`, inclui diagnóstico por etapa e NMI se existir `communities.txt` junto a `edges.txt`).

**Saídas** (quando o diretório é indicado; fases intermédias e debug só com **`--debug`**):

| Ficheiro | Conteúdo |
|----------|----------|
| `vertex_ids.txt` | Mapeamento índice denso → ID original do vértice nas arestas (linha `i` = ID do vértice interno `i`). |
| `Fase1.txt` | Após gulosa e 2-core (`-1` onde aplicável); só com `--debug`. |
| `Fase1_debug.txt` | Com `--debug`: triângulos por vértice (ordem gulosa), rótulo pós-2-core e resumo. |
| `Fase2.txt` | Após órfãos de **triângulo** (twins); fora do 2-core continuam `-1`; só com `--debug`. |
| `Fase2_debug.txt` | Com `--debug`: σ, τ e twins por candidatura de cada órfão; comunidade escolhida. |
| `fase3_loopNN.txt` / `.png` | Com `--debug`: após Etapa 3 com migração na volta `NN` (sempre `fase3_loop01` na primeira volta). |
| `fase4_loopNN.txt` / `.png` | Com `--debug`: após cada fusão na Etapa 4 (`NN` = índice da chamada). |
| `Fase3_debug.txt` | Com `--debug`: refino de bordas (vértices **0…n-1**, σ, τ, twins por candidatura; comunidades afetadas por varredura; `[MIGRAÇÃO]` quando há mudança). |
| `Fase4_debug.txt` | Com `--debug`: fusões por insularidade (pares, T_in, T_cross, decisão). |
| `partitions.txt` | Partição **completa** (após atribuir fora do 2-core); usada em NMI / `sim`. |

### `sim` — avaliar uma partição existente

```text
./sim edges.txt communities.txt
```

Carrega uma partição já existente (`load_partition`), calcula `GraphStats` e imprime **Q**, **integridade**, **atratividade** e **twins**. Não executa o particionador.

### `eval_nmi` — NMI face ao ground truth

```text
./eval_nmi ground_truth.txt particao.txt
```

Compara dois ficheiros com o **mesmo número de vértices** (`load_partition`): formato duas colunas (`índice comunidade`) ou formato legado uma coluna por linha. Calcula a informação mútua \(I(X;Y)\) e as entropias \(H(X)\), \(H(Y)\) (logaritmo natural) e imprime o **NMI** normalizado pela **média das entropias**:

\[
\text{NMI} = \frac{I(X;Y)}{(H(X)+H(Y))/2} = \frac{2\,I(X;Y)}{H(X)+H(Y)}
\]

Se \(H(X)+H(Y)=0\) (ambas as partições constantes), define-se NMI = 1. Os rótulos são **comprimidos** para \(0..K-1\) em cada ficheiro (equivalente por reetiquetagem).

---

## Fluxo do particionador (`partition_by_triangles`)

Implementação em `partitioner.c` / `partitioner.h`. Resumo:

1. **Leitura do grafo** — arestas únicas, remapeamento para vértices densos `0 … V-1`, listas de adjacência ordenadas (para triângulos e refinamento).
2. **Contagem de triângulos por vértice** — participação em triângulos (cada triângulo conta para os três vértices).
3. **Fase gulosa** — ordem decrescente de participação em triângulos; cada semente livre **com** triângulos abre uma comunidade com **fecho triangular**. Vértices sem triângulos ficam sem rótulo (`-1` interno até gravar `Fase1.txt`).
4. **2-core** — remoção iterativa de vértices com grau &lt; 2 no subgrafo induzido restante. **Fora do 2-core:** `community = -1`, excluídos das etapas 2–4 (não entram no refino de bordas nem nas fusões). Resumo `2-core: x / n` no terminal.
5. **Etapa 1 (métricas)** — opcional `Fase1.txt` (com `--debug`); órfãos e fora do 2-core ficam em `-1`. Métricas no terminal (modo debug) usam só vértices já rotulados na gulosa.
6. **Etapa 2 — órfãos de triângulo** — maximizar **twins** entre todas as comunidades existentes; ordem por fronteira dinâmica (menos vizinhos sem rótulo primeiro).
7. **Etapas 3 e 4** — em cada **volta**: Etapa 3 (refino de bordas, twins, destinos limitados às comunidades dos vizinhos diretos e só nós de fronteira tocando **comunidades afetadas**) → Etapa 4 (lote de fusões disjuntas selecionado por **T_in** vs **T_cross** sobre um único snapshot). As comunidades absorventes semeiam o refino seguinte. Repete enquanto houver **migração na Etapa 3 ou fusão na Etapa 4** (até 512 voltas).
8. **Gravação intermédia** — com `output_dir` e `--debug`: `fase3_loopNN` quando a Etapa 3 migra (e na volta 01); `fase4_loopNN` após cada fusão na Etapa 4.
9. **Etapa final — fora do 2-core** — cada vértice com `community < 0` é atribuído à comunidade que maximiza twins entre todas as comunidades existentes (mesma ordem por fronteira).
10. **Saída final** — `partitions.txt` com a partição completa; `optim` imprime **Q** e **twins** sobre essa partição.

No fim, `optim` usa `compute_graph_stats` + `objective_metrics` para as métricas finais no terminal (após o passo 9).

---

## Métricas (`objective.c` / `objective.h`)

- **Modularidade Q** — definida clássica a partir de arestas internas e graus por comunidade.
- **Integridade σ** e **atratividade τ** — conforme `objective.c` (integridade: eficiência global de Latora–Marchiori \(E_k\) no subgrafo induzido de cada comunidade, agregada como \(\sigma = \frac{1}{n}\sum_k n_k E_k\); atratividade: matriz **`tvk`** — intensidade triangular por vértice e comunidade —, engajamento **η** = \(t_{v,k}/(t_{v,k}+t_v^{\max})\) com \(t_v^{\max}=\max_{i\neq k}t_{v,i}\)).
- **Twins** — σ·τ.

A insularidade não é uma métrica numérica. Na Etapa 4, ela atua como filtro de fusão ao comparar **T_in** da comunidade menor com **T_cross** (triângulos com vértices apenas nas duas comunidades). O `Fase4_debug.txt` regista pares, tamanhos, T_in, T_cross e a decisão.

---

## Descrição dos ficheiros fonte

| Ficheiro | Função |
|----------|--------|
| `partitioner.c` | Núcleo: grafo denso (`graph_load`), adjacências, triângulos, fases 1–4, `save_partition`, `partition_by_triangles`. |
| `partitioner.h` | API pública do particionador. |
| `graph_stats.c` | `compute_graph_stats`: mesmo grafo denso que o particionador; graus, `dvk`, arestas internas/corte, `inter_edges`, **triângulos internos e cruzados por par de comunidades**. |
| `graph_stats.h` | Estrutura `GraphStats` e protótipos. |
| `objective.c` | Q, σ, τ e twins. |
| `objective.h` | Declarações das funções objetivo. |
| `reader.c` | `load_partition` / `free_partition` — formato duas colunas ou legado (uma coluna); ver `CHANGELOG.md`. |
| `graph_load.c` | Leitura de arestas com remapeamento para índices densos `0 … V−1`; opcionalmente grava `vertex_ids.txt`. |
| `reader.h` | Tipo `Partition`. |
| `optim.c` | `main`: corre o particionador e imprime métricas finais. |
| `sim.c` | `main`: avalia partição existente. |
| `eval_nmi.c` | `main`: NMI entre ground truth e partição (média das entropias no denominador). |
| `conversor.c` | Utilitário: converte `edges.txt` texto para binário (pares de inteiros em sequência). |
| `generator.c` | Gera grafo sintético “anel de cliques” em `edges.txt` / `communities.txt` no diretório atual. |
| `plot_partition.py` | Visualização: mesmos formatos de partição que `load_partition`; se existir `vertex_ids.txt`, nós com IDs originais. |
| `run_optim_plots.sh` | Chama `optim` + `plot_partition.py` para `Fase1`, `Fase2` e `partitions`. |
| `Makefile` | Compila `sim`, `optim` e `eval_nmi` (com `graph_load.o`, `reader.o` onde aplicável). |
| `CHANGELOG.md` | Registo das mudanças de formato e pipeline (densificação, partições, compatibilidade). |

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
