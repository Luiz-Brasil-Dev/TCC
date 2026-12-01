# Prioridade 4 — Leiden com o twins como função objetivo

**Pedido da ata:** testar o Leiden usando o twins, seguido do filtro da insularidade. O autor esclareceu que é um **estudo à parte**, não uma mudança no particionador: implementar o Leiden com twins como objetivo e comparar com o nosso método, para ter mais uma referência no TCC.

**Resposta curta:**

1. **Partindo de vértices isolados**, como o Leiden faz normalmente, ele não sai do lugar: o twins é 0 em toda a vizinhança da partição inicial.
2. **Partindo do fecho triangular** (a nossa Etapa 1), ele sempre chega a um twins maior que o do nosso pipeline. O efeito no AMI depende do conjunto:
   - **nos benchmarks pequenos, o AMI é menor** (0,576 contra 0,609);
   - **nos grafos reais, o AMI é maior** e passa o Leiden com modularidade. Com o filtro I4: 0,525 contra 0,519 do Leiden e 0,504 do nosso com a Etapa 6.
3. **Sem filtro, ele funde as cliques dos anéis** (limite de resolução); **com o filtro I6, acerta todas**.
4. **O custo é alto:** de 15 a 70 vezes o do nosso pipeline nos grafos com mais de 80 mil arestas (AmazonComputers: 8.665 s contra 418 s).

## 1. O algoritmo de Leiden

O Leiden (Traag, Waltman e van Eck, 2019) repete três fases:

1. **Movimento local:** os vértices são visitados numa fila em ordem aleatória. Cada vértice vai para a comunidade vizinha (ou uma vazia) de maior ganho, se o ganho for positivo. Os vizinhos que ficaram em outra comunidade voltam para a fila.
2. **Refinamento:** dentro de cada comunidade, os vértices recomeçam isolados e se juntam a subcomunidades vizinhas da mesma comunidade. Isso garante comunidades conexas e permite dividir o que o movimento local juntou mal.
3. **Agregação:** cada subcomunidade refinada vira um nó de um grafo menor, e as fases se repetem nesse grafo. Termina quando cada nó já é a sua própria comunidade.

## 2. O que muda ao trocar a modularidade pelo twins

A implementação está em `leiden_twins.c` (DEC-041), chamada pelo `optim` com `--leiden-twins` no lugar das Etapas 2–6:

| Ponto | Leiden com modularidade | Leiden com twins (nesta implementação) |
|---|---|---|
| Ganho de um movimento | O(1), com graus e arestas do grafo agregado | move o bloco de vértices na estrutura incremental do twins e desfaz, porque τ depende dos triângulos de cada vértice do grafo original |
| Nó agregado | um vértice do grafo agregado, com pesos | o conjunto de vértices originais que ele representa |
| Condições de "bem conectado" do refinamento | dependem da resolução γ | o twins não tem γ; ficam com γ = 0 (só junta nós ligados por aresta) |
| Escolha no refinamento | aleatória, com probabilidade proporcional a exp(ganho/θ) | θ → 0: o maior ganho ≥ 0, com empates sorteados |
| Parada | sem melhoria | iterações completas até o twins parar de subir (máximo 50) |

**Partição inicial:** a da nossa Etapa 1. Com `--P2`, todos os vértices isolados (o Leiden padrão). Com `--P1`, o fecho triangular, e os vértices sem triângulo isolados.

**Filtro de insularidade (`--leiden-twins-filtro`):** a partir do primeiro nível de agregação, um nó agregado só pode entrar numa comunidade não vazia se o par (nó, comunidade) passar no critério da insularidade:

- **I4:** 2m·e − vol·vol > 0;
- **I6:** o critério da I4 e pelo menos um triângulo cruzado.

No nível 0 (vértices individuais) não há filtro, como na nossa Etapa 3.

**Variantes rodadas** (sempre S3):

- A3 e A4 partindo da P1;
- A3 partindo de todos os vértices isolados;
- A3 e A4 com filtro I6 e A3 com filtro I4.

Nos grafos pequenos, também 5 sementes adicionais da ordem aleatória.

**Verificação:**

- Com `GRAPH_STATS_SELF_CHECK=1`, o twins mantido pelo Leiden é comparado com uma reconstrução completa no fim de cada iteração.
- 70 execuções sob ASan/UBSan, com 0 falhas.
- O modo sem as matrizes K×K, criado para este estudo, não muda nenhuma partição nem métrica do método (`chk_p4_s12` = `chk_r1_s12`, 576/576; `chk_p4_s3` = `chk_r1_s3`, 320/320).

## 3. Achado 1: partindo de vértices isolados, o Leiden-twins não se move

Em todos os 52 grafos pequenos, o Leiden-twins partindo de vértices isolados termina na primeira passada com a partição inicial (K = n, AMI = 0). O motivo é o mesmo da P2 ([p3_chute_singletons.md](p3_chute_singletons.md)):

