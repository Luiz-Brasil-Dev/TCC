# Prioridade 2 — Testes em grafos de dezenas e centenas de milhares de vértices, com ground truth

**Pedido da ata:** testar as soluções de melhor complexidade em grafos com dezenas ou centenas de milhares de vértices que tenham ground truth.

**Situação:** completo (sete grafos reais, OgbnArxiv e curva LFR).

**O que foi feito:**

1. **Sete grafos reais com ground truth**, de 2,5 mil a 34,5 mil vértices, contra Louvain, Leiden, Infomap e LabelPropagation.
2. **O OgbnArxiv** (169 mil vértices), para a faixa de centenas de milhares.
3. **Uma curva de escala em LFR**, de 1 mil a 64 mil vértices, para medir como o tempo cresce com n.

> **Resultado final**
>
> - **Grafos reais (7):** o nosso método com a Etapa 6 tem AMI médio 0,504, acima do Louvain (0,494) e abaixo do Leiden (0,519). Com a busca do Leiden e o twins como objetivo (Leiden-twins + filtro I4, estudo à parte da Prioridade 4), o twins chega a **0,525 e passa o Leiden com modularidade**, mas leva horas nos grafos densos.
> - **OgbnArxiv (169 mil vértices):** agora roda (A4 em 7,6 min). O AMI fica em 0,36, abaixo de Louvain, Leiden e Infomap (0,40–0,42).
> - **LFR até 64 mil vértices:** o tempo é da mesma ordem do Leiden (12,5 s contra 9,7 s) e cresce ≈ n^1,4. Com muitas comunidades pequenas, a I6 mantém o AMI em 0,967 enquanto I4, Louvain e Leiden caem para 0,83 (limite de resolução).
> - **Custo:** depende da densidade de triângulos, não de n.

## 1. Os grafos reais

Todos são não direcionados e sem pesos, e cada vértice tem um único rótulo. Pré-processamento (DEC-031): simetrizar, remover laços e arestas duplicadas, manter a maior componente conexa e renumerar. Os rótulos são **metadados** (área, categoria, país), não comunidades estruturais garantidas: um AMI baixo não significa, sozinho, uma partição ruim (Peel, Larremore e Clauset, 2017). Por isso o critério principal é a comparação com os outros métodos no mesmo grafo.

| Grafo | O que é | Vértice | Aresta | Ground truth (K) |
|---|---|---|---|---|
| Cora | citações entre artigos de aprendizado de máquina | artigo | citação | área do artigo (7) |
| PubMed | citações entre artigos da base PubMed sobre diabetes | artigo | citação | tipo de diabetes estudado (3) |
| LastFMAsia | rede social de usuários do LastFM em países da Ásia | usuário | seguem-se mutuamente | país do usuário (18) |
| AmazonPhoto | co-compra na Amazon, categoria fotografia | produto | comprados juntos com frequência | subcategoria do produto (8) |
| AmazonComputers | co-compra na Amazon, categoria computadores | produto | comprados juntos com frequência | subcategoria do produto (10) |
| CoauthorCS | coautoria no Microsoft Academic Graph, ciência da computação | autor | artigo em coautoria | área de estudo mais frequente do autor (15) |
| CoauthorPhysics | coautoria no Microsoft Academic Graph, física | autor | artigo em coautoria | área de estudo mais frequente do autor (5) |
| OgbnArxiv | citações entre artigos de computação do arXiv (Open Graph Benchmark) | artigo | citação | categoria do arXiv (40) |

Fontes: versões de Shchur et al. (2018) para Cora, PubMed, Amazon e Coauthor; SNAP para LastFMAsia; OGB para OgbnArxiv. Os números de vértices e arestas batem com os publicados (verificação em DEC-031).

### Dimensões

A coluna de triângulos explica a maior parte do custo do nosso método, que trabalha sobre os triângulos de cada vértice ([p1_complexidade.md](p1_complexidade.md)).

