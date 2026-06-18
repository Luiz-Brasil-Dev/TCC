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

Ordem: **`./optim`** → **`eval_nmi`** (ground truth vs `partitions.txt` no diretório de saída, se houver ground truth) → **`plot_partition.py`** para `Fase1.png`, `Fase2.png` e `partitions.png` (final; não gera `Fase3.png`/`Fase4.png` — o `optim` já grava `fase3_loopNN.*` / `fase4_loopNN.*`). Ficheiros `Fase3_debug.txt` / `Fase4_debug.txt` são só texto para análise.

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
- `Fase1.txt` grava **`-1`** onde ainda não há comunidade estável: órfãos da gulosa (sem triângulos na fase inicial) **e** vértices **fora do 2-core**. Antes da Etapa 2, atribui-se **0 provisório** só aos órfãos de triângulo (não aos fora do 2-core), para poder calcular métricas na Etapa 1.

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
| `vertex_ids.txt` | Mapeamento índice denso → ID original do vértice nas arestas (linha `i` = ID do vértice interno `i`). |
| `Fase1.txt` | Após gulosa e 2-core (`-1` onde aplicável). |
| `Fase2.txt` | Após órfãos de **triângulo** (twins); fora do 2-core continuam `-1`. |
| `fase3_loopNN.txt` / `.png` | Após cada **Etapa 3** (bordas) no ciclo externo `NN` (01, 02, …). |
| `fase4_loopNN.txt` / `.png` | Após cada **Etapa 4** (fusões) no mesmo ciclo `NN`. O último par cobre o estado antes da atribuição fora do 2-core. |
| `partitions.txt` | Partição **completa** (após atribuir fora do 2-core); usada em NMI / `sim`. |
| `Fase3_debug.txt` | Refino de bordas: por nó de fronteira (rótulo **1…n**), σ, τ e twins por comunidade candidata; `[MIGRAÇÃO]` só quando há mudança de comunidade. |
| `Fase4_debug.txt` | Fusões por insularidade: pares, T_in, E_x, decisão. |

### `sim` — avaliar uma partição existente

```text
./sim edges.txt communities.txt
```

Carrega uma partição já existente (`load_partition`), calcula `GraphStats` e imprime **Q**, **twins** e **triplete**. Não executa o particionador.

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
5. **Etapa 1 (métricas)** — opcional `Fase1.txt`; depois **0 provisório** só para órfãos de **triângulo** (não para fora do 2-core), para imprimir métricas com `GraphStats`.
6. **Etapa 2 — órfãos de triângulo** — para cada um, testar todas as comunidades e fixar a que **maximiza twins** (σ·τ).
7. **Etapas 3 e 4** — primeiro corre-se **uma vez** Etapa 3 → Etapa 4. **Só se** a primeira Etapa 4 fundir comunidades corre-se outra Etapa 3; **se** essa Etapa 3 não migrar nós de borda, passa-se à etapa seguinte (fora do 2-core). **Se** migrou, volta-se a Etapa 4 e repete-se enquanto a última Etapa 4 tiver fundido algo e os limites não forem atingidos (até 512 rondas condicionais). Etapa 3: refino de **bordas** com vizinhos como candidatos a comunidade; Etapa 4: fusões por insularidade (**T_in** da menor vs **E_x** — arestas da menor para vértices da maior em triângulos internos da maior), como em `refine_insularity_community_merges`.
8. **Gravação intermédia** — com `output_dir`, `fase3_loop01` / `fase4_loop01` na passagem inicial; `fase3_loopNN` / `fase4_loopNN` nas rondas extra (partição + métricas + plot); fora do 2-core continua `-1` até a atribuição final.
9. **Etapa final — fora do 2-core** — cada vértice ainda com `community < 0` é atribuído à comunidade que **maximiza twins** (mesma lógica que a Etapa 2).
10. **Saída final** — `partitions.txt` com a partição completa; `optim` imprime **Q**, **twins** e **triplete** sobre essa partição.

No fim, `optim` usa `compute_graph_stats` + `objective_metrics` para as métricas finais no terminal (após o passo 9).

---

## Métricas (`objective.c` / `objective.h`)

- **Modularidade Q** — definida clássica a partir de arestas internas e graus por comunidade.
- **Integridade σ** e **atratividade τ** — conforme `objective.c` (integridade: arestas internas e tamanhos por comunidade; atratividade: matriz **`tvk`** — intensidade triangular por vértice e comunidade —, engajamento **η** e conjunto **H** entre comunidades).
- **Twins** — σ·τ.
- **Triplete** — σ·τ·ι.

A Etapa 4 **não** maximiza explicitamente o triplete: a decisão de fusão compara **T_in** da comunidade menor com **E_x** (arestas da menor para vértices da maior que participam em triângulos internos da maior). σ, τ, ι e triplete aparecem nas métricas no **terminal** por etapa; `Fase4_debug.txt` regista pares, tamanhos, T_in, E_x e SIM/não.

---

## Descrição dos ficheiros fonte

| Ficheiro | Função |
|----------|--------|
| `partitioner.c` | Núcleo: grafo denso (`graph_load`), adjacências, triângulos, fases 1–4, `save_partition`, `partition_by_triangles`. |
| `partitioner.h` | API pública do particionador. |
| `graph_stats.c` | `compute_graph_stats`: mesmo grafo denso que o particionador; graus, `dvk`, arestas internas/corte, `inter_edges`, **triângulos internos e cruzados por par de comunidades**. |
| `graph_stats.h` | Estrutura `GraphStats` e protótipos. |
| `objective.c` | Q, σ, τ, ι, ψ por par, twins, triplete. |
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
