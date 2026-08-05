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
- **`--debug` / `-d`:** diagnóstico no terminal, `Fase1.txt` / `Fase2.txt`, `Fase1_debug.txt` / `Fase2_debug.txt`, checkpoints `fase3_loop*` / `fase4_loop*`, `Fase3_debug.txt`, `Fase4_debug.txt`, PNGs e NMI (se existir ground truth).

No fim, o programa imprime **modularidade Q** e **twins (σ·τ)** sobre a partição **final** (incluindo vértices antes fora do 2-core), via `objective.c`.

## Formato da partição

- **Gravação pelo `optim`:** cada linha **`índice_denso comunidade`** (índice interno `0 … V−1`, cada índice uma vez na saída). Ver **`vertex_ids.txt`** para mapear índice → ID original nas arestas.
- **Leitura** (`load_partition` em `reader.c`, `sim`, `eval_nmi`): o mesmo formato **ou** o formato **legado** (uma comunidade por linha, ordem = vértice `0, 1, …`). Ver [`CHANGELOG.md`](CHANGELOG.md).
- Na partição final, comunidades são inteiro ≥ 0 (exceto `-1` nas fases intermédias onde aplicável).
- **`Fase1.txt`:** pode conter **`-1`** onde ainda não há comunidade (órfãos da gulosa e **fora do 2-core**).

## Funções objetivo (`objective.c`)

| Nome | Fórmula (conceito) | Uso no particionador |
|------|---------------------|----------------------|
| **twins** | σ · τ | Etapa 2 e etapa final: todas as comunidades; Etapa 3: somente comunidades dos vizinhos diretos |

- **σ (integridade)** e **τ (atratividade):** a partir de `GraphStats` (eficiência global \(E_k\) por comunidade via caminhos mínimos no subgrafo induzido; **`tvk`** [intensidade triangular por vértice e comunidade] para τ, etc.).
- **Insularidade:** filtro de fusão da Etapa 4, baseado na comparação entre T_in e T_cross; não produz valor numérico.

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

- Para cada órfão ainda com `-1`, testam-se todas as comunidades existentes e escolhe-se a que **maximiza twins** (σ·τ global).
- **Ordem de processamento:** fronteira dinâmica — primeiro órfãos com **menos vizinhos ainda sem rótulo** (`community < 0`); empate por **mais vizinhos já atribuídos**; empate por índice. Após cada atribuição, os contadores dos vizinhos pendentes são atualizados.

### 6. Ciclo Etapa 3 ↔ Etapa 4 (até convergência)

Repete-se enquanto, numa **volta completa**, houver mudança na Etapa 3 **ou** ao menos uma fusão na Etapa 4 (limite externo: **512 voltas**). Em cada volta corre-se primeiro a Etapa 3 até à estabilidade local e, em seguida, a Etapa 4 aplica um **lote de fusões disjuntas**. Assim, comunidades independentes podem ser fundidas na mesma volta, mas uma comunidade não participa de duas fusões sem que antes ocorra uma nova etapa de refino de bordas.

#### Etapa 3 — refino de bordas (twins)

- Só **vértices de fronteira** (vizinho noutra comunidade); excluídos 2-core não participam.
- **Área de atuação:** candidatos devem tocar alguma **comunidade afetada** (comunidade própria ou de algum vizinho). Na **primeira rodada externa**, todas as comunidades estão afetadas; após um lote da Etapa 4, todas as comunidades que absorveram outra (já pós-`relabel_compact`) semeiam a próxima rodada; sem fusão, não há nova semente externa.
- **Varreduras internas:** usa-se um snapshot das afetadas; cada migração marca a **comunidade de origem** para a varredura interna seguinte (propagação local até estabilizar).
- Candidatos a comunidade destino: somente as comunidades dos vizinhos diretos do vértice.
- Para cada candidato, testa-se mudar de comunidade se **twins** global aumenta; várias **varreduras** até estabilizar (limite `4n` varreduras por chamada à Etapa 3).
- **Cache do objetivo-base:** σ, τ e twins da partição corrente são calculados uma vez e reutilizados ao avaliar o próximo vértice. Quando ocorre uma migração, o cache passa diretamente a guardar os valores da candidatura vencedora; quando o vértice permanece onde estava, o cache continua válido. Isso elimina uma reconstrução redundante de `GraphStats` por vértice sem alterar as decisões do algoritmo.

