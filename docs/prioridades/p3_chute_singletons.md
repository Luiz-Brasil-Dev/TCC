# Prioridade 3 — Chute inicial com cada vértice isolado

**Pedido da ata:** testar a versão em que o chute inicial é cada vértice isolado (uma comunidade por vértice), em vez do fecho triangular.

**Resposta curta:** funciona só com a insularidade I4. Nos benchmarks pequenos fica abaixo do fecho triangular (AMI médio 0,561 contra 0,609); nos grafos reais fica praticamente empatada (0,495 contra 0,500 em 6 grafos), com custo e memória maiores. Com a I6 nada acontece: o método devolve os vértices isolados. A causa é estrutural: o twins é um produto σ·τ, e τ = 0 enquanto nenhuma comunidade tiver triângulo interno. Partindo de vértices isolados, nenhum movimento de um vértice melhora o twins. Quem constrói as primeiras comunidades é só a Etapa 4. O mesmo bloqueio aparece no Leiden-twins ([p4_leiden_twins.md](p4_leiden_twins.md)).

## 1. Como foi testado

A variante já existia como **P2** (`--P2`): cada vértice do 2-core começa na sua própria comunidade. Os vértices fora do 2-core ficam sem rótulo até a Etapa 5, como na P1. O resto do pipeline é igual. O teste anterior da P2 (2026-10-26) usava as fórmulas antigas (S1/S2, I1–I3). Aqui ela foi refeita com as fórmulas atuais, comparando com a P1 (fecho triangular) nas mesmas variantes:

- A3 e A4 (atratividade);
- I4 e I6 (insularidade);
- S3 (integridade);
- sem e com a Etapa 6 (`--refino`).

## 2. O que se espera, pela definição

Com cada vértice isolado:

1. **Nenhuma comunidade tem triângulo interno**, então t_{v,k} = 0 e η = 0 para todo vértice (A3 e A4), τ = 0 e twins = σ·0 = 0.
2. **Mover um vértice** para a comunidade de um vizinho cria no máximo um par, que também não tem triângulo. O twins continua 0, e as Etapas 2, 3 e 5, que só aceitam melhoria estrita, não movem ninguém.
3. **Só a Etapa 4 pode agir**, e ela não usa o twins:
   - **I4** funde dois vértices ligados por aresta sempre que 2m > d_u·d_v, o que vale para quase todos os pares. Ela aglomera vértices como um método guloso de modularidade, até as comunidades terem triângulos; a partir daí, a Etapa 3 volta a ter o que otimizar.
   - **I6** exige triângulo cruzado entre as duas comunidades. Entre dois vértices isolados, um triângulo nunca tem dois vértices numa comunidade e um na outra, então nenhuma fusão é aprovada. A partição final é a inicial.

## 3. Resultados nos grafos pequenos

**Médias** (rodadas `m7_base43`, `r1_base43`, `p2_base43`, `p2r1_base43`):

| Variante | P1 (fecho triangular) | P2 (isolados) | P1 + Etapa 6 | P2 + Etapa 6 |
|---|--:|--:|--:|--:|
| **8 benchmarks principais** | | | | |
| A3I4S3 | **0,609** (K = 5,9) | 0,561 (K = 5,6) | **0,622** | 0,570 |
| A4I4S3 | 0,572 | 0,529 | 0,587 | 0,546 |
| A3I6S3 | 0,604 | 0,013 (K = 136,8, todos isolados) | 0,617 | 0,013 |
| **4 anéis de cliques (F1, F1b, F1d, F2)** | | | | |
| A3I4S3 | 0,762 | 0,763 | 0,764 | 0,764 |
| A3I6S3 | **0,995** | 0,000 (todos isolados) | 0,995 | 0,000 |

**Por grafo** (AMI; K da P2 entre parênteses):

| Grafo | P1A3I4S3 | P2A3I4S3 | P1A4I4S3 | P2A4I4S3 |
|---|--:|--:|--:|--:|
| Karate | **1,000** | 0,691 (4) | 0,833 | 0,581 (4) |
| Football | **0,855** | 0,733 (6) | 0,844 | 0,718 (6) |
| Dolphins | 0,568 | 0,568 (4) | 0,438 | 0,560 (4) |
| Polbooks | **0,540** | 0,507 (4) | 0,510 | 0,502 (4) |
| LFR1 | 0,959 | **1,000** (8) | 1,000 | 1,000 (8) |
| LFR2 | 0,477 | 0,508 (8) | 0,574 | 0,570 (10) |
| LFR3 | 0,352 | 0,367 (6) | 0,251 | 0,220 (7) |
| LFR4 | 0,125 | 0,117 (5) | 0,127 | 0,080 (6) |

- A P2 perde onde as comunidades verdadeiras são poucas e grandes (Karate e Football, que caem para 4 e 6 comunidades). A aglomeração pela I4 para quando nenhum par tem ganho de termo nulo positivo, o mesmo ponto em que um método guloso de modularidade para (o Louvain também divide o Karate em 4).
- A P2 ganha um pouco em LFR1–LFR3 com A3, onde a aglomeração por arestas se aproxima do ground truth.
- Nos anéis, P1 e P2 empatam com I4: as duas fundem as cliques em pares. Com I6, a P2 deixa tudo isolado, enquanto a P1 acerta as cliques.