| Grafo | n | m | Grau médio | Triângulos | Vértices no 2-core | K do GT |
|---|--:|--:|--:|--:|--:|--:|
| Cora | 2.485 | 5.069 | 4,1 | 1.558 | 2.051 | 7 |
| AmazonPhoto | 7.487 | 119.043 | 31,8 | 717.388 | 7.334 | 8 |
| LastFMAsia | 7.624 | 27.806 | 7,3 | 40.433 | 5.696 | 18 |
| AmazonComputers | 13.381 | 245.778 | 36,7 | 1.527.435 | 13.072 | 10 |
| CoauthorCS | 18.333 | 81.894 | 8,9 | 85.799 | 17.082 | 15 |
| PubMed | 19.717 | 44.324 | 4,5 | 12.520 | 10.404 | 3 |
| CoauthorPhysics | 34.493 | 247.962 | 14,4 | 468.550 | 33.516 | 5 |
| OgbnArxiv | 169.343 | 1.157.799 | 13,7 | 2.233.524 | 145.595 | 40 |

## 2. Resultados nos sete grafos reais

**Variantes testadas:** as três de melhor relação entre qualidade e custo:

- **P1A3I4S3:** a principal;
- **P1A3I6S3:** a robusta ao limite de resolução;
- **P1A4I4S3:** a mais barata, com triângulos próprios.

Cada uma foi rodada sem e com a Etapa 6 (`--refino`).

**AMI** (K encontrado entre parênteses):

| Grafo | A3I4 | A3I4 + Etapa 6 | A3I6 + Etapa 6 | A4I4 + Etapa 6 | Leiden-twins + filtro I4 | Louvain | Leiden | Infomap | LabelProp. |
|---|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| Cora | 0,450 (16) | 0,464 (17) | 0,432 (76) | 0,462 (24) | **0,480** (29) | 0,459 (27) | 0,473 (27) | 0,474 (14) | 0,400 (171) |
| LastFMAsia | 0,630 (17) | 0,634 (17) | 0,630 (39) | 0,624 (18) | **0,647** (25) | 0,618 (30) | 0,624 (27) | 0,588 (9) | 0,604 (151) |
| PubMed | 0,190 (13) | 0,205 (20) | 0,202 (83) | 0,181 (21) | 0,213 (68) | 0,196 (38) | 0,204 (40) | **0,229** (26) | 0,176 (914) |
| CoauthorCS | 0,568 (15) | 0,576 (18) | 0,559 (109) | 0,552 (23) | **0,617** (63) | 0,555 (34) | 0,605 (27) | 0,565 (11) | 0,502 (436) |
| AmazonPhoto | 0,629 (13) | 0,629 (13) | 0,628 (18) | 0,666 (14) | 0,661 (23) | 0,672 (15) | **0,698** (14) | 0,545 (5) | 0,542 (49) |
| CoauthorPhysics | 0,457 (15) | 0,470 (16) | 0,457 (103) | 0,446 (17) | 0,510 (78) | 0,438 (25) | 0,485 (24) | **0,550** (15) | 0,425 (476) |
| AmazonComputers | 0,535 (11) | 0,547 (28) | **0,567** (35) | 0,524 (19) | 0,547 (44) | 0,522 (19) | 0,543 (17) | 0,374 (3) | 0,459 (35) |
| **Média** | 0,494 | 0,504 | 0,496 | 0,494 | **0,525** | 0,494 | 0,519 | 0,475 | 0,444 |

Rodadas `m7_reais`, `r1_reais` e `p4_ltf_reais` (Leiden-twins, ver [p4_leiden_twins.md](p4_leiden_twins.md)); baselines em `experiments/sota_reais_grandes.csv` (uma execução cada). O Leiden-twins é um estudo à parte, não uma variante do nosso particionador: usa a busca do Leiden (mover, refinar, agregar) com o twins (A3, S3) como função objetivo, partindo do fecho triangular, e só aceita fusões de nós agregados aprovadas pela I4.

**Tempo** (segundos; 3 execuções em paralelo na mesma máquina, um núcleo cada):

| Grafo | A3I4 | A3I4 + Etapa 6 | A4I4 | A4I4 + Etapa 6 | Leiden-twins + filtro I4 | Louvain | Leiden | Infomap |
|---|--:|--:|--:|--:|--:|--:|--:|--:|
| Cora | 0,1 | 0,2 | 0,0 | 0,1 | 0,7 | 0,26 | 0,17 | 0,26 |
| LastFMAsia | 1,1 | 5,0 | 0,5 | 1,9 | 13 | 1,4 | 0,53 | 0,56 |
| PubMed | 2,3 | 13 | 1,5 | 3,4 | 47 | 5,3 | 1,4 | 2,1 |
| CoauthorCS | 15 | 51 | 4,7 | 10 | 516 | 7,5 | 2,0 | 2,5 |
| AmazonPhoto | 26 | 51 | 6,9 | 18 | 394 | 3,7 | 1,6 | 1,3 |
| CoauthorPhysics | 125 | 286 | 36 | 62 | 8.888 | 32 | 6,1 | 5,7 |
| AmazonComputers | 418 | 867 | 34 | 79 | 8.665 | 12 | 5,6 | 3,1 |