- τ = 0 enquanto nenhuma comunidade tem triângulo interno;
- mover um vértice isolado para junto de outro forma no máximo um par, que também não tem triângulo;
- o ganho de twins de todo movimento é exatamente 0, e o movimento local só aceita ganho positivo.

Com a modularidade, o primeiro movimento já tem ganho positivo, porque ela só olha arestas. **O twins precisa de uma semente com triângulos**, e o fecho triangular é essa semente.

## 4. Achado 2: partindo do fecho triangular

### Benchmarks pequenos

| Método | 8 principais | 4 anéis (F1, F1b, F1d, F2) | 9 anéis sem triângulo |
|---|--:|--:|--:|
| Nosso P1A3I4S3 | **0,609** | 0,762 | 0,751 |
| Nosso P1A3I4S3 + Etapa 6 | **0,622** | 0,764 | 0,779 |
| Nosso P1A3I6S3 | 0,604 | **0,995** | **1,000** |
| Leiden-twins A3 | 0,576 | 0,785 | 0,759 |
| Leiden-twins A3, média de 5 sementes | 0,584 ± 0,008 | 0,783 ± 0,004 | 0,759 ± 0,004 |
| Leiden-twins A4 | 0,573 | 0,798 | 0,782 |
| Leiden-twins A3 + filtro I4 | 0,566 | 0,798 | 0,797 |
| Leiden-twins A3 + filtro I6 | 0,569 | **0,995** | **1,000** |
| Leiden-twins A3 + filtro I6, 5 sementes | 0,589 ± 0,007 | 0,995 ± 0,000 | 1,000 ± 0,000 |
| Leiden-twins A3, partindo de isolados | 0,000 | 0,000 | 0,000 |

Para comparação, nos 8 principais: Leiden com modularidade 0,584 e o híbrido nosso + Leiden 0,591 (INV-005).

**O Leiden-twins otimiza melhor, mas acerta menos.** Com o mesmo objetivo (A3, S3), o twins final do Leiden-twins é maior que o do nosso P1A3I4S3:

- em 6 dos 8 benchmarks principais;
- em 7 dos 9 anéis sem triângulo.

Mesmo assim, o AMI é menor nos principais:

| Grafo | Nosso A3I4: AMI (twins) | Leiden-twins A3: AMI (twins, K) |
|---|--:|--:|
| Karate | **1,000** (0,3355) | 0,923 (0,3469, K = 3) |
| Football | **0,855** (0,4924) | 0,780 (0,5085, K = 8) |
| Dolphins | **0,568** (0,4775) | 0,481 (0,4672, K = 4) |
| Polbooks | 0,540 (0,4782) | 0,540 (0,4782, K = 4) |
| LFR1 | **0,959** (0,6836) | 0,914 (0,6840, K = 7) |
| LFR2 | 0,477 (0,2361) | **0,504** (0,2396, K = 9) |
| LFR3 | **0,352** (0,2987) | 0,341 (0,3117, K = 7) |
| LFR4 | **0,125** (0,2131) | 0,123 (0,2289, K = 7) |

No Karate e no Football, o Leiden-twins encontra partições com twins mais alto e mais distantes do ground truth. Isso confirma o que a INV-003 e a INV-005 já indicavam: **o máximo do twins não coincide com a partição verdadeira**. Uma busca mais forte sobre o mesmo objetivo não melhora o resultado. O que o nosso pipeline acrescenta (a ordem das etapas e, sobretudo, o filtro de insularidade nas fusões) é parte do método, não só um otimizador mais fraco.

### Anéis de cliques

Sem filtro, o Leiden-twins funde cliques vizinhas (F1: K = 14 em vez de 24), porque o twins com S3 tem termo nulo e, como a modularidade, sofre do limite de resolução. É o mesmo resultado da R2 da Etapa 6 (DEC-040). Com o filtro I6 nos nós agregados, as cliques ficam separadas em todos os anéis.

## 5. Resultados nos grafos reais

AMI (K entre parênteses). Rodadas `p4_lt_reais` e `p4_ltf_reais`, 3 execuções em paralelo, limite de 4 h por execução.

