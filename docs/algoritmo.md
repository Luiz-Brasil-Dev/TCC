# Algoritmo do particionador

Descrição do pipeline implementado em `partition_by_triangles()` ([`partitioner.c`](../partitioner.c)), exposto pelo executável `optim`. As fórmulas de cada variante (P, A, I, S) estão em [variantes.md](variantes.md); o pseudocódigo com análise de complexidade está em [pseudocodigo_particionador.md](pseudocodigo_particionador.md).

> **Etapa × Fase.** O código e este documento falam em *Etapas*; os arquivos de debug usam *Fase* com a mesma numeração: `Fase1` = Etapa 1, …, `Fase5_debug.txt` = Etapa 5 (etapa final).

## Visão geral

```
arestas ──► grafo denso ──► Etapa 1: partição inicial (P1|P2) + 2-core
                                   │
                                   ▼
                            Etapa 2: órfãos de triângulo → max twins
                                   │
                                   ▼
                   ┌──► Etapa 3: refino de bordas (max twins, local)
                   │               │
                   │               ▼
                   └─── Etapa 4: fusões por insularidade (I1|I2|I3)
                        (repete enquanto houver migração ou fusão; ≤ 512 voltas)
                                   │
                                   ▼
                  [opcional] Etapa 6: divisão e movimento de blocos → max twins
                             (--refino; intercalada com a Etapa 3; DEC-040)
                                   │
                                   ▼
                            Etapa 5: vértices fora do 2-core → max twins
                                   │
                                   ▼
                            partitions.txt + vertex_ids.txt
```

Função objetivo usada nas Etapas 2, 3, 5 e 6: **twins = σ · τ** (integridade × atratividade, ambas globais). A Etapa 4 não usa twins; usa o filtro de insularidade.

## Etapa 0 — Leitura do grafo

Módulo [`graph_load.c`](../graph_load.c).

- Entrada em texto (pares `u v` por linha, inteiros ≥ 0; linhas iniciadas por `#` são ignoradas) ou binária (`.bin`, pares `int32_t`).
- Laços `u u` e arestas repetidas são descartados; o grafo é simples e não dirigido.
- Os IDs **não** precisam ser contíguos: os vértices distintos são ordenados e renumerados para `0 … n−1` (**índice denso**). Vértices isolados não existem no grafo (só aparecem vértices com pelo menos uma aresta).
- O mapeamento índice denso → ID original é gravado em `vertex_ids.txt` (linha `i` = ID original do vértice `i`).
- Um token inválido (número negativo, texto) interrompe a leitura **com aviso** em stderr.

Em seguida constroem-se graus e listas de adjacência ordenadas (testes de aresta por busca binária) e conta-se em quantos triângulos cada vértice participa (`tri_count`).

## Etapa 1 — Partição inicial e 2-core

### P1 — fecho triangular guloso (default)

1. **Semente:** entre os vértices ainda vivos, o de maior `tri_count` (empate: menor índice).
2. **Fecho triangular:** a semente e todo par de vizinhos vivos `(v, w)` que forma triângulo com ela.
3. O fecho vira uma **nova comunidade** e sai do subgrafo restante; o `tri_count` dos vizinhos vivos é decrementado por delta (cada triângulo destruído).
4. Repete enquanto existir vértice vivo com `tri_count > 0`.

Vértices que sobram sem triângulos são **órfãos de triângulo** (`-1`) até a Etapa 2. Se o grafo não tiver nenhum triângulo, cria-se uma comunidade vazia (`K = 1`) para que as etapas seguintes tenham um destino.

### P2 — singletons no 2-core

