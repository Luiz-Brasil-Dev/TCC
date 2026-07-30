# Particionador por triângulos

Resumo do pipeline em `partitioner.c`, exposto por `partition_by_triangles()` em `partitioner.h`. O executável de referência é o **`optim`** (`optim.c`).

## Grafo denso na entrada (`graph_load`)

Os IDs nos ficheiros de arestas podem ser **quaisquer inteiros não negativos** (não precisam de ser `0 … n−1` contíguos). O módulo `graph_load` recolhe os vértices distintos, ordena-os e renumera internamente para `0 … V−1`. O ficheiro **`vertex_ids.txt`** no diretório de saída (quando o `optim` grava ficheiros) lista, na linha `i`, o **ID original** do vértice de índice denso `i`. Detalhes e histórico: [`CHANGELOG.md`](CHANGELOG.md).

## Entrada e execução

```text
./optim edges.txt diretorio_saida/ [--debug|-d]
```

- **Primeiro argumento:** ficheiro de arestas (texto: um par `u v` por linha; ou `.bin` com pares `int32_t`, como em `graph_stats.c`). Os valores são IDs do dataset; o remapeamento denso é interno.
- **Segundo argumento:** diretório de saída (criado se não existir). Pode ser omitido em chamadas programáticas (`output_dir = NULL`).
- **`--debug` / `-d`:** diagnóstico no terminal, `Fase1.txt` / `Fase2.txt`, checkpoints `fase3_loop*` / `fase4_loop*`, `Fase3_debug.txt`, `Fase4_debug.txt`, PNGs e NMI (se existir ground truth).

No fim, o programa imprime **modularidade Q**, **twins (σ·τ)** e **triplete (σ·τ·ι)** sobre a partição **final** (incluindo vértices antes fora do 2-core), via `objective.c`.

## Formato da partição

- **Gravação pelo `optim`:** cada linha **`índice_denso comunidade`** (índice interno `0 … V−1`, cada índice uma vez na saída). Ver **`vertex_ids.txt`** para mapear índice → ID original nas arestas.
- **Leitura** (`load_partition` em `reader.c`, `sim`, `eval_nmi`): o mesmo formato **ou** o formato **legado** (uma comunidade por linha, ordem = vértice `0, 1, …`). Ver [`CHANGELOG.md`](CHANGELOG.md).
- Na partição final, comunidades são inteiro ≥ 0 (exceto `-1` nas fases intermédias onde aplicável).
- **`Fase1.txt`:** pode conter **`-1`** onde ainda não há comunidade (órfãos da gulosa e **fora do 2-core**).

## Funções objetivo (`objective.c`)

| Nome | Fórmula (conceito) | Uso no particionador |
|------|---------------------|----------------------|
| **twins** | σ · τ | Etapa 2 (órfãos: comunidades dos vizinhos), Etapa 3 (bordas: vizinhos), etapa final (fora do 2-core: vizinhos + fallback) |
| **triplete** | σ · τ · ι | Diagnóstico; Etapa 4 usa critério em triângulos (ver abaixo), não maximiza triplete diretamente |

- **σ (integridade)** e **τ (atratividade):** a partir de `GraphStats` (arestas internas, tamanhos, **`tvk`** [intensidade triangular por vértice e comunidade] para τ, etc.).
- **ι (insularidade):** `insularity()` — média de termos ψ por par de comunidades (menor vs maior: T_in vs E_x).

## Etapas do algoritmo

### 1. Grafo e triângulos

- Lê arestas, remove laços e duplicatas, constrói adjacências ordenadas.
- Conta em quantos triângulos cada vértice participa e ordena por essa contagem (maior primeiro).

### 2. Fase gulosa (sementes por triângulos)

- Percorre a ordem; cada vértice ainda **sem comunidade** e com **pelo menos um triângulo** abre uma nova comunidade.
- Marca o **fecho triangular** da semente (vértices que com ela formam triângulos).
- Vértices **sem triângulos** são **órfãos de triângulo** (ficam sem rótulo até `Fase1.txt`).

### 3. 2-core

- Calcula o **2-núcleo**: remove-se iterativamente vértices com grau &lt; 2 no subgrafo restante.
- **Fora do 2-core:** `community = -1`; **não** entram na Etapa 2, 3 nem 4 (nem no refino de bordas). Permanecem `-1` até à **etapa final**.

### 4. Etapa 1 — métricas e `Fase1.txt`

- Se houver `output_dir` e **modo debug**, grava-se **`Fase1.txt`** (gulosa + 2-core; `-1` onde aplicável).
- Órfãos de triângulo e vértices fora do 2-core permanecem em **`-1`** até à Etapa 2 ou etapa final, respetivamente.
- Métricas impressas no terminal (debug) consideram apenas vértices com `community ≥ 0`.