| Grafo | Nosso A3I4 | Nosso A3I4 + Etapa 6 | Leiden-twins A3 | Leiden-twins A4 | Leiden-twins A3 + filtro I4 | Leiden-twins A3 + filtro I6 | Leiden (Q) |
|---|--:|--:|--:|--:|--:|--:|--:|
| Cora | 0,450 | 0,464 | **0,480** (28) | 0,462 | 0,480 (29) | 0,415 | 0,473 |
| LastFMAsia | 0,630 | 0,634 | **0,647** (18) | 0,621 | 0,647 (25) | 0,625 | 0,624 |
| PubMed | 0,190 | 0,205 | 0,205 (71) | 0,197 | **0,213** (68) | 0,181 | 0,204 |
| CoauthorCS | 0,568 | 0,576 | **0,621** (67) | 0,591 | 0,617 (63) | 0,588 | 0,605 |
| AmazonPhoto | 0,629 | 0,629 | 0,667 (20) | 0,690 | 0,661 (23) | 0,658 | **0,698** |
| CoauthorPhysics | 0,457 | 0,470 | não terminou em 4 h | **0,515** | 0,510 (78) | 0,485 | 0,485 |
| AmazonComputers | 0,535 | 0,547 | 0,543 (41) | **0,553** | 0,547 (44) | 0,552 | 0,542 |
| **Média dos 7** | 0,494 | 0,504 | — | 0,518 | **0,525** | 0,501 | 0,519 |
| Média dos 6 sem CoauthorPhysics | 0,500 | 0,509 | **0,527** | 0,519 | 0,527 | 0,504 | 0,524 |

**Tempo total nos 7 grafos:**

| Método | Tempo total | Maior execução |
|---|--:|---|
| Nosso A3I4 | 588 s | |
| Nosso A3I4 + Etapa 6 | 1.273 s | |
| Nosso A4I4 | 83 s | |
| Leiden-twins A4 | 4.429 s | AmazonComputers 1.428 s, CoauthorPhysics 2.293 s |
| Leiden-twins A3 + filtro I4 | 18.524 s | AmazonComputers 8.665 s, CoauthorPhysics 8.888 s |
| Leiden-twins A3, sem filtro | mais de 4 h só no CoauthorPhysics | |
| Leiden (Q) | 18 s | |

**Nos reais, a busca mais forte compensa.** O Leiden-twins chega a um twins maior que o do nosso pipeline nos 6 grafos em que terminou (por exemplo, CoauthorCS 0,674 contra 0,645) e o AMI acompanha. É o que a INV-005 indicava: nos grafos reais, o twins já prefere partições melhores que a nossa, e o que faltava era busca. Nos benchmarks pequenos acontece o contrário (Seção 4): lá o máximo do twins se afasta do ground truth.

**O filtro I4 não atrapalha nos reais** (0,527 com e sem filtro nos 6 grafos comparáveis) e evita a execução sem fim no CoauthorPhysics. O filtro I6 custa AMI nos reais (0,501), como a I6 no nosso pipeline (0,487 contra 0,494): ela recusa fusões de comunidades ligadas sem triângulo.

## 6. Conclusões para o texto

1. **Com o twins, o Leiden precisa de uma partição inicial com triângulos.** Partindo de vértices isolados, o twins não tem gradiente. É o argumento formal para a Etapa 1 do nosso método.
2. **O objetivo twins é competitivo com a modularidade quando bem otimizado.** Com a busca do Leiden e o filtro I4, o twins passa o Leiden com modularidade nos 7 grafos reais (0,525 contra 0,519). É o resultado mais forte a favor da função objetivo até agora. O preço é o tempo: horas nos grafos densos, contra segundos do Leiden.
3. **Nos benchmarks pequenos, otimizar mais o twins piora o AMI.** O nosso pipeline, com o filtro de insularidade nas fusões, é melhor ali (0,609 contra 0,576). O máximo do twins não coincide com o ground truth em grafos pequenos com poucas comunidades grandes.
4. **O filtro de insularidade protege do limite de resolução também dentro do Leiden.** Com o filtro I6, todos os anéis são recuperados.
5. **Para o método principal**, a lacuna para o Leiden nos reais é de busca, não de objetivo. O caminho barato já testado é a Etapa 6 (0,504). Um meio-termo seria usar o Leiden-twins A4 + filtro como refino só nos grafos em que o custo é aceitável. Fica como decisão do autor, junto com as Pendências 13 e 14.

## Reprodução

```bash
T=".venv/bin/python scripts/tcc.py"
G43="$(cat results/fila_i45/g43.txt),aneis_st"
$T run --rodada p4_lt_base  --grafos "$G43" --variantes P1A3I4S3,P1A4I4S3,P2A3I4S3 -j 4 --optim-args=--leiden-twins
$T run --rodada p4_ltf_base --grafos "$G43" --variantes P1A3I4S3,P1A3I6S3,P1A4I6S3 -j 4 --optim-args=--leiden-twins-filtro
$T run --rodada p4_lt_base_s1 --grafos "$G43" --variantes P1A3I4S3 -j 4 "--optim-args=--leiden-twins --semente=1"   # s1…s5
.venv/bin/python results/investigacao_leiden_twins/compara.py pequenos   # e: reais
```

No modo Leiden-twins, o eixo I do código da variante só é usado pelo filtro (`--leiden-twins-filtro`); sem filtro, P1A3I4S3 e P1A3I6S3 são a mesma execução.