### Leitura

- **Qualidade.** Com a Etapa 6, a variante principal fica acima do Louvain (0,504 contra 0,494) e abaixo do Leiden (0,519). Ela vence o Leiden no LastFMAsia, e a A3I6 com refino vence no AmazonComputers. O Infomap vence em PubMed e CoauthorPhysics, mas é o pior nos dois Amazon.
- **Leiden-twins.** Com a busca do Leiden, o twins tem o **melhor AMI médio da tabela (0,525)**. Ele vence o Leiden com modularidade em 6 dos 7 grafos, e só perde no AmazonPhoto. Isso indica que a distância entre o nosso método e o Leiden nos reais vem da busca, não da função objetivo. O preço é o tempo: 18.524 s nos 7 grafos, contra 18 s do Leiden; nos dois mais densos, cerca de 2,5 h cada.
- **Custo.** Nos grafos esparsos (grau médio < 8), o tempo é da mesma ordem dos baselines. Nos densos, a A3 fica de 8 a 75 vezes acima do Leiden, porque cada movimento atualiza os triângulos de muitos vértices. A A4 sem a Etapa 6 fica em no máximo 6 vezes o Leiden; com a Etapa 6, chega ao AMI médio da A3 sem refino (0,494), a cerca de 14 vezes o Leiden no AmazonComputers.
- **O tempo depende da densidade, não de n.** PubMed (19,7 mil vértices, 12,5 mil triângulos) leva 2,3 s; AmazonComputers (13,4 mil vértices, 1,5 milhão de triângulos) leva 418 s.

## 3. OgbnArxiv (169 mil vértices)

Rodada `p2_arxiv` (execuções isoladas, limite de 9,5 GB de memória virtual); baselines em `experiments/sota_ogbnarxiv.csv` (uma execução cada).

| Método | AMI | K | Tempo |
|---|--:|--:|--:|
| Nosso P1A4I4S3 | 0,360 | 58 | 454 s (7,6 min) |
| Nosso P1A3I4S3 | 0,362 | 82 | 6.839 s (1 h 54 min) |
| Louvain | 0,398 | 144 | 98 s |
| Leiden (Q) | 0,396 | 133 | 25 s |
| Infomap | **0,422** | 70 | 41 s |
| LabelPropagation | 0,326 | 3.678 | 26 s |

GreedyModularity e Walktrap não rodam nesse tamanho.

- **Escala:** antes da otimização M7 (DEC-039), nenhuma variante terminava em 4,5 h. Agora a A4 roda em 7,6 min e a A3 em menos de 2 h. Com 2,2 milhões de triângulos, este é o grafo com mais triângulos da bateria. A A3 fica 270 vezes acima do Leiden; a A4, 18 vezes.
- **Qualidade:** ficamos abaixo de Louvain, Leiden e Infomap (0,36 contra 0,40–0,42) e acima do LabelPropagation. A A3 não ganha da A4 aqui: o custo extra da A3 não se paga neste grafo.
- **Ressalva:** os rótulos são as 40 categorias do arXiv, um metadado que não precisa coincidir com a estrutura de citações. O nosso método encontra menos comunidades (58–82) que o Louvain e o Leiden (133–144).
- **Não testado aqui:** a Etapa 6 e o Leiden-twins, cujo custo no AmazonComputers (13 mil vértices) já passava de 2 h.

## 4. Curva de escala em LFR

**Objetivo:** medir como o tempo cresce com n mantendo o tipo de grafo fixo.

**Grafos:** LFR (Lancichinetti, Fortunato e Radicchi, 2008), com ground truth exato, gerados por `tcc.py gerar-lfr` com os mesmos parâmetros da curva de 2026-11-03:

- grau médio 10 (máximo 50);
- mistura μ = 0,1;
- comunidades de 20 a 100 vértices;
- expoentes τ₁ = 3 e τ₂ = 1,5;
- semente 42.

