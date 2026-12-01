# Proposta para discussão: o particionador twins como inicializador do Leiden

**Data:** 2026-11-04 (atualizada com a Etapa 6, DEC-040) · **Situação:** em discussão com o orientador (Pendências 13 e 14 em [decisoes.md](decisoes.md#pendências-e-questões-em-aberto)) · **Origem:** [investigacoes.md › INV-005](investigacoes.md)

## A proposta em uma frase

Usar a partição final do particionador twins (P1A3I4S3) como **partição inicial** do Leiden com modularidade, em vez de começar o Leiden com cada vértice sozinho.

## Por que surgiu

Depois de S3, I4–I6 e M7 (DEC-035 a DEC-039), o método empata com o Louvain e fica abaixo do Leiden nos 7 grafos reais com ground truth (AMI médio 0,494 contra 0,519). A INV-005 localizou a perda:

1. **A estrutura do nosso método é boa.** Partindo da nossa partição, o Leiden chega a um AMI maior que partindo do zero.
2. **O que falta é refino.** Parte vem do posicionamento de vértices periféricos (com A3, o τ segura vértices em comunidades grandes) e parte de não sabermos dividir comunidades: uma fusão da Etapa 4 nunca é desfeita.

O Leiden faz exatamente essas duas coisas (movimento de vértices e refinamento que divide). A proposta usa cada método no que faz melhor.

## Experimento

- **Leiden:** `leidenalg` 0.12, `ModularityVertexPartition`, `optimise_partition` repetido até não melhorar, **10 sementes** (0–9) por grafo e ponto de partida.
- **Pontos de partida:** do zero (singletons), partição final de P1A3I4S3 e de P1A4I4S3 (rodada `m7_reais`, determinísticas).
- **Métrica:** AMI contra o ground truth (média, desvio-padrão e faixa das 10 sementes).
- **Scripts:** `results/investigacao_lacunas/hibrido.py` (reais) e `hibrido_pequenos.py` (benchmarks pequenos e anéis); saídas `hibrido.md` e `hibrido_pequenos.md` (locais).

O "Leiden do zero" aqui roda no mesmo laço até convergir, com as mesmas 10 sementes; por isso os números por grafo diferem um pouco da execução única de `experiments/sota_reais_grandes.csv` (a média dos 7 coincide: 0,519).

## Resultados nos 7 grafos reais

AMI, média ± desvio-padrão das 10 sementes (faixa entre parênteses):

| Grafo | Leiden do zero | Híbrido (P1A3I4S3 + Leiden) | Híbrido (P1A4I4S3 + Leiden) | Nossa sozinha |
|-------|-----:|-----:|-----:|-----:|
| Cora | 0,468 ± 0,006 (0,461–0,476) | **0,481 ± 0,005** (0,472–0,487) | 0,469 ± 0,003 | 0,450 |
| LastFMAsia | 0,631 ± 0,010 (0,619–0,654) | **0,642 ± 0,003** (0,638–0,647) | **0,642 ± 0,001** | 0,630 |
| PubMed | **0,205 ± 0,004** (0,200–0,213) | 0,201 ± 0,003 (0,197–0,205) | 0,192 ± 0,004 | 0,190 |
| CoauthorCS | 0,619 ± 0,012 (0,599–0,633) | 0,636 ± 0,004 (0,628–0,641) | **0,638 ± 0,001** | 0,568 |
| AmazonPhoto | 0,676 ± 0,011 (0,649–0,691) | **0,693 ± 0,002** (0,691–0,696) | 0,681 ± 0,003 | 0,629 |
| CoauthorPhysics | **0,490 ± 0,009** (0,475–0,504) | **0,490 ± 0,001** (0,488–0,493) | 0,488 ± 0,001 | 0,457 |
| AmazonComputers | 0,543 ± 0,016 (0,506–0,562) | **0,550 ± 0,003** (0,546–0,555) | 0,530 ± 0,001 | 0,535 |
| **Média** | 0,519 | **0,528** | 0,520 | 0,494 |

Leitura:

- O híbrido com P1A3I4S3 supera o Leiden do zero em **5 dos 7 grafos**, empata em CoauthorPhysics e perde em PubMed (−0,004). Ganho médio: **+0,009**.
- **Estabilidade:** o desvio entre sementes cai de 0,004–0,016 para 0,001–0,005. O pior caso do híbrido fica acima do pior caso do Leiden em todos os grafos menos PubMed.
- O híbrido com P1A4I4S3 (mais barato) só empata com o Leiden do zero (0,520).

## Resultados nos benchmarks pequenos e nos anéis de cliques

AMI médio de 10 sementes; "nossa" = sem Leiden:

| Conjunto | Nossa (I4) | Leiden do zero | I4 + Leiden | Nossa (I6) | I6 + Leiden |
|----------|-----:|-----:|-----:|-----:|-----:|
| 8 benchmarks principais | **0,609** | 0,584 | 0,591 | 0,604 | 0,591 |
| 4 anéis de cliques (F1, F1b, F1d, F2) | 0,762 | 0,791 | 0,764 | **0,995** | 0,791 |

Casos individuais: Karate 1,000 → 0,663 com o Leiden por cima; F1 (24 cliques) com I6 1,000 (K = 24) → 0,827 (K = 13); LFR4 0,125 → 0,216; Dolphins 0,568 → 0,561.

**O híbrido herda o limite de resolução da modularidade.** A I6 mantém as cliques separadas porque exige triângulo cruzado para fundir; o Leiden, otimizando modularidade, volta a juntá-las em pares. Nos grafos pequenos, onde o nosso método já era o melhor, o Leiden por cima piora.

## Custo

| Grafo | Nosso método | Leiden (fase do híbrido) | Leiden do zero |
|-------|-----:|-----:|-----:|
| CoauthorCS | 15 s | 16 s | 17 s |
| AmazonPhoto | 26 s | 2,7 s | 3,1 s |
| CoauthorPhysics | 125 s | 71 s | 70 s |
| AmazonComputers | 418 s | 7,6 s | 7,9 s |

Tempos do Leiden no laço até convergir (Python, `leidenalg`). O híbrido custa o nosso método mais um Leiden: no AmazonComputers, 426 s contra 8 s, para +0,007 de AMI.

## Argumentos a favor

1. **Resultado acima do SOTA de referência** na média dos grafos reais (0,528 contra 0,519), com variância bem menor.
2. **Evidência de que a estrutura triangular tem valor:** a mesma otimização (Leiden) chega mais longe partindo dela. É um argumento limpo para a monografia, porque isola a contribuição da inicialização.
3. **Não exige mudar o método:** é uma composição de dois algoritmos prontos.

## Argumentos contra e riscos

1. **O objetivo final passa a ser a modularidade.** O twins vira um inicializador; a última palavra é da modularidade. Isso muda a tese do trabalho (de "um objetivo alternativo" para "uma boa inicialização").
2. **Perde a proteção contra o limite de resolução**, que é um dos diferenciais medidos do método (I6 nos anéis: 0,995 → 0,791).
3. **Piora nos benchmarks pequenos** (0,609 → 0,591), onde o método já superava o SOTA.
4. **Ganho modesto nos reais** (+0,009), da ordem de um a dois desvios-padrão do Leiden em vários grafos; a vantagem mais robusta é a estabilidade.
5. **Custo:** dominado pelo nosso método nos grafos densos (55× o Leiden no AmazonComputers).
6. **Validade externa:** 7 grafos reais, com rótulos de metadado como ground truth (DEC-031); não é certo que o GT represente comunidades estruturais.

## Alternativas (também em INV-005)

| Alternativa | O que muda | Estimativa | Mantém o limite de resolução sob controle? |
|-------------|-----------|-----------|------|
| Status quo (P1A3I4S3 e P1A3I6S3) | nada | 0,494 nos reais | sim, com I6 |
| Híbrido (esta proposta) | Leiden por cima | 0,528 nos reais (medido) | **não** |
| Refino final de vértices | etapa opcional no nosso método | ~0,509 nos reais (medido por pós-processamento) | sim |
| **Refino próprio por twins (Etapa 6, `--refino`, DEC-040)** | **divide comunidades e move subcomunidades inteiras, aceitando só se o twins melhorar** | **0,504 nos reais (medido); 0,622 nos 8 principais** | **sim (anéis com I6: 0,995)** |
| Leiden restrito às nossas comunidades (não testado) | Leiden só divide e move dentro de cada comunidade nossa, sem fundir entre elas | — | sim, por construção |

A última linha é uma ponte entre a proposta e a etapa de divisão: o `leidenalg` aceita restringir os movimentos a uma partição dada (`move_nodes_constrained`, `refine_partition`), o que daria o refinamento do Leiden sem a fusão que causa o limite de resolução.

## Atualização: refino próprio, sem modularidade (DEC-040, INV-006)

O autor considerou incoerente usar o Leiden por cima, já que ele otimiza a modularidade que o trabalho quer superar. Foi então implementada uma **Etapa 6** própria, com o mecanismo do refinamento do Leiden (dividir comunidades e mover subcomunidades inteiras) e o **twins** como critério de aceitação.

| | Nossa | Nossa + Etapa 6 | Louvain | Leiden do zero | Híbrido (nossa + Leiden) |
|---|-----:|-----:|-----:|-----:|-----:|
| AMI médio, 7 grafos reais | 0,494 | **0,504** (7/7 melhoram) | 0,494 | 0,519 | 0,528 |
| AMI médio, 8 benchmarks principais | 0,609 | **0,622** | — | 0,584 | 0,591 |
| Anéis de cliques (com I6) | 0,995 | **0,995** | — | 0,791 | 0,791 |
| Objetivo final | twins | twins | Q | Q | Q |
| Tempo | 1× | ~2× | — | — | 1× + Leiden |

- A Etapa 6 fecha cerca de 40% da distância para o Leiden sem trocar o objetivo e sem perder a proteção contra o limite de resolução.
- Uma versão que também fundia comunidades inteiras pelo twins (R2) foi **rejeitada**: o twins com S3, como a modularidade, junta as cliques dos anéis aos pares (0,995 → 0,818). Daí a divisão de papéis do método: **insularidade decide as fusões; twins decide o posicionamento e as divisões**.
- Distância restante: no CoauthorCS, o próprio twins ainda prefere a partição do híbrido à da Etapa 6. A busca pode melhorar mais (perturbação e reinício, ou refino em vários níveis).

## Perguntas para o orientador

1. A tese do TCC aceita o método como **inicializador** (com o objetivo final de modularidade), ou o objetivo twins precisa ser o critério final?
2. Vale apresentar o híbrido como **resultado complementar** (seção de discussão), mantendo P1A3I4S3/P1A3I6S3 como o método principal?
3. A perda no limite de resolução (anéis de cliques) e nos benchmarks pequenos é aceitável em troca do ganho nos reais?
4. Prioridade entre: híbrido, refino final, etapa de divisão, ou Leiden restrito às nossas comunidades? *(Atualização: a etapa de divisão própria foi feita e medida, DEC-040.)*
5. A Etapa 6 (refino próprio, 0,504) entra como parte do método principal, com o híbrido (0,528) apenas como resultado complementar na discussão?

## Reprodução

```bash
.venv/bin/python results/investigacao_lacunas/hibrido.py > results/investigacao_lacunas/hibrido.md
.venv/bin/python results/investigacao_lacunas/hibrido_pequenos.py > results/investigacao_lacunas/hibrido_pequenos.md
```

Partições de entrada: rodadas `m7_reais` e `m7_base43` (código com DEC-039; idênticas às de `i45_*`/`i6_*`).