### 5. Etapa 2 — órfãos de triângulo

- Para cada órfão ainda com `-1`, testam-se apenas as **comunidades dos vizinhos já rotulados** (`community ≥ 0`) e escolhe-se a que **maximiza twins** (σ·τ global).
- **Várias passagens** sobre os órfãos até não haver progresso (propaga atribuição em cadeias de órfãos ligados entre si).
- Se, numa passagem, nenhum vizinho tiver comunidade rotulada, usa-se **fallback**: varredura em todas as comunidades `0 … K−1` (casos raros no fim da ordem de processamento).

### 6. Ciclo Etapa 3 ↔ Etapa 4 (até convergência)

Repete-se enquanto, numa **volta completa**, houver mudança na Etapa 3 **ou** fusão na Etapa 4 (limite externo: **512 voltas**). Em cada volta corre-se **primeiro** a Etapa 3 e **depois** a Etapa 4 (no máximo uma fusão). Isto permite várias fusões seguidas na Etapa 4 **sem** exigir nova migração de borda entre elas — necessário quando só se funde **uma** comunidade por chamada.

#### Etapa 3 — refino de bordas (twins)

- Só **vértices de fronteira** (vizinho noutra comunidade); excluídos 2-core não participam.
- Candidatos a comunidade: apenas **comunidades de vizinhos** (aresta direta), não todo `0 … K−1`.
- Para cada um, testa-se mudar de comunidade se **twins** global aumenta; várias **varreduras** até estabilizar (limite `4n` varreduras por chamada à Etapa 3).

#### Etapa 4 — fusões por insularidade (nível de comunidade)

- `refine_insularity_community_merges`: para cada par `(k,j)` **com aresta** entre comunidades, define-se `from` / `into` pela **menor cardinalidade** (empate: menor índice de comunidade).
- Compara-se **T_in(from)** (triângulos internos da menor) com **T_cross(from, into)** (triângulos com vértices apenas em `from` ∪ `into`).
- Se **T_in < T_cross** e há aresta entre as comunidades, o par é **candidato**; escolhe-se o candidato com maior **T_cross − T_in** e funde-se `from` em `into`, depois **`relabel_compact`**.
- **Uma fusão** por chamada à Etapa 4.
- Cada decisão usa `compute_graph_stats` sobre a partição atual.

### 7. Checkpoints `fase3_loopNN` / `fase4_loopNN`

- **`fase3_loop01`**: sempre após a primeira volta da Etapa 3; **`fase3_loopNN`** seguintes só se houve migração de borda nessa volta.
- **`fase4_loopNN`**: após cada volta da Etapa 4 em que ocorreu **pelo menos uma fusão** (`NN` = número da chamada à Etapa 4).

### 8. Etapa final — fora do 2-core

- Cada vértice com `community < 0`: primeiro **twins** entre comunidades dos vizinhos; se não houver candidato, **varredura completa** (mesma política da Etapa 2).

### 9. Ficheiros finais

- **`partitions.txt`**: partição **completa** após o passo 8.

## Ficheiros de saída (`output_dir`)

| Ficheiro | Conteúdo |
|----------|------------|
| `vertex_ids.txt` | Linha `i` = ID original do vértice denso `i` (uma vez por execução com saída; sobrescrito em cada checkpoint que grava partição). |
| `Fase1.txt` | Gulosa + 2-core (`-1` onde aplicável); só com `--debug`. |
| `Fase2.txt` | Após órfãos de triângulo (twins entre vizinhos); só com `--debug`. |
| `fase3_loopNN.txt` / `.png` | Com `--debug`: após Etapa 3 com migração na volta `NN` (sempre `fase3_loop01` na primeira volta) |
| `fase4_loopNN.txt` / `.png` | Com `--debug`: após cada fusão na Etapa 4 (`NN` = índice da chamada) |
| `partitions.txt` | Partição completa (inclui antigos `-1` do 2-core até à atribuição final); formato `índice_denso comunidade`. |
| `Fase3_debug.txt` | Com `--debug`: refino de bordas (nós **1…n**, σ, τ e twins por candidatura; `[MIGRAÇÃO]` só se migrou) |
| `Fase4_debug.txt` | Com `--debug`: traço das fusões (pares, T_in, T_cross, decisão) |

## Avaliação externa

O programa **`sim`** lê uma partição gravada e imprime Q, twins e triplete, sem rerodar o particionador.

---

## Alterações ao pipeline

Registo detalhado (formatos, densificação, compatibilidade): [`CHANGELOG.md`](CHANGELOG.md).

---

*Documento alinhado ao código em `partitioner.c`, `objective.c`, `graph_stats.c` e `graph_load.c`.*