**Execução:** sequencial, uma por vez (rodadas `p2_lfr_escala` e `p2_lfr_escala_r1`; baselines em `experiments/sota_lfr_escala.csv`).

**Tempo** (segundos):

| n | m | K do GT | A4I4 | A3I4 | A3I6 | A3I4 + Etapa 6 | Louvain | Leiden | Infomap | LabelProp. |
|--:|--:|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| 1.000 | 5.376 | 22 | 0,0 | 0,1 | 0,1 | 0,2 | 0,13 | 0,08 | 0,07 | 0,08 |
| 2.000 | 10.804 | 50 | 0,1 | 0,1 | 0,1 | 1,2 | 0,26 | 0,16 | 0,12 | 0,03 |
| 4.000 | 20.610 | 94 | 0,1 | 0,3 | 0,3 | 5,1 | 0,64 | 0,41 | 0,21 | 0,07 |
| 8.000 | 41.257 | 172 | 0,3 | 0,7 | 0,5 | 25 | 1,8 | 0,68 | 0,68 | 0,12 |
| 16.000 | 83.800 | 369 | 0,9 | 1,7 | 1,6 | 71 | 2,6 | 1,7 | 1,1 | 0,44 |
| 32.000 | 166.895 | 742 | 2,7 | 4,7 | 4,5 | 267 | 9,2 | 4,5 | 4,0 | 1,7 |
| 64.000 | 335.049 | 1.433 | 8,9 | 12,5 | 12,0 | 777 | 25 | 9,7 | 7,0 | 2,9 |

**AMI** (K encontrado entre parênteses):

| n | A4I4 | A3I4 | A3I6 | A3I4 + Etapa 6 | Louvain | Leiden | Infomap | LabelProp. |
|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| 1.000 | 0,997 (22) | 0,981 (22) | 0,981 (22) | 0,981 | 0,996 | 0,998 | 0,998 | 1,000 |
| 4.000 | 0,963 (72) | 0,943 (70) | 0,974 (89) | 0,941 | 0,961 | 0,968 | 0,999 | 0,999 |
| 16.000 | 0,897 (152) | 0,890 (147) | 0,968 (318) | 0,881 | 0,895 | 0,898 | 1,000 | 0,998 |
| 64.000 | 0,828 (280) | 0,825 (280) | **0,967** (1.275) | 0,816 | 0,832 (291) | 0,829 (282) | **1,000** (1.433) | 0,998 (1.435) |

### Leitura

- **Escala.** Nos grafos esparsos, o nosso método tem a mesma ordem de tempo do Leiden: 12,5 s contra 9,7 s em 64 mil vértices. O tempo cresce de 2,3 a 2,8 vezes por duplicação de n (≈ n^1,4). Na curva de 2026-11-03, com as fórmulas e o código de então, a mesma escala levava 757 s em 64 mil vértices.
- **Limite de resolução.** Com n crescendo e comunidades de tamanho fixo (20 a 100), o número de comunidades sobe até 1.433:
  - a I4, o Louvain e o Leiden juntam comunidades verdadeiras (K = 280–291 em 64 mil) e o AMI cai para 0,83;
  - a **I6 fica em 0,967** e K = 1.275, porque não funde comunidades ligadas sem triângulo;
  - Infomap e LabelPropagation, que não usam termo nulo, acertam quase tudo neste cenário de mistura baixa (μ = 0,1).
- **A Etapa 6 não escala bem:** 777 s em 64 mil vértices (62 vezes o pipeline sem ela) e sem ganho de AMI neste cenário. O custo vem de testar mover cada subcomunidade inteira, vértice a vértice ([p1_complexidade.md](p1_complexidade.md)). Antes de adotá-la em grafos grandes, seria preciso calcular o ganho de um bloco por delta agregado.

## Reprodução

```bash
T=".venv/bin/python scripts/tcc.py"
$T run --rodada m7_reais --grafos Cora,LastFMAsia,PubMed,CoauthorCS,AmazonPhoto,CoauthorPhysics,AmazonComputers \
       --variantes P1A3I4S3,P1A3I6S3,P1A4I4S3 -j 3
$T run --rodada r1_reais --grafos (os mesmos) --variantes P1A3I4S3,P1A3I6S3,P1A4I4S3 -j 3 --optim-args=--refino
```