#### Etapa 4 — filtro de insularidade com emparelhamento disjunto

- No início da chamada, `refine_insularity_community_merges` produz um **único snapshot estatístico** da partição após o refino de bordas.
- Para cada par `(k,j)` **com aresta** entre comunidades, define-se `from` / `into` pela **menor cardinalidade** (empate: menor índice de comunidade).
- Compara-se **T_in(from)** (triângulos internos da menor) com **T_cross(from, into)** (triângulos com vértices apenas em `from` ∪ `into`). O par entra na lista congelada de candidatos quando **T_in < T_cross**.
- Os candidatos são ordenados por **T_cross − T_in** decrescente; empates são resolvidos deterministicamente pelos rótulos `from` e `into`.
- A seleção percorre essa ordem e aceita o par somente se nenhuma das duas comunidades já tiver sido utilizada no lote. Logo, cada comunidade participa de **no máximo uma fusão por chamada**.
- O lote não descobre nem admite novos candidatos depois da primeira análise. Como as fusões aceitas são disjuntas, cada condição aprovada permanece independente das demais; qualquer nova possibilidade estrutural aguarda o refino de bordas da volta seguinte.
- Todas as fusões selecionadas são aplicadas mantendo temporariamente os rótulos antigos. Ao final, executa-se **uma única compactação** dos rótulos, e todas as comunidades absorventes são marcadas como afetadas para a próxima Etapa 3.

### 7. Checkpoints `fase3_loopNN` / `fase4_loopNN`

- **`fase3_loop01`**: sempre após a primeira volta da Etapa 3; **`fase3_loopNN`** seguintes só se houve migração de borda nessa volta.
- **`fase4_loopNN`**: após cada chamada da Etapa 4 em que ocorreu **pelo menos uma fusão do lote** (`NN` = número da chamada à Etapa 4).

### 8. Etapa final — fora do 2-core

- Cada vértice com `community < 0` é atribuído à comunidade que maximiza **twins** entre todas as comunidades existentes.
- Usa a mesma **ordem por fronteira dinâmica** da Etapa 2.

### 9. Ficheiros finais

- **`partitions.txt`**: partição **completa** após o passo 8.

## Ficheiros de saída (`output_dir`)

| Ficheiro | Conteúdo |
|----------|------------|
| `vertex_ids.txt` | Linha `i` = ID original do vértice denso `i` (uma vez por execução com saída; sobrescrito em cada checkpoint que grava partição). |
| `Fase1.txt` | Gulosa + 2-core (`-1` onde aplicável); só com `--debug`. |
| `Fase1_debug.txt` | Com `--debug`: triângulos por vértice (ordem gulosa), rótulo pós-2-core e resumo (órfãos, fora do 2-core). |
| `Fase2.txt` | Após órfãos de triângulo (twins entre todas as comunidades); só com `--debug`. |
| `Fase2_debug.txt` | Com `--debug`: σ, τ e twins por candidatura de cada órfão; comunidade escolhida. |
| `fase3_loopNN.txt` / `.png` | Com `--debug`: após Etapa 3 com migração na volta `NN` (sempre `fase3_loop01` na primeira volta) |
| `fase4_loopNN.txt` / `.png` | Com `--debug`: após cada lote não vazio de fusões disjuntas na Etapa 4 (`NN` = índice da chamada) |
| `partitions.txt` | Partição completa (inclui antigos `-1` do 2-core até à atribuição final); formato `índice_denso comunidade`. |
| `Fase3_debug.txt` | Com `--debug`: refino de bordas (nós **0…n-1**, σ, τ e twins por candidatura; `[MIGRAÇÃO]` só se migrou; comunidades afetadas por varredura interna) |
| `Fase4_debug.txt` | Com `--debug`: snapshot dos pares, T_in, T_cross, margem, seleção disjunta e fusões aplicadas |

## Avaliação externa

O programa **`sim`** lê uma partição gravada e imprime Q, integridade, atratividade e twins, sem rerodar o particionador.

---

## Alterações ao pipeline

Registo detalhado (formatos, densificação, compatibilidade): [`CHANGELOG.md`](CHANGELOG.md).

---

*Documento alinhado ao código em `partitioner.c`, `objective.c`, `graph_stats.c` e `graph_load.c`.*