Cada vértice do 2-core é a sua própria comunidade. **Atenção:** esta variante degenera nos grafos de teste (ver [variantes.md › Achados](variantes.md#achados-conhecidos-por-variante)).

### 2-core

Remove-se iterativamente todo vértice com grau < 2 no subgrafo restante (pontas, caminhos pendentes). Quem fica **fora do 2-core** recebe `-1` e é **excluído das Etapas 2–4**; só é atribuído na Etapa 5. Motivação: vértices de grau 1 e cadeias não têm estrutura triangular e distorceriam as decisões locais.

Com `--debug`: `Fase1.txt` (partição com `-1`) e `Fase1_debug.txt` (sementes, triângulos por vértice, status órfão/fora do 2-core).

## Etapa 2 — Órfãos de triângulo

Cada órfão (dentro do 2-core, ainda `-1`) é colocado na comunidade, **entre todas as existentes**, que maximiza twins global.

**Ordem por fronteira dinâmica:** processa-se primeiro o órfão com **menos vizinhos ainda sem rótulo** (`gray_nbr`); empate → **mais vizinhos já rotulados**; empate → menor índice. Após cada atribuição, os contadores dos vizinhos pendentes são atualizados. Assim a fronteira do que já está rotulado vai sendo "fechada" de fora para dentro.

**Empates de twins:** vence a comunidade de menor índice (comparação estrita `>`).

Com `--debug`: `Fase2.txt` e `Fase2_debug.txt` (σ, τ e twins de cada candidatura).

## Etapas 3 ↔ 4 — Ciclo de refinamento

Cada **volta** executa a Etapa 3 até estabilizar e depois a Etapa 4. O ciclo termina quando uma volta inteira não tem migração **nem** fusão, ou ao atingir **512 voltas** (aviso em stderr com `--debug`).

### Etapa 3 — Refino de bordas

- **Candidatos:** vértices do 2-core que são **de borda** (algum vizinho com rótulo diferente) e que **tocam uma comunidade afetada** (a própria ou a de algum vizinho).
- **Comunidades afetadas:** na primeira volta, todas; depois de uma Etapa 4 com fusões, as comunidades que **absorveram** outras; se a Etapa 4 não fundiu nada, nenhuma (a volta seguinte só confirma a convergência).
- **Destinos:** apenas as comunidades dos **vizinhos diretos** do vértice.
- **Critério:** o vértice migra para o destino de maior twins se este for **estritamente maior** que o twins atual.
- **Varreduras internas:** fila de candidatos em ordem crescente de índice; uma migração marca a comunidade de origem para a varredura seguinte e insere na fila atual os vizinhos de índice maior que se tornaram candidatos. Limite de `4n` varreduras por chamada.
- **Implementação incremental:** o vértice é destacado uma vez (`-1`), cada destino é testado com delta estrutural e rollback barato da eficiência E_c; o twins da partição corrente é mantido em cache entre vértices.

### Etapa 4 — Fusões por insularidade

- Usa as estatísticas vivas (`GraphStats`) após a Etapa 3.
- **Passagens** até nenhuma fusão. Em cada passagem: comunidades ativas da **menor para a maior** (empate: menor índice); para cada uma, comunidades vizinhas (com aresta de corte) da **maior para a menor**.
- Para o par `(c, nb)`: `from` = a de **menor cardinalidade** (empate: menor índice), `into` = a outra. Aplica-se o critério I1/I2/I3 (tabela em [variantes.md](variantes.md#relação-entre-as-três-insularidades)).
- Na **primeira** aprovação para `c`, funde `from → into` e passa à próxima comunidade da ordem. Várias fusões por chamada (sem matching disjunto); as estatísticas são atualizadas incrementalmente entre fusões.
- No fim da chamada: **compactação** dos rótulos (`0 … K−1`) e reindexação das estatísticas vivas, com E_k recalculado só nas comunidades que absorveram outras (equivalente à reconstrução completa, DEC-029).

Com `--debug`: `Fase3_debug.txt`, `Fase4_debug.txt` e checkpoints `fase3_loopNN.txt/.png` (volta 1 e voltas com migração) e `fase4_loopNN.txt/.png` (chamadas com fusão).

## Etapa 6 — Refino por twins com divisão e movimento de blocos (opcional, `--refino`)

Desligada por omissão; sem a flag, o pipeline é o de DEC-039 bit a bit. Introduzida em DEC-040 para dar ao método a operação que as Etapas 3↔4 não têm: **desfazer uma fusão** ou mover um grupo coeso de vértices de uma vez. A Etapa 3 move um vértice por vez, e um vértice de um bloco coeso que sai sozinho perde os seus triângulos, logo o twins piora e o movimento é recusado; a Etapa 4 só funde. A ideia vem da fase de refinamento do Leiden, mas o critério de aceitação é o **twins**, não a modularidade.

Corre depois do ciclo 3↔4 e antes da Etapa 5. Cada **passagem** percorre as comunidades por índice:

1. **Subcomunidades de C** (só com |C| ≥ 4):
   - **fragmentos:** fecho triangular guloso (regra da P1) no subgrafo induzido por C; vértice sem triângulo dentro de C = fragmento unitário;
   - **aglomeração:** em ordem crescente de tamanho, cada fragmento funde-se com o fragmento vizinho de maior excesso 2m_C·e(i,j) − vol_i·vol_j > 0 (critério da I4 calculado dentro de C, com graus induzidos); passagens até estabilizar.
2. **Testes** a partir da partição corrente, para cada subcomunidade S com |S| ≥ 2:
   - S inteira para uma **comunidade nova** (divisão; não se testa para a maior subcomunidade, que equivale a mover o resto);
   - S inteira para cada **comunidade vizinha** de S;
   - e, se houver de 3 a 17 subcomunidades com |S| ≥ 2, a **divisão completa** de C (todas menos a maior em comunidades novas).
3. Aplica-se o teste de **maior twins**, se for estritamente maior que o atual (um por comunidade e por passagem).

Depois de cada passagem com alterações: compactação dos rótulos e **Etapa 3** com todas as comunidades afetadas. Para quando uma passagem não aplica nada (≤ 32 passagens).

- **Não funde comunidades inteiras:** a maior subcomunidade de C fica sempre em C. Por isso a Etapa 6 não reabre o limite de resolução que a I6 evita (anéis de cliques inalterados).
- **Comunidades novas:** rótulos vazios reservados no fim (crescimento de K pela reindexação de `graph_stats_compact_labels`); os não usados saem na compactação. Em A2/A6, η conta K, logo um rótulo vazio reservado altera ligeiramente o η de vértices sem triângulos na própria comunidade durante a Etapa 6 (o mesmo efeito já existe com comunidades esvaziadas pela Etapa 3).
- **Custo:** cada teste move o bloco e desfaz pelos moves incrementais (O(Σ t_v) por bloco com M7). Diagnóstico por execução em stderr com `PARTITIONER_REFINE_DIAG=1` (passagens, divisões, blocos movidos, testes).
- **R2 (`--refino-fusao`, rejeitada):** permite também mover a comunidade inteira para uma vizinha (fusão guiada por twins). Testada e rejeitada em DEC-040: funde as cliques dos anéis aos pares.

## Etapa 5 — Vértices fora do 2-core (etapa final)

Mesma lógica da Etapa 2 aplicada a todo vértice ainda com `-1`: ordem por fronteira dinâmica e escolha, entre todas as comunidades, da que maximiza twins. Com `--debug`: `Fase5_debug.txt`.

## Saída

- `partitions.txt` — partição completa, uma linha `índice_denso comunidade` por vértice.
- `vertex_ids.txt` — mapeamento para os IDs originais.
- No terminal, o `optim` imprime **Modularity** e **Twins** da partição final (recalculadas do zero a partir do arquivo de arestas).

## Métricas ([`objective.c`](../objective.c))

Notação: `n` = vértices do grafo, `K` = comunidades, `n_k` = tamanho de C_k, `m_k` = arestas internas, `d_k` = soma dos graus.

| Métrica | Definição | Observação |
|---------|-----------|------------|
| Modularidade Q | Σ_k [ m_k/m − (d_k/2m)² ] | Só métrica de relatório; o particionador não a otimiza |
| Integridade σ | (1/n) Σ_k n_k σ_k | σ_k: S1 = eficiência E_k; S2 = densidade 2m_k/(n_k(n_k−1)); 0 se n_k ≤ 1 |
| Atratividade τ | (1/n) Σ_k n_k τ_k, τ_k = média de η_{v,k} em C_k | η conforme A1/A2/A3 |
| Twins | σ · τ | Objetivo das Etapas 2, 3 e 5 |

Durante o pipeline, vértices com `-1` contam em `n` (denominador) mas não pertencem a nenhuma comunidade; arestas e triângulos que os tocam são ignorados. Por isso σ e τ intermediários (Etapas 1–4) ficam abaixo do valor final.

A **insularidade** não é uma métrica numérica: é o filtro de fusão da Etapa 4.

## Mecanismos de verificação interna

| Mecanismo | Como ativar | O que verifica |
|-----------|-------------|----------------|
| `GRAPH_STATS_SELF_CHECK=1` | variável de ambiente no `optim` | σ/τ das estatísticas incrementais vs reconstrução completa (tolerância 1e-9) após Etapas 1, 2, cada Etapa 3 e cada Etapa 4 com fusões |
| `PARTITIONER_GREEDY_SELF_CHECK` | `make asan` (ou `-D…`) | `tri_count` por delta na gulosa P1 vs recontagem |
| `PARTITIONER_MERGE_SELF_CHECK` | `make asan` (ou `-D…`) | todos os campos de `GraphStats` (igualdade exata, incluindo `tvk`) vs reconstrução, após cada fusão e após a compactação da Etapa 4 |
| `scripts/tcc.py run … --todas-variantes` + `compare` | manual | 36 combinações de variantes × grafos, comparação bit a bit entre versões |

## Dependências de ambiente do modo `--debug`

O `optim --debug` chama `./eval_nmi` (NMI, se existir `communities.txt` ao lado de `edges.txt`) e `python3 plot_partition.py` (PNGs) **relativos ao diretório corrente**: rode-o a partir da raiz do repositório.