## 4. Resultados nos grafos reais

AMI (K entre parênteses). CoauthorPhysics é inviável em memória (Seção 5); no CoauthorCS só a variante A3I4 foi rodada, isolada, por causa dos 7 GB.

| Grafo | P1A3I4S3 | P2A3I4S3 | P1A4I4S3 | P2A4I4S3 | P1A3I4S3 + Etapa 6 | P2A3I4S3 + Etapa 6 | P2A3I6S3 |
|---|--:|--:|--:|--:|--:|--:|--:|
| Cora | **0,450** (16) | 0,428 (18) | 0,445 | 0,443 (20) | 0,464 | **0,468** | 0,053 (todos isolados) |
| LastFMAsia | **0,630** (17) | 0,623 (13) | 0,623 | 0,609 (13) | **0,634** | 0,629 | 0,073 (todos isolados) |
| PubMed | 0,190 (13) | **0,201** (17) | 0,167 | 0,195 (17) | 0,204 | **0,208** | 0,068 (todos isolados) |
| AmazonPhoto | 0,629 (13) | **0,667** (12) | 0,660 | 0,673 (13) | 0,629 | **0,667** | 0,006 (todos isolados) |
| AmazonComputers | **0,535** (11) | 0,509 (11) | 0,527 | **0,532** (14) | — | — | — |
| CoauthorCS | **0,568** (15) | 0,539 (12) | 0,541 | — | — | — | — |
| **Média dos 5 primeiros** | **0,487** | 0,486 | 0,484 | **0,490** | | | |
| **Média dos 6 (A3I4)** | **0,500** | 0,495 | | | | | |

Tempo total nos 5 grafos: A3I4 448 s (P1) contra 542 s (P2); A4I4 43 s contra 134 s. Nos grafos pequenos a diferença de tempo é desprezível.

- **Nos reais, a P2 com I4 fica praticamente empatada com a P1.** Ela ganha no AmazonPhoto (0,667 contra 0,629) e no PubMed, e perde em Cora, LastFMAsia, AmazonComputers e CoauthorCS. Não foi investigado por que a aglomeração por arestas funciona melhor nos reais do que nos benchmarks pequenos (Karate e Football, onde ela para em K = 4 e 6).
- **Com a I6, a P2 não funciona** em nenhum grafo: todos os vértices ficam isolados.

## 5. Custo e limite de memória

Com vértices isolados, o número inicial de comunidades é o tamanho do 2-core (K₀ ≈ n), e a Etapa 4 mantém três matrizes K×K ([p1_complexidade.md](p1_complexidade.md), Seção 7), com 3·8·K₀² bytes:

| Grafo | 2-core | Matrizes K×K |
|---|--:|--:|
| Cora | 2.051 | 0,1 GB |
| LastFMAsia | 5.696 | 0,8 GB |
| AmazonPhoto | 7.334 | 1,3 GB |
| PubMed | 10.404 | 2,6 GB |
| AmazonComputers | 13.072 | 4,1 GB |
| CoauthorCS | 17.082 | 7,0 GB |
| CoauthorPhysics | 33.516 | 27 GB (inviável nesta máquina, 11 GB) |

Com a P1, K₀ fica entre 2% e 10% de n e essas matrizes são pequenas. Tornar a P2 viável em escala exigiria trocar as matrizes por listas de adjacência entre comunidades (melhoria M5 em [desempenho.md](../desempenho.md)), o que só se justifica se a P2 for adotada.

## 6. Conclusão

1. **O fecho triangular não é só um atalho de desempenho; é o que dá ao twins algo para otimizar.** Partindo de vértices isolados, o twins é 0 em toda a vizinhança, e o método depende inteiramente da Etapa 4 para sair do lugar.
2. **A P2 não supera a P1:** perde nos benchmarks pequenos (0,561 contra 0,609), fica praticamente empatada nos reais (0,495 contra 0,500), não é compatível com a I6 (a variante que resolve o limite de resolução) e não escala em memória. Onde a P2 funciona, quem faz o trabalho é a I4, que é uma aglomeração pelo mesmo termo nulo da modularidade.
3. **Para o texto:** resultado negativo com explicação, que justifica a Etapa 1. Atualiza a Pendência 1 de [decisoes.md](../decisoes.md), registrada quando a P2 foi testada com as fórmulas antigas.

## Reprodução

```bash
T=".venv/bin/python scripts/tcc.py"
$T run --rodada p2_base43   --grafos "$(cat results/fila_i45/g43.txt)" --variantes P2A3I4S3,P2A3I6S3,P2A4I4S3,P2A4I6S3 -j 4
$T run --rodada p2r1_base43 --grafos "$(cat results/fila_i45/g43.txt)" --variantes P2A3I4S3,P2A3I6S3,P2A4I4S3,P2A4I6S3 -j 4 --optim-args=--refino
$T run --rodada p2_reais    --grafos Cora,LastFMAsia,PubMed,AmazonPhoto --variantes P2A3I4S3,P2A4I4S3,P2A3I6S3 -j 2
.venv/bin/python results/investigacao_singletons/compara.py pequenos   # e: reais
```
