# Investigações de qualidade

Diário das investigações sobre a **qualidade** das partições (o porquê de um resultado bom ou ruim), em ordem cronológica. Cada entrada registra a pergunta, os experimentos, os números e a conclusão, para que a evolução possa ser reconstruída na monografia. Desempenho (tempo e memória) fica em [desempenho.md](desempenho.md); decisões, em [decisoes.md](decisoes.md).

Formato: **INV-0NN** · data · pergunta · dados de partida · experimentos · conclusão · próximos passos.

---

## INV-001 — Por que o método fragmenta os grafos reais grandes?

**Data:** 2026-11-03 · **Código:** branch `otimizacoes-estatisticas` com DEC-032 (τ incremental), DEC-033 (M1–M3) e DEC-034 (M6, `--cand-vizinhos`).

### Ponto de partida

Primeira rodada nos grafos reais grandes com GT (DEC-031), as 3 variantes escolhidas (com M6) contra os baselines SOTA. Rodadas `reais_grandes_m123`, `reais_grandes_m6`; SOTA em `experiments/sota_reais_grandes.csv` (baselines avaliados com `sim --S2`). Resumo por grafo em `results/reais_grandes_m123/RESUMO.md` (local).

AMI médio nos 7 grafos que terminaram (OgbnArxiv não terminou):

| Método | AMI | ARI |
|--------|----:|----:|
| Leiden_Q | **0,519** | 0,368 |
| Louvain | 0,494 | 0,341 |
| Infomap | 0,475 | 0,383 |
| LabelPropagation | 0,444 | 0,301 |
| P1A2I3S2 + M6 | 0,404 | 0,298 |
| P1A3I3S2 + M6 | 0,390 | 0,230 |
| P1A3I2S2 + M6 | 0,377 | 0,226 |

Nenhuma variante nossa supera o melhor SOTA em nenhum dos 7 grafos. Os mais próximos: PubMed (0,200 contra 0,204 do Leiden) e LastFMAsia (0,601 contra 0,624).

O sintoma mais visível é o número de comunidades:

| Grafo | K do GT | K do Leiden | K nosso (P1A3I3S2 + M6) |
|-------|--:|--:|--:|
| Cora | 7 | 27 | 74 |
| AmazonPhoto | 8 | 14 | 85 |
| LastFMAsia | 18 | 27 | 50 |
| CoauthorCS | 15 | 27 | 566 |
| PubMed | 3 | 40 | 68 |
| CoauthorPhysics | 5 | 24 | 1.469 |

Nos benchmarks pequenos (Karate, Dolphins, Polbooks, Polblogs), em que o método empata ou supera o SOTA, esse efeito não aparecia.

### Pergunta 1 — O problema é o otimizador ou a função objetivo?

Experimento: calcular o twins (S2) de três partições do mesmo grafo: a do ground truth, a nossa e a do Leiden (`./sim <edges> <partição> --A3 --S2`).

| Grafo | twins do GT | twins do Leiden | twins nosso | σ_S2 do GT | σ_S2 do Leiden | σ_S2 nosso |
|-------|------:|------:|------:|------:|------:|------:|
| Cora | 0,0066 | 0,0300 | **0,0822** | 0,0093 | 0,0384 | 0,1030 |
| LastFMAsia | 0,0103 | 0,0147 | **0,0294** | 0,0131 | 0,0174 | 0,0343 |
| PubMed | 0,0003 | 0,0039 | **0,0077** | 0,0005 | 0,0059 | 0,0109 |
| CoauthorCS | 0,0044 | 0,0068 | **0,1175** | 0,0054 | 0,0080 | 0,1514 |
| AmazonPhoto | 0,0220 | 0,0412 | **0,1365** | 0,0269 | 0,0484 | 0,1624 |

Com A2 o padrão é o mesmo (por exemplo, Cora: GT 0,0071, Leiden 0,0316, nosso 0,0876). τ fica parecido nas três partições (0,59–0,93). Quem separa é σ.

**Conclusão 1:** a partição fragmentada tem twins **3 a 27 vezes maior** que a do GT e a do Leiden. O otimizador está maximizando o objetivo corretamente; é o **objetivo twins com S2 que premia fragmentação**. A densidade ρ_k = 2m_k / (n_k(n_k − 1)) de uma comunidade real esparsa cai aproximadamente com 1/n_k, então σ = Σ_k (n_k/n)·ρ_k é maior para muitas comunidades pequenas e densas (no limite, cliques). É um viés de resolução no sentido oposto ao da modularidade. Nos grafos pequenos ele não aparecia porque lá as comunidades do GT também são pequenas e densas.

### Pergunta 2 — Em que etapa o K fica alto?

Experimento: `optim --A3 --I3 --S2 --cand-vizinhos --debug` em Cora e LastFMAsia (arquivos em `results/investigacao_fragmentacao/`, locais), contando K e tamanhos após cada etapa.

| Grafo | Etapa | K | Sem rótulo | Tamanho mediano | Comunidades ≤ 5 vértices |
|-------|-------|--:|--:|--:|--:|
| Cora | 1 (gulosa + 2-core) | 160 | 1.312 | 5 | 101 |
| Cora | 2 (órfãos) | 160 | 434 | 7 | 73 |
| Cora | 3 (bordas, volta 1) | 160 | 434 | 6 | 70 |
| Cora | 4 (fusões, volta 1) | 74 | 434 | 10,5 | 18 |
| Cora | final | 74 | 0 | 11,5 | 9 |
| LastFMAsia | 1 | 306 | 4.658 | 5 | 173 |
| LastFMAsia | 3 (volta 1) | 306 | 1.928 | 5 | 155 |
| LastFMAsia | 4 (voltas 1–2) | 52 → 50 | 1.928 | 15–15,5 | 10 |
| LastFMAsia | final | 50 | 0 | 19 | 6 |

**Conclusão 2:** a fragmentação nasce na **Etapa 1**: o fecho triangular de cada semente gera comunidades com mediana de 5 vértices (K₀ ≈ 2–6% de n, contra K do GT ≈ 0,1–0,3% de n). A Etapa 3 não muda K. A Etapa 4 reduz K pela metade (Cora) ou a 1/6 (LastFMAsia) e para.

### Pergunta 3 — Por que a Etapa 4 para?

Experimento: os testes de insularidade I3 registrados em `Fase4_debug.txt` (fundir `from → into` se T_in(from) ≤ E_tri(from, into)).

| Grafo | Testes | Fusões | Recusas | T_in / E_tri nas recusas (mediana) | Recusas com E_tri = 0 |
|-------|--:|--:|--:|--:|--:|
| Cora | 2.606 | 86 | 2.520 | 5,5 | 38% |
| LastFMAsia | 3.644 | 256 | 3.388 | 15,5 | 22% |

**Conclusão 3:** as comunidades pequenas da Etapa 1 são densas em triângulos por dentro (fecho de uma semente) e ligadas a vizinhas por poucas arestas com triângulos. O critério I3 as classifica como insulares e recusa a fusão. Mesmo que o critério fundisse mais, as Etapas 3 e 5 maximizam twins com S2, que prefere a partição fragmentada (Conclusão 1). O problema principal é o objetivo, e a Etapa 4 só não compensa.

### Pergunta 4 — Uma integridade só com arestas pode corrigir o viés?

Requisito: manter a decisão de DEC-028 (integridade só com relações de arestas) e o custo O(1) por comunidade com as contagens que já são mantidas (`internal_edges`, `degree_sum`).

Três candidatas, todas ponderadas por n_k/n como S2:

| Candidata | σ_k | Comportamento esperado |
|-----------|-----|------------------------|
| S2 (atual) | 2m_k / (n_k(n_k − 1)) | cai com o tamanho; premia fragmentar |
| fração interna | 2m_k / vol_k | não cai com o tamanho, mas K = 1 dá σ = 1: premia colapsar |
| fração interna − esperado (termo nulo) | 2m_k / vol_k − vol_k / 2m | 0 para K = 1 e ≈ 0 para singletons |

(vol_k = soma dos graus de C_k; m = total de arestas. Com peso vol_k/2m em vez de n_k/n, a terceira é exatamente a modularidade.)

Resultado nas mesmas partições, mais as triviais:

| Grafo | Partição | K | σ_S2 | σ_frac | σ_nulo |
|-------|----------|--:|-----:|-------:|-------:|
| Cora | GT | 7 | 0,0093 | 0,804 | 0,630 |
| Cora | nosso | 74 | 0,1030 | 0,821 | 0,755 |
| Cora | Leiden | 27 | 0,0384 | 0,881 | **0,815** |
| Cora | K = 1 | 1 | 0,0016 | 1,000 | 0,000 |
| LastFMAsia | GT | 18 | 0,0131 | 0,863 | 0,744 |
| LastFMAsia | nosso | 50 | 0,0343 | 0,898 | 0,773 |
| LastFMAsia | Leiden | 27 | 0,0174 | 0,919 | **0,819** |
| PubMed | GT | 3 | 0,0005 | 0,798 | 0,435 |
| PubMed | nosso | 68 | 0,0109 | 0,890 | 0,619 |
| PubMed | Leiden | 40 | 0,0059 | 0,857 | **0,792** |
| CoauthorCS | GT | 15 | 0,0054 | 0,808 | 0,699 |
| CoauthorCS | nosso | 566 | 0,1514 | 0,619 | 0,588 |
| CoauthorCS | Leiden | 27 | 0,0080 | 0,838 | **0,750** |
| AmazonPhoto | GT | 8 | 0,0269 | 0,830 | 0,660 |
| AmazonPhoto | nosso | 85 | 0,1624 | 0,772 | 0,567 |
| AmazonPhoto | Leiden | 14 | 0,0484 | 0,900 | **0,774** |

K = 1 dá σ_nulo = 0 e singletons dão ≈ −0,0001 em todos os grafos.

**Conclusão 4:** com o termo nulo, o Leiden supera a nossa partição fragmentada nos 5 grafos, e as partições triviais ficam em 0. O GT fica abaixo do Leiden, o que é esperado com rótulos de metadado (DEC-031), mas acima da nossa partição em CoauthorCS e AmazonPhoto. A candidata é uma integridade só com arestas, O(1) por comunidade, que **não premia fragmentar nem colapsar**.

Ressalvas: (a) é uma avaliação de partições prontas, não de uma otimização. É preciso rodar o pipeline com a nova σ para saber o que o otimizador encontra. (b) Com peso vol_k/2m ela vira a modularidade; com o peso n_k/n do twins, continua sendo uma métrica diferente, e τ (triangular) continua sendo a contribuição própria do método. (c) A Etapa 1 continua gerando K₀ alto, e a Etapa 4 (I3) continua recusando fusões de comunidades pequenas densas. Talvez seja preciso avaliar as fusões também pelo twins.

### Próximos passos (dependem do autor)

1. Implementar a candidata como nova variante de integridade **S3** (`--S3`, DEC própria), usando `internal_edges`, `degree_sum` e o total de arestas, e rodar as 3 variantes com S3 nos grafos reais e nos benchmarks pequenos (para confirmar que não piora onde hoje vai bem).
2. Se a Etapa 4 continuar parando cedo com S3, testar fusões guiadas pelo ganho de twins (como a Etapa 3 faz com vértices), em vez de só pelo filtro de insularidade.
3. Registrar o resultado como INV-002.

---

## INV-002 — A S3 corrige a fragmentação? E o que falta na insularidade?

**Data:** 2026-11-03 · **Código:** S3 (DEC-035), M6 como default (DEC-036), I4/I5 (DEC-037). Scripts e logs em `results/fila_s3/`, `results/fila_i45/` e `results/investigacao_insularidade/` (locais).

### Pergunta 1 — A S3 melhora o resultado?

AMI médio nos 8 benchmarks principais pequenos (Karate, Football, Dolphins, Polbooks, LFR1–LFR4), P1, com M6:

| Variante | S2 | S3 |
|----------|---:|---:|
| A1 I1 | 0,530 | **0,596** |
| A1 I2 | 0,512 | **0,540** |
| A1 I3 | 0,486 | **0,517** |
| A2 I1 | 0,538 | **0,600** |
| A2 I2 | 0,538 | 0,538 |
| A2 I3 | **0,518** | 0,508 |
| A3 I1 | 0,530 | **0,586** |
| A3 I2 | 0,516 | **0,538** |
| A3 I3 | 0,486 | **0,515** |

Email-Eu-core / Polblogs (AMI, S2 → S3): P1A2I3 0,423 → **0,559** / 0,603 → **0,706**; P1A3I3 0,500 → 0,487 / 0,633 → **0,714**; P1A3I2 0,113 → 0,000 / 0,712 → 0,711. Em Email-Eu-core, as combinações com I1/I2 continuam colapsando em K = 1.

Grafos reais grandes (parcial, P1A2·S3 contra P1A2I3S2 + M6): AmazonPhoto 0,479 → 0,529–0,537; LastFMAsia 0,598 → 0,579–0,609; Cora 0,402 → 0,382–0,400; CoauthorCS 0,420 → 0,412–0,415.

**Conclusão 1:** a S3 é melhor ou igual à S2 na maioria dos casos, e muito melhor em Polblogs e AmazonPhoto. Mas o **K continua alto nos grafos reais** (CoauthorCS 658–720 contra 15 do GT e 27 do Leiden; PubMed 237–263 contra 3 e 40). Corrigir o objetivo não bastou: a fragmentação que sobra é a que a Etapa 4 não desfaz.

### Pergunta 2 — Quanto a insularidade deixa de fundir?

Experimento (`results/investigacao_insularidade/pares.py`): nas partições finais da S3, para cada par de comunidades vizinhas, verificar se I1, I2 e I3 aprovariam a fusão, e compará-los com dois testes alinhados ao objetivo:
- **termo nulo:** 2m·e(i,j) > vol_i·vol_j, ou seja, a ligação entre as duas comunidades excede a esperada ao acaso (equivale a ganho de modularidade do par > 0);
- **ganho de σ_S3:** a fusão aumenta Σ n_k·σ_k com a fórmula de S3.

| Grafo | Variante | K | Pares vizinhos | I1 | I2 | I3 | Termo nulo | Ganho σ_S3 |
|-------|----------|--:|--:|--:|--:|--:|--:|--:|
| Cora | P1A2I3S3 | 68 | 320 | 0 | 0 | **0** | 122 | 118 |
| Cora | P1A2I2S3 | 137 | 560 | 7 | **0** | 92 | 377 | 353 |
| LastFMAsia | P1A2I3S3 | 49 | 222 | 3 | 1 | **0** | 53 | 68 |
| LastFMAsia | P1A2I2S3 | 79 | 310 | 3 | **0** | 42 | 110 | 141 |
| PubMed | P1A2I2S3 | 237 | 2.238 | 21 | **0** | 258 | 1.314 | 1.112 |
| CoauthorCS | P1A2I2S3 | 720 | 6.890 | 102 | **0** | 520 | 4.935 | 4.043 |
| CoauthorCS | P1A2I1S3 | 658 | 5.925 | **0** | 42 | 573 | 4.057 | 3.413 |

(Em negrito, o critério da própria variante: 0 por definição, porque a Etapa 4 parou.)

**Conclusão 2:** no ponto em que a Etapa 4 já parou, de 18% a 72% dos pares vizinhos ainda aumentariam σ_S3 se fossem fundidos (e quase os mesmos passam no termo nulo). Os três critérios atuais são muito mais conservadores que o objetivo. A causa é estrutural: I1, I2 e I3 comparam **contagens absolutas** (triângulos ou arestas internas da comunidade menor contra triângulos ou arestas de corte), sem levar em conta o tamanho das comunidades nem a ligação esperada ao acaso. Uma comunidade pequena e densa (como as do fecho triangular da Etapa 1) sempre tem mais estrutura interna do que ligação com uma vizinha, e por isso nunca é fundida.

### Proposta — duas fórmulas novas de insularidade (DEC-037)

Ambas só com arestas, O(1) por par, usando contagens já mantidas (`inter_edges`, `degree_sum`, `internal_edges`, `community_size`, `m_total`). Para cada comunidade c (da menor para a maior), entre os vizinhos com ganho estritamente positivo, funde com o de **maior ganho** (em vez do primeiro aprovado):

| Variante | Ganho de fundir i e j | Interpretação |
|----------|-----------------------|---------------|
| **I4** | 2m·e(i,j) − vol_i·vol_j | ligação acima da esperada ao acaso (modelo de configuração) |
| **I5** | Δ Σ n_k·σ_k (fórmula S3) | a fusão aumenta a integridade S3 ponderada por vértices |

I5 é o critério coerente com S3 (a Etapa 4 passa a usar o mesmo objetivo que as Etapas 2, 3 e 5, só que sem τ). I4 é o teste clássico do termo nulo, independente da integridade escolhida.

### Pergunta 3 — I4/I5 resolvem?

Rodadas `i45_base43`, `i45_grandes`, `i45_reais` (P1, M6), comparadas com `s3_*` e `m6_*`.

**Benchmarks pequenos** — AMI médio nos 8 principais / nos 21 sintéticos F com GT:

| Variante | I1 | I2 | I3 | I4 | I5 | I6 |
|----------|---:|---:|---:|---:|---:|---:|
| A1 S2 | 0,530 / 0,790 | 0,512 / 0,790 | 0,486 / 0,695 | 0,576 / 0,754 | 0,573 / 0,754 | 0,568 / 0,790 |
| A2 S2 | 0,538 / 0,790 | 0,538 / 0,790 | 0,518 / 0,695 | 0,590 / 0,754 | 0,591 / 0,754 | 0,583 / 0,790 |
| A3 S2 | 0,530 / 0,790 | 0,516 / 0,790 | 0,486 / 0,695 | 0,577 / 0,754 | 0,578 / 0,754 | 0,569 / 0,790 |
| A1 S3 | 0,596 / 0,790 | 0,540 / 0,790 | 0,517 / 0,695 | **0,609** / 0,754 | 0,608 / 0,754 | 0,604 / **0,790** |
| A2 S3 | 0,600 / 0,790 | 0,538 / 0,790 | 0,508 / 0,695 | 0,608 / 0,754 | 0,608 / 0,754 | 0,594 / **0,790** |
| A3 S3 | 0,586 / 0,790 | 0,538 / 0,790 | 0,515 / 0,695 | **0,609** / 0,754 | 0,608 / 0,754 | 0,604 / **0,790** |

**Grafos reais grandes** — AMI (K), S3:

| Grafo | A2 I3 | A2 I4 | A2 I5 | A2 I6 | A3 I3 | A3 I4 | A3 I5 | A3 I6 | Leiden |
|-------|------:|------:|------:|------:|------:|------:|------:|------:|------:|
| Cora | 0,400 (68) | 0,449 (16) | **0,465** (21) | 0,419 (77) | 0,400 (68) | 0,450 (16) | 0,461 (19) | 0,425 (77) | 0,473 (27) |
| LastFMAsia | 0,609 (49) | 0,609 (16) | 0,591 (15) | 0,614 (49) | 0,597 (46) | **0,630** (17) | 0,614 (19) | 0,628 (40) | 0,624 (27) |
| PubMed | 0,187 (71) | 0,183 (11) | 0,187 (20) | 0,193 (97) | 0,185 (79) | 0,190 (13) | **0,198** (21) | 0,185 (90) | 0,204 (40) |
| CoauthorCS | 0,426 (460) | 0,547 (13) | 0,534 (48) | 0,534 (110) | 0,417 (468) | **0,568** (15) | 0,531 (49) | 0,548 (109) | 0,605 (27) |
| AmazonPhoto | 0,531 (54) | 0,632 (14) | 0,622 (16) | **0,633** (20) | 0,514 (48) | 0,629 (13) | 0,586 (15) | 0,627 (18) | 0,698 (14) |
| CoauthorPhysics | 0,270 (1.031) | **0,473** (11) | 0,440 (62) | 0,463 (97) | 0,277 (989) | 0,457 (15) | 0,432 (61) | 0,445 (103) | 0,485 (24) |
| AmazonComputers | 0,501 (87) | 0,548 (10) | 0,517 (21) | 0,542 (20) | 0,544 (49) | 0,535 (11) | 0,549 (21) | **0,553** (21) | 0,543 (17) |

(Antes, com S2 e I3, o K era de 50 a 1.474.)

No AmazonComputers, as insularidades conservadoras com S3 também chegam perto: A2I2 0,557 (K 31), A3I2 0,546 (28), A3I3 0,544 (49), mas levam 2.700–4.600 s, contra 1.600–1.900 s com I4. No CoauthorPhysics, I1/I2 ficam em 0,35–0,40 com K 695–778.

AMI médio nos 7 grafos: **P1A3I4S3 0,494**, P1A2I4S3 0,492, P1A3I5S3 0,482, P1A2I5S3 0,479, P1A3I6S3 0,487, P1A2I6S3 0,485, contra Leiden 0,519, Louvain 0,494, Infomap 0,475, LabelPropagation 0,444 e a melhor variante anterior (P1A2I3S2 + M6) 0,404. Tempos com I4: AmazonComputers 1.613–1.937 s (I3: 1.841 s), CoauthorPhysics 190–288 s (I3: 396 s), CoauthorCS 14–25 s (I3: 31–53 s); fundir mais também deixa o método mais rápido.

**Email-Eu-core / Polblogs** (S3, AMI e K): A2 I3 0,559 (10) / 0,706 (2); A2 I4 0,487 (6) / 0,702 (3); A2 I5 0,525 (10) / 0,702 (3); A3 I3 0,487 (8) / 0,714 (2); A3 I4 0,426 (5) / 0,711 (3); A3 I5 0,501 (12) / 0,704 (4). I6 = I4 nesses dois grafos.

**Conclusão 3:** a fragmentação era causada pela insularidade. Com I4/I5, o K cai de centenas para a ordem de grandeza do GT e do Leiden (11–50), e o AMI nos grafos reais sobe de 0,05 a 0,14. A distância para o Leiden cai de 0,07–0,18 para 0,01–0,07, e o método o supera em LastFMAsia (P1A3I4S3 0,630 contra 0,624) e AmazonComputers (P1A3I5S3 0,549 e P1A2I4S3 0,548 contra 0,543). Na média dos 7 grafos, P1A3I4S3 empata com o Louvain (0,494) e fica acima de Infomap e LabelPropagation. Nos 8 benchmarks principais, I4/I5 também são as melhores.

### Pergunta 4 — Por que I4/I5 pioram os sintéticos?

Grafos em que I1 e I4 diferem (P1A3, S3, NMI e K):

| Grafo | I1 | I4 | I5 | I6 |
|-------|----|----|----|----|
| F1 (anel de 24 cliques K5) | 1,000 (24) | 0,878 (12) | 0,878 (12) | **1,000 (24)** |
| F1b | 0,991 (24) | 0,869 (12) | 0,869 (12) | 0,981 (24) |
| F1d | 1,000 (24) | 0,878 (12) | 0,878 (12) | **1,000 (24)** |
| F2 (hub K100 + cliques) | 1,000 (24) | 0,695 (4) | 0,695 (4) | **1,000 (24)** |
| LFR1 | 0,934 (10) | **0,965 (8)** | 0,965 (8) | 0,919 (10) |
| LFR2 | 0,365 (5) | **0,508 (9)** | 0,501 (10) | 0,477 (9) |
| Celegans | 0,065 (2) | 0,313 (5) | **0,368 (12)** | 0,294 (5) |

**Conclusão 4:** I4/I5 herdam o **limite de resolução** do termo nulo (Fortunato & Barthélemy, 2007). No anel de cliques, para cliques pequenas, a aresta que liga duas cliques vizinhas já excede a ligação esperada ao acaso, e o teste funde pares de cliques. O método tem uma informação que a modularidade não tem, os triângulos: essas cliques se ligam por uma aresta solta, sem nenhum triângulo cruzado. A **I6** (termo nulo exigindo T_cross > 0) usa isso e mantém os sintéticos intactos (0,790, igual a I1/I2), recuperando parte do ganho nos reais (CoauthorCS 0,548, Cora 0,425, LastFMAsia 0,628).

### Síntese e recomendação

| Insularidade | Reais grandes | Principais pequenos | Sintéticos (anel de cliques) | Email-Eu-core |
|--------------|---------------|---------------------|------------------------------|---------------|
| I1–I3 | fragmenta (K de centenas) | médio | bom (I1/I2) | I3 melhor |
| **I4** | **melhor** | **melhor** | perde (limite de resolução) | pior |
| I5 | quase igual a I4 | igual a I4 | perde | médio |
| **I6** | intermediário | quase igual a I4 | **bom** | igual a I4 |

Recomendação para a monografia (Pendência 11 em [decisoes.md](decisoes.md#pendências-e-questões-em-aberto)): **P1A3I4S3** como variante principal para grafos reais, **P1A3I6S3** como variante robusta (não sofre o limite de resolução nos casos de cliques ligadas por arestas soltas), e a sequência S2 → S3 → I4/I6 como a narrativa de evolução: primeiro o objetivo premiava fragmentar (INV-001), depois a insularidade impedia as fusões que o objetivo corrigido pedia (INV-002), e por fim um critério com termo nulo e evidência triangular resolveu os dois casos.

---

## INV-003 — Onde ainda perdemos para o Leiden?

**Data:** 2026-11-03 · **Código:** o mesmo da INV-002 (S3, M6 default, I4–I6). Scripts e saídas em `results/investigacao_lacunas/` (`diagnostico.py`, `fusoes_leiden.py`; locais).

### Ponto de partida

Com P1A3I4S3, o AMI médio nos 7 grafos reais é 0,494, contra 0,519 do Leiden. Perdemos em 5 dos 7 grafos: AmazonPhoto (0,629 × 0,698), CoauthorCS (0,568 × 0,605), CoauthorPhysics (0,457 × 0,485), Cora (0,450 × 0,473) e PubMed (0,190 × 0,204).

### Pergunta 1 — O otimizador acha um twins pior que o do Leiden?

Experimento: twins (A3, S3) de GT, Leiden, Louvain e P1A3I4S3 com `./sim` (`diagnostico.py`, saída `e123_P1A3I4S3.md`).

| Grafo | twins GT | twins Leiden | twins nosso | σ_S3 Leiden / nosso | τ_A3 Leiden / nosso | K Leiden / nosso |
|-------|---:|---:|---:|---:|---:|---:|
| Cora | 0,447 | 0,637 | **0,659** | 0,815 / 0,792 | 0,782 / 0,832 | 27 / 16 |
| LastFMAsia | 0,581 | 0,690 | **0,717** | 0,819 / 0,810 | 0,843 / 0,885 | 27 / 17 |
| PubMed | 0,257 | 0,516 | **0,537** | 0,792 / 0,752 | 0,651 / 0,713 | 40 / 13 |
| CoauthorCS | 0,573 | 0,641 | **0,645** | 0,750 / 0,737 | 0,854 / 0,875 | 27 / 15 |
| AmazonPhoto | 0,540 | 0,659 | **0,667** | 0,774 / 0,728 | 0,851 / 0,916 | 14 / 13 |
| CoauthorPhysics | 0,488 | 0,595 | **0,603** | 0,718 / 0,695 | 0,829 / 0,868 | 24 / 15 |
| AmazonComputers | 0,407 | 0,505 | **0,551** | 0,683 / 0,624 | 0,739 / 0,882 | 17 / 11 |

**Com A2** (P1A2I4S3, twins com `--A2`; `e123_P1A2I4S3.md`), o padrão se repete: τ_A2 da nossa partição é maior que o do Leiden nos 7 grafos (ex.: CoauthorCS 0,959 × 0,929; AmazonComputers 0,949 × 0,861), σ é menor nos 7 e a homogeneidade também (0,03–0,11 abaixo). O twins nosso é maior em 5 dos 7; em CoauthorCS (0,694 × 0,697) e CoauthorPhysics (0,659 × 0,669) é **menor**, ou seja, com A2 há também uma falha de otimização nesses dois grafos.

**Conclusão 1:** nos 7 grafos, a nossa partição tem twins **maior** que a do Leiden e a do GT. Ela troca σ (sempre menor que o do Leiden) por τ (sempre maior), com K menor. A diferença de AMI não vem de o otimizador falhar em achar twins alto; vem de o twins preferir partições que se afastam do GT.

### Pergunta 2 — Que tipo de erro cometemos?

Mesmas partições, homogeneidade (cada comunidade tem uma só classe?) e completude (cada classe está numa só comunidade?):

| Grafo | homog. Leiden / nosso | complet. Leiden / nosso |
|-------|---:|---:|
| Cora | 0,627 / 0,547 | 0,390 / 0,389 |
| LastFMAsia | 0,652 / 0,628 | 0,607 / 0,638 |
| PubMed | 0,396 / 0,307 | 0,138 / 0,138 |
| CoauthorCS | 0,624 / 0,584 | 0,589 / 0,554 |
| AmazonPhoto | 0,763 / 0,666 | 0,644 / 0,598 |
| CoauthorPhysics | 0,703 / 0,630 | 0,371 / 0,358 |
| AmazonComputers | 0,631 / 0,551 | 0,478 / 0,521 |

Acerto por vértice (rótulo majoritário da comunidade) por faixa de grau e por participação em triângulos: perdemos para o Leiden em **todas** as faixas, inclusive grau ≥ 16 e vértices com triângulos (AmazonPhoto, grau ≥ 16: 0,809 × 0,879; CoauthorPhysics, com triângulos: 0,859 × 0,897). Vértices de grau 1 ou sem triângulos não concentram o erro.

**Conclusão 2:** o erro principal é **juntar classes diferentes do GT** (homogeneidade 0,02–0,10 menor, completude parecida) em comunidades grandes, não alocar mal vértices periféricos (Etapa 2). É um erro de escala das comunidades, não de borda.

### Pergunta 3 — O twins pede essas fusões?

Experimento (`fusoes_leiden.py`, saídas `e4_<grafo>.md`): partir da partição do Leiden e aplicar, uma a uma, a fusão de comunidades adjacentes que mais aumenta o twins, até nenhuma aumentar.

| Grafo | K Leiden → final | twins Leiden → final | AMI Leiden → final (máx.) | twins nosso |
|-------|---:|---:|---:|---:|
| Cora | 27 → 17 | 0,637 → 0,646 | 0,473 → 0,486 (0,495) | 0,659 |
| LastFMAsia | 27 → 18 | 0,690 → 0,704 | 0,624 → **0,644** (0,646) | 0,717 |
| PubMed | 40 → 31 | 0,516 → 0,528 | 0,204 → **0,230** | 0,537 |
| CoauthorCS | 27 → 22 | 0,641 → 0,646 | 0,605 → 0,606 (0,615) | 0,645 |
| AmazonPhoto | 14 → 12 | 0,659 → 0,660 | 0,698 → 0,652 | 0,667 |

Observações:

- Em 4 dos 5 grafos, as fusões que o twins pede a partir do Leiden **melhoram** o AMI, que fica acima do próprio Leiden e acima do nosso (Cora 0,486 × 0,450; PubMed 0,230 × 0,190; LastFMAsia 0,644 × 0,630; CoauthorCS 0,606 × 0,568). Na escala das fusões, perto de uma boa partição, o twins está alinhado com o GT.
- Mesmo assim, o nosso pipeline termina com twins ainda maior (exceto CoauthorCS, em que o ótimo local a partir do Leiden tem twins 0,6459 contra 0,6451 do nosso, o que é uma falha do otimizador). O twins mais alto que achamos está em outra região, com pior AMI.
- No AmazonPhoto, a primeira fusão junta duas comunidades grandes do Leiden: σ cai 0,041, τ sobe 0,049, o twins sobe 0,0006 e o AMI cai 0,049. Uma fusão de comunidades grandes é aceita por um ganho mínimo.

**Por que τ empurra para fundir:** com A1/A3, η_v = t_vk / (t_vk + t_max), em que t_max é o maior número de triângulos de v em outra comunidade. Fundir a comunidade de v com outra só aumenta t_vk e só diminui t_max, e com K = 1 todo vértice com triângulos tem η = 1. Assim τ é **máximo com K = 1** e não tem termo nulo, o mesmo defeito que a "fração interna" tinha na INV-001 (Pergunta 4). Com S3, σ passou a punir colapsar, mas τ continua premiando. O equilíbrio do produto fica num K menor que o do GT e o do Leiden.

Quanto de peso em τ faz o Leiden empatar com a nossa partição no critério σ·τ^α: α* = ln(σ_L/σ_n) / ln(τ_n/τ_L) = 0,45 (Cora), 0,21 (LastFMAsia), 0,57 (PubMed), 0,72 (CoauthorCS), 0,83 (AmazonPhoto), 0,73 (CoauthorPhysics), 0,51 (AmazonComputers). Com o expoente atual (α = 1), τ pesa mais do que o necessário em todos os 7 grafos.

**Conclusão 3:** a lacuna restante para o Leiden tem duas causas, nesta ordem:

1. **τ sem termo nulo** premia comunidades grandes. O twins prefere partições com K menor e homogeneidade pior. É a mesma correção que S3 fez em σ, agora em τ.
2. **Ponto de partida**: a partir de uma partição fina e boa (a do Leiden), o twins melhora o AMI em 4 de 5 grafos. O nosso pipeline, que parte do fecho triangular (Etapa 1), chega a outra região. Em CoauthorCS há também uma pequena falha de otimização (twins abaixo do ótimo local a partir do Leiden).

### Próximos passos (dependem do autor)

1. **τ com termo nulo (nova variante A4).** Exemplo: η_v = t_vk/t_v − (esperado de t_vk/t_v ao acaso, como vol_k/2m ou a fração de triângulos esperada em C_k). Testar primeiro em partições prontas (como a INV-001 fez para S3): GT, Leiden, nossa, K = 1 e singletons.
2. **Ponto de partida melhor**: experimento sem mudar o método, com um modo de diagnóstico que lê uma partição inicial e roda só as Etapas 3 ↔ 4. Se a partir do Leiden o nosso refinamento chegar acima do Leiden, vale considerar uma Etapa 1 com movimento local (estilo Louvain em σ_S3, O(m) por passada), mantendo o fecho triangular como alternativa.
3. **Peso de τ** (σ·τ^α) só como experimento de sensibilidade. A causa é estrutural (item 1), e um expoente ajustado por grafo não generaliza.

---

## INV-004 — Que atratividade corrige a INV-003 sem virar uma comparação global?

**Data:** 2026-11-03 · **Código:** o mesmo da INV-003, mais `sim --tau-alt` (`tau_alt.c`, só avaliação). Scripts e saídas em `results/investigacao_atratividade/` (`prontas.py` → `t1.md`; `fusoes.py`/`t2.sh` → `t2_<objetivo>.tsv`; locais).

### Restrição do autor

A atratividade existe para **não** comparar o vértice com o grafo inteiro, que é o que dá à modularidade o limite de resolução (por exemplo, no anel de cliques, a modularidade prefere juntar duas cliques vizinhas). Um termo nulo global em τ (vol_k/2m) contraria essa ideia. Por isso, além do termo global como referência, foram testados termos **regionais** (só a comunidade e as vizinhas) e **do próprio vértice**.

### Candidatas

Para v em C_k, com t_{v,i} de A3 (triângulos internos de C_i que tocam N[v], mais os quase contidos):

| Nome | η_v | Escopo do termo de comparação |
|------|-----|------------------------------|
| A2 (atual) | 1 / #{i : t_{v,i} ≥ t_{v,k}} | posição de k no ranking de v |
| A3 (atual) | t_{v,k} / (t_{v,k} + t_max) | rival mais forte de v |
| G1 | t_{v,k}/Σ_i t_{v,i} − vol_k/2m | global (referência) |
| R1 | t_{v,k}/Σ_i t_{v,i} − vol_k/vol(R_k), R_k = C_k ∪ comunidades adjacentes | regional (cf. modularidade local de Muff, Rao e Caflisch, 2005) |
| R1t | idem, com volume triangular | regional |
| R1r | η de A3 − vol_k/vol(R_k) | rival + regional |
| L1 | t_{v,k}/Σ_i t_{v,i} − (d_{v,k}/d_v)² | vizinhança de v |
| **O1** | o_{v,k} / (o_{v,k} + o_max), o = triângulos **que contêm v** | rival mais forte de v (como A1, sem o alcance por N[v]) |
| O2 | o_{v,k}/Σ_i o_{v,i} − vol_k/vol(R_k) | próprio + regional |

Também foi avaliado σ_S3 sozinho (τ = 1), para medir se o τ acrescenta informação.

### Achado preliminar — o τ atual não é neutro no anel de cliques

No F1 (24 cliques K5 em anel), juntar as cliques em pares **aumenta** τ_A3 de 0,933 para 0,967, e o twins (A3, S3) prefere a partição em pares (0,842 contra 0,810 do GT). O motivo é a definição de t_{v,k}: ela conta os triângulos que **tocam a vizinhança fechada** de v, não os que contêm v. O vértice-ponte b é vizinho de b′, da clique seguinte, e por isso "vê" os triângulos daquela clique como uma comunidade rival (t_max > 0). Fundir as duas elimina a rival. Contando só os triângulos que contêm v (O1), a aresta-ponte não está em nenhum triângulo, e τ fica em 1,000 nas duas partições, ou seja, neutro, como a intuição da atratividade supõe.

Nas rodadas antigas, o que protegia o anel era a integridade S2 (densidade, que cai ao fundir) e a insularidade I1–I3, não o τ. Com S3, quem prefere fundir no anel é o σ_S3, que tem termo nulo global e herda o limite de resolução (GT − pares = −0,0038 em F1).

### T1 — partições prontas

Para cada objetivo (σ_S3 · τ′), em cada grafo real: ρ de Spearman entre o objetivo e o AMI nas partições não triviais (6 SOTA + 6 nossas) e o AMI da partição que o objetivo escolheria.

| Objetivo | ρ médio (7 reais) | AMI da escolhida (média) | Anel F1: GT − pares | F1: GT − um par |
|----------|-----:|-----:|-----:|-----:|
| σ_S3 sozinho | 0,74 | 0,519 | −0,0038 | −0,0003 |
| A2 (atual) | 0,65 | 0,500 | −0,0038 | −0,0003 |
| A3 (atual) | 0,65 | 0,498 | −0,0326 | −0,0027 |
| **O1** | **0,75** | **0,519** | −0,0038 | −0,0003 |
| G1 | 0,58 | 0,510 | +0,0039 | +0,0003 |
| R1 | 0,59 | 0,508 | −0,0313 | +0,0034 |
| R1t | 0,58 | 0,508 | −0,0313 | +0,0034 |
| R1r | 0,60 | 0,508 | −0,0313 | +0,0034 |
| O2 | 0,57 | 0,515 | −0,0025 | +0,0058 |
| L1 | −0,27 | 0,412 | +0,0334 | +0,0028 |
| (modularidade Q) | 0,72 | 0,519 | −0,0038 | −0,0003 |

K = 1 fica em 0 em todos. Singletons ficam em ≈ 0 (não avaliados nos 3 grafos com mais de 15 mil vértices: com A3, eles criam uma entrada de t_vk por comunidade vizinha, mais de 11 GB).

- **A2 e A3 são as que pior ordenam as partições** dos grafos reais (ρ 0,65), abaixo de σ sozinho. No F1, A2 é neutra (GT − pares igual ao de σ): o vértice-ponte enxerga a clique vizinha, mas com menos triângulos, então k continua em 1.º no ranking e η = 1 nas duas partições. No F1b (cliques de tamanhos diferentes) e no F2 deixa de ser neutra (F1b: −0,0232, entre σ e A3). É o efeito da INV-003: prefere as nossas partições com K pequeno.
- **O1 ordena tão bem quanto σ e Q** (ρ 0,75) e não tem viés por fundir.
- Termos nulos (G1, R1, O2) **pioram** a ordenação nos reais (ρ 0,57–0,60).
- **L1** (termo do próprio vértice) acerta o anel, mas é inútil nos reais (ρ < 0): todo vértice com a vizinhança inteira dentro da comunidade recebe η ≈ 0, então ela pune exatamente as comunidades boas.

### T2 — fusões gulosas guiadas por cada objetivo (aproxima a Etapa 4)

A partir de uma partição inicial, aplica a fusão de comunidades adjacentes de maior ganho até nenhuma aumentar o objetivo. AMI inicial → final (K final):

| Início / grafo | σ | A2 | A3 | O1 | G1 | R1 / R1r | O2 |
|----------------|---|----|----|----|----|----------|----|
| GT / F1 (24 cliques) | 0,817 (13) | 0,817 (13) | 0,817 (13) | 0,817 (13) | **1,000 (24)** | **1,000 (24)** | **1,000 (24)** |
| GT / F1b | 0,799 (13) | 0,799 (13) | 0,799 (13) | 0,799 (13) | **0,981 (24)** | **0,981 (24)** | **0,981 (24)** |
| GT / F2 (hub + cliques) | 0,664 (4) | 0,664 (4) | 0,664 (4) | 0,664 (4) | 0,712 (5) | 0,587 (3) | 0,587 (3) |
| Leiden 0,473 / Cora | 0,471 | 0,483 | **0,486** | 0,480 | 0,472 | 0,459 | 0,476 |
| Leiden 0,624 / LastFMAsia | 0,619 | 0,632 | **0,644** | 0,640 | 0,624 | 0,624 | 0,624 |
| Leiden 0,204 / PubMed | 0,204 | 0,226 | **0,230** | 0,206 | 0,204 | 0,202 | 0,205 |
| Leiden 0,605 / CoauthorCS | 0,605 | **0,609** | 0,606 | **0,609** | 0,605 | 0,605 | 0,605 |
| Leiden 0,698 / AmazonPhoto | 0,698 | 0,698 | 0,652 | 0,698 | 0,698 | **0,706** | 0,698 |
| fina (I3) 0,400 / Cora | 0,424 | 0,419 | **0,441** | 0,424 | 0,421 | 0,428 | 0,418 |
| fina (I3) 0,597 / LastFMAsia | 0,617 | 0,618 | **0,626** | 0,618 | 0,599 | 0,612 / 0,602 | 0,593 |

(F1d = F1. "fina" = partição P1A3I3S3, K 68 e 46.)

### Conclusões

1. **Nenhuma candidata vence em tudo.** Há um conflito entre os dois objetivos:
   - Nos **anéis de cliques**, só um termo de comparação além do vértice (regional R1/O2 ou global G1) impede as fusões numa dinâmica gulosa. Uma fusão isolada aumenta vol_k/vol(R_k) para os vértices fundidos.
   - Nos **grafos reais**, esses termos não ajudam e às vezes atrapalham (R1 em Cora: 0,473 → 0,459).
2. **O1 (triângulos próprios, forma de rival de A1) é a melhor atratividade local:**
   - Ordena as partições reais tão bem quanto σ e Q (ρ 0,75 contra 0,65 de A3).
   - Nunca piorou o AMI partindo do Leiden (0 a +0,016); A3 piora o AmazonPhoto em 0,046.
   - É neutra no anel de cliques, como a intuição da atratividade supõe.
   - Fica abaixo de A3 nos ganhos de Cora e PubMed partindo do Leiden.
   - Não impede sozinha o limite de resolução do σ_S3 no anel. Nesse caso a proteção continua com a insularidade (I6, DEC-037).
3. **O t_{v,k} atual (alcance por N[v]) é o que faz o τ preferir fundir comunidades vizinhas**, tanto no anel quanto nos reais. É uma propriedade da definição de A1/A3, não do otimizador.
4. **R1 / R1r / O2** são a alternativa se o objetivo for que o próprio twins (sem I6) resista ao limite de resolução. O custo é não ganhar nada nos reais.
5. **Ressalvas:**
   - T1 usa partições do Leiden e do Louvain, que otimizam algo próximo de σ_S3; isso favorece σ e Q na ordenação.
   - T2 é uma aproximação da Etapa 4 (fusões gulosas a partir de partições fixas), não o pipeline completo.
   - Nenhuma candidata foi implementada no `optim`.

### T3 — A4 e A5 no pipeline completo (DEC-038)

O1 e O2 foram implementadas como A4 e A5 (`--A4`, `--A5`). A A5 recebeu um truncamento por comunidade (τ_k ≥ 0) depois da primeira rodada: sem ele, τ < 0 faz o produto σ·τ premiar σ < 0 (LFR4: Etapa 3 com σ = −0,13, τ = −0,42 e twins = +0,055; K final = 1).

AMI (K), P1, S3 — benchmarks pequenos (`compara_base43.py`):

| Atratividade | 8 principais, I4 | 8 principais, I6 | F com GT (22), I4 / I6 | Email-Eu-core, I4 |
|--------------|-----:|-----:|-----:|-----:|
| A2 | 0,608 | 0,594 | 0,758 / 0,792 | 0,487 (6) |
| A3 | **0,609** | **0,604** | 0,759 / 0,793 | 0,426 (5) |
| A4 | 0,572 | 0,567 | 0,758 / 0,792 | **0,543** (8) |
| A5 truncada | 0,576 | 0,564 | 0,758 / 0,792 | 0,510 (7) |

Nos anéis (F1, F2), o resultado é o mesmo para A3, A4 e A5: com I4, fundem em pares (K 12 e 4); com I6, ficam intactos. Por grafo, A4/A5 ganham em LFR1 (I4: 0,959 → 1,000 com A4) e LFR2 (0,477 → 0,574) e perdem em Karate (1,000 → 0,833), LFR3 (0,352 → 0,251) e Dolphins (A4: 0,568 → 0,438).

Grafos reais rápidos, AMI (K), I4 / I6:

| Grafo | A2 | A3 | A4 | A5 truncada |
|-------|----|----|----|-------------|
| Cora | 0,449 (16) / 0,419 | **0,450** (16) / 0,425 | 0,445 (18) / 0,421 | 0,438 (20) / 0,424 |
| LastFMAsia | 0,609 (16) / 0,614 | **0,630** (17) / 0,628 | 0,623 (18) / 0,609 | 0,602 (16) / 0,592 |
| PubMed | 0,183 (11) / **0,193** | **0,190** (13) / 0,185 | 0,167 (13) / 0,179 | 0,176 (15) / 0,168 |
| CoauthorCS | 0,547 (13) / 0,534 | **0,568** (15) / 0,548 | 0,541 (15) / 0,524 | 0,543 (15) / 0,527 |

| AmazonPhoto | 0,632 (14) / 0,633 | 0,629 (13) / 0,627 | 0,660 (13) / 0,658 | **0,666** (13) / 0,665 |
| CoauthorPhysics | **0,473** (11) / 0,463 | 0,457 (15) / 0,445 | 0,442 (13) / 0,427 | 0,445 (14) / 0,426 |
| AmazonComputers | 0,548 (10) / 0,542 | 0,535 (11) / **0,553** | 0,527 (14) / 0,529 | 0,545 (12) / 0,547 |
| **Média dos 7** | 0,492 / 0,485 | **0,494** / 0,487 | 0,486 / 0,478 | 0,488 / 0,478 |

Tempos (I4): CoauthorCS A2 13 s, A3 25 s, A4 11 s, A5 14 s; AmazonComputers A2 1.613 s, A3 1.936 s, A4 747 s, A5 1.221 s; CoauthorPhysics A2 190 s, A3 287 s, A4 130 s, A5 221 s. Rodadas `a45_reais` (A4; A5 sem truncamento só nos 4 rápidos) e `a5t_reais` (A5 truncada).

**Sobre A2:** em T1 e T2 ela fica entre σ e A3 (ordena como A3, ρ 0,65; partindo do Leiden ganha menos que A3 em Cora/PubMed/LastFMAsia, mas não derruba o AmazonPhoto e é a melhor no CoauthorCS). No pipeline empata com A3 (8 principais 0,608 × 0,609; 7 reais 0,492 × 0,494) e é a melhor em Email-Eu-core com I3 (0,559). Usa o mesmo t_{v,k} de A1/A3, com o mesmo alcance por N[v]; a forma de ranking amortece o efeito de eliminar a rival quando k continua em 1.º lugar.

**A6 (A2 com triângulos próprios), comparação 2 × 2** (I4; rodadas `a6_*`). A6 por grafo: Cora **0,453** (maior AMI nosso no Cora), LastFMAsia 0,627, PubMed 0,189, CoauthorCS 0,544, AmazonPhoto 0,659, CoauthorPhysics 0,450, AmazonComputers 0,504 (I6: média 0,479). Email-Eu-core 0,511 (I4) / 0,549 (I3).

| | t_{v,k} com alcance por N[v] | t_{v,k} só com triângulos próprios |
|---|---|---|
| **η por razão** (rival mais forte) | A3: 7 reais **0,494**, 8 principais **0,609** | A4: 0,486, 0,572 |
| **η por ranking** (empates) | A2: 0,492, 0,608 | A6: 0,489, 0,584 |
| Tempo AmazonComputers (I4) | A3 1.936 s, A2 1.613 s | A4 747 s, A6 661 s |

A definição de t_{v,k} pesa mais que a forma de η: trocar o alcance por triângulos próprios custa 0,003–0,008 de AMI médio nos reais e 0,02–0,04 nos 8 principais, com qualquer das duas formas; trocar a forma (razão ↔ ranking) muda 0,002–0,003 nos reais. Em troca, os triângulos próprios deixam o método 2,4–2,9× mais rápido no maior grafo.

**Conclusão de T3:** no pipeline, A4 e A5 ficam **0,006–0,009 abaixo** de A3 na média dos 7 reais e 0,03–0,04 abaixo nos 8 principais, ao contrário do que T1 e T2 indicavam. São as melhores no AmazonPhoto (A5 0,666, maior AMI nosso nesse grafo) e no Email-Eu-core, e as mais rápidas (A4: 2,0–2,6× mais rápida que A3 nos grafos grandes). O motivo provável é que as fusões da Etapa 4 são decididas pela **insularidade** (I4/I6), não pelo twins; o τ só age nos movimentos de vértices (Etapas 2, 3 e 5). T2 simulou fusões guiadas pelo twins, que o pipeline não faz. Nos movimentos de vértices, o alcance por N[v] de A3 parece dar um sinal útil (é uma hipótese, não testada). A favor de A4/A5: Email-Eu-core (+0,08 a +0,12 com I4), LFR1/LFR2 e o custo (CoauthorCS 2× mais rápido).

### Próximos passos (dependem do autor)

1. (Feito: DEC-038, T3.) Implementar **O1 como A4** no `optim` (t_{v,k} só com triângulos que contêm v). A atualização é mais barata que a de A1/A3: mover v mexe só nos vértices dos triângulos de v, sem os vizinhos deles. Depois, rodar o pipeline completo nos reais, nos 43 benchmarks e nos anéis, com I4 e I6.
2. Opcional: implementar O2 (ou R1r) como A5, para comparar no pipeline a alternativa "τ resiste ao limite de resolução sem depender da insularidade".

---

## INV-005 — A perda restante está no posicionamento dos vértices ou nas fusões?

**Data:** 2026-11-03 · **Código:** M7 (DEC-039), partições de P1A3I4S3 da rodada `m7_reais` (idênticas às de `i45_reais`). Scripts em `results/investigacao_lacunas/` (`pos_processamento.py` → `inv005_P1A3I4S3.md`; `twins_pos.py` → `inv005_twins.txt`; locais).

### Experimento 1 — pós-processar a nossa partição com modularidade

A partir da partição final, com `leidenalg` (modularidade): (a) só movimentos de vértices, até estabilizar, sem criar nem juntar comunidades; (b) Leiden completo usando a nossa partição como inicial. Comparação com o Leiden do zero.

| Grafo | Nossa | + movimentos de vértices | + Leiden completo (K) | Leiden do zero (K) |
|-------|-----:|-----:|-----:|-----:|
| Cora | 0,450 | 0,450 | **0,483** (30) | 0,473 (27) |
| LastFMAsia | 0,630 | 0,632 | **0,640** (27) | 0,624 (27) |
| PubMed | 0,190 | 0,190 | 0,202 (50) | **0,204** (40) |
| CoauthorCS | 0,568 | 0,590 | **0,637** (36) | 0,605 (27) |
| AmazonPhoto | 0,629 | 0,692 | 0,693 (15) | **0,698** (14) |
| CoauthorPhysics | 0,457 | 0,461 | **0,490** (29) | 0,485 (24) |
| AmazonComputers | 0,535 | 0,545 | **0,550** (18) | 0,543 (17) |
| **Média** | 0,494 | 0,509 | **0,528** | 0,519 |

- **A nossa partição é um ponto de partida melhor que o do Leiden.** O Leiden partindo dela supera o Leiden do zero em 5 dos 7 grafos e na média (0,528 contra 0,519). A estrutura que o fecho triangular, as fusões e o refino constroem é boa.
- **Só mover vértices** recupera 0,015 de AMI médio, quase tudo no AmazonPhoto (0,629 → 0,692, K inalterado), CoauthorCS (+0,022) e AmazonComputers (+0,010).
- **O resto vem de dividir comunidades**: o Leiden completo aumenta K (CoauthorCS 15 → 36, Cora 16 → 30). O nosso pipeline não tem operação de divisão; uma fusão da Etapa 4 nunca é desfeita.

### Experimento 2 — o twins prefere a posição errada ou o otimizador não a encontrou?

Twins (A3, S3) antes e depois dos movimentos de vértices por modularidade. Vértices movidos contados com o mapeamento de cada comunidade nova para o rótulo antigo majoritário (o `leidenalg` renumera):

| Grafo | Movidos | twins nosso → depois | σ_S3 | τ_A3 | Grau mediano (movidos × todos) |
|-------|-----:|------|------|------|------|
| AmazonPhoto | 764 (10,2%) | 0,667 → 0,660 | 0,728 → 0,773 | 0,916 → 0,853 | 13,5 × 22 |
| CoauthorCS | 1.005 (5,5%) | 0,645 → 0,636 | 0,737 → 0,746 | 0,875 → 0,853 | 4 × 6 |
| AmazonComputers | 1.650 (12,3%) | 0,551 → 0,516 | 0,624 → 0,675 | 0,882 → 0,765 | 14 × 23 |
| Cora | 127 (5,1%) | 0,659 → 0,643 | 0,792 → 0,802 | 0,832 → 0,802 | 2 × 3 |

Em todos, o twins **cai** com a posição melhor: σ sobe e τ desce mais. Não é falha do otimizador: o critério das Etapas 2, 3 e 5 (twins) prefere manter 5–12% dos vértices, em geral de grau abaixo da mediana, na comunidade errada. É o mesmo viés de INV-003 (τ sem termo nulo favorece comunidades grandes), agora medido no nível do vértice.

### Experimento 3 — as fórmulas concordam com o AMI nessas partições?

Mesmas quatro partições por grafo (nossa, + movimentos, + Leiden, Leiden do zero), avaliadas por cada fórmula (`concordancia.py` → `concordancia.md`): ρ de Spearman com o AMI e em quantos grafos a fórmula prefere "nossa + movimentos" a "nossa".

| Fórmula | ρ médio com o AMI | Prefere a partição corrigida |
|---------|-----:|-----:|
| twins A3 (atual) | −0,09 | 0 de 7 |
| **twins A4** | **0,80** | **7 de 7** |
| twins A5 | 0,63 | 7 de 7 |
| twins A6 | 0,43 | 7 de 7 |
| σ_S3 · √τ_A3 | 0,77 | 3 de 7 |
| σ_S3 sozinho | 0,69 | 7 de 7 |
| modularidade Q | 0,69 | 7 de 7 |

Com triângulos próprios (A4–A6), o twins prefere as partições com vértices bem posicionados nos 7 grafos, e A4 concorda com o AMI mais do que a própria modularidade. O viés é específico de A1–A3 (alcance por N[v], INV-004); reduzir o peso de τ_A3 (σ·√τ) melhora a ordenação, mas ainda prefere a posição errada em 4 dos 7 grafos.

### Experimento 4 — com A4/A5, o pipeline chega ao ótimo do próprio objetivo?

Partições finais de P1A4I4S3 e P1A5I4S3 + movimentos de vértices por modularidade, avaliadas com o twins da mesma variante (`otimizador.py` → `otimizador.md`):

| Grafo | A4: twins antes → depois | A4: AMI | A5: twins antes → depois | A5: AMI |
|-------|------|------|------|------|
| Cora | 0,4389 → 0,4374 | 0,445 → 0,447 | 0,3671 → 0,3662 | 0,438 → 0,443 |
| LastFMAsia | 0,4598 → 0,4597 | 0,623 → 0,625 | 0,3659 → 0,3652 | 0,602 → 0,613 |
| PubMed | 0,1803 → 0,1793 | 0,167 → 0,166 | 0,1126 → 0,1108 | 0,176 → 0,178 |
| CoauthorCS | 0,5962 → **0,6001** | 0,541 → **0,574** | 0,5294 → **0,5340** | 0,543 → **0,575** |
| AmazonPhoto | 0,7079 → 0,7081 | 0,660 → 0,673 | 0,5988 → 0,5989 | 0,666 → 0,674 |
| CoauthorPhysics | 0,6093 → **0,6150** | 0,442 → 0,456 | 0,5383 → **0,5470** | 0,445 → 0,465 |
| AmazonComputers | 0,5978 → **0,6144** | 0,527 → 0,524 | 0,5217 → **0,5258** | 0,545 → 0,548 |

Nos quatro grafos maiores, uma sequência de movimentos de vértices leva a twins **maior** que o da partição final do nosso pipeline, ou seja, com A4/A5 o pipeline para num ótimo local do próprio objetivo. Isso não prova que exista um único movimento que melhore o twins a partir da nossa partição (a sequência por modularidade pode passar por passos que pioram o twins), mas mostra que a busca local da Etapa 3, um vértice por vez, não alcança partições que o objetivo prefere.

### Conclusões

1. **Não há erro de implementação evidente**; há duas limitações de método, ambas mensuráveis:
   - **(a) posicionamento de vértices** (custo médio de 0,015 de AMI; 0,063 no AmazonPhoto). Com A3, a causa é a **fórmula**: o τ_A3 segura vértices periféricos em comunidades grandes (Experimentos 2 e 3). Com A4/A5, a fórmula já prefere a posição certa, e a causa é a **busca**: o refino um vértice por vez para num ótimo local (Experimento 4);
   - **(b) ausência de divisão:** fusões irreversíveis deixam comunidades que juntam classes do GT (custo de mais ~0,019).
2. **Resultado relevante para a monografia:** usada como inicialização do Leiden, a partição do método supera o Leiden do zero (0,528 contra 0,519 de AMI médio; confirmado com 10 sementes, desvio 3–10× menor). Em troca, o híbrido herda o limite de resolução (anéis de cliques com I6: 0,995 → 0,791) e piora nos benchmarks pequenos (0,609 → 0,591). Proposta completa para o orientador em [proposta_hibrido.md](proposta_hibrido.md).

### Próximos passos (dependem do autor)

1. Refino final de vértices com um critério sem o viés de τ (ganho de modularidade ou de σ_S3, O(1) por candidato), como etapa opcional atrás de flag. Estimativa pelo Experimento 1: +0,015 de AMI médio.
2. Etapa de divisão (refinamento dentro de cada comunidade, como a fase de refinamento do Leiden), para permitir desfazer fusões. Estimativa: até +0,034 de AMI médio, junto com o item 1. **Feito em INV-006 / DEC-040** (refino guiado pelo twins, não pela modularidade): +0,010 com P1A3I4S3.
3. Alternativa sem mudar o pipeline: apresentar o método como inicializador do Leiden (híbrido), com o resultado acima.

---

## INV-006 — Um refino independente, guiado pelo twins, recupera a lacuna?

**Data:** 2026-11-04 · **Código:** DEC-040 (Etapa 6, `--refino`) sobre DEC-039 · **Pergunta do autor:** em vez de usar o Leiden (que otimiza modularidade, justamente o objetivo que o trabalho quer superar), criar uma fase de refino própria. INV-005 apontou duas limitações de busca: o refino só move um vértice por vez e nenhuma fusão é desfeita.

### O que foi implementado

Etapa 6 (detalhes em [algoritmo.md › Etapa 6](algoritmo.md#etapa-6--refino-por-twins-com-divisão-e-movimento-de-blocos-opcional---refino)): cada comunidade é decomposta em subcomunidades (fecho triangular no subgrafo induzido + aglomeração pelo critério da I4 dentro da comunidade). Cada subcomunidade é testada **inteira** numa comunidade nova (divisão) ou numa comunidade vizinha, e também a divisão completa. Aceita-se o teste de maior twins, se melhorar. Depois vem a Etapa 3, e repete-se até não haver melhoria. É o mecanismo do refinamento do Leiden com o **nosso** objetivo como critério.

- **R1 (`--refino`):** não move comunidades inteiras.
- **R2 (`--refino-fusao`):** permite também mover uma comunidade inteira para a vizinha (fusão por twins).

Rodadas: `r1_base43`, `r2_base43`, `r1_reais` (fila `results/fila_r1/`); comparação com `m7_base43`/`m7_reais` (mesmo código sem a flag) por `results/investigacao_refino/compara.py` (saída dos reais em `reais.md`).

### Resultado nos 7 grafos reais (AMI médio)

| Variante | Sem refino | R1 | Δ | Melhor/pior/igual | Tempo total (s) |
|----------|-----:|-----:|-----:|:-:|-----:|
| P1A2I4S3 | 0,492 | 0,494 | +0,002 | 4/1/2 | 499 → 911 |
| **P1A3I4S3** | 0,494 | **0,504** | **+0,010** | **7/0/0** | 588 → 1.273 |
| P1A3I6S3 | 0,487 | 0,496 | +0,009 | 7/0/0 | 604 → 1.173 |
| P1A4I4S3 | 0,486 | 0,494 | +0,007 | 6/1/0 | 83 → 174 |
| P1A5I4S3 | 0,488 | 0,482 | −0,005 | 0/7/0 | 203 → 288 |
| P1A6I4S3 | 0,489 | 0,490 | +0,000 | 1/1/5 | 86 → 109 |

Referências na mesma métrica: Louvain 0,494, Leiden 0,519, híbrido (nossa + Leiden) 0,528 (INV-005).

Por grafo, P1A3I4S3 sem → com R1:

| Grafo | AMI | K | Diagnóstico da Etapa 6 |
|-------|-----|---|------|
| Cora | 0,450 → 0,464 | 16 → 17 | — |
| LastFMAsia | 0,630 → 0,634 | 17 → 17 | — |
| PubMed | 0,190 → 0,205 | 13 → 20 | — |
| CoauthorCS | 0,568 → 0,576 | 15 → 18 | 6 passagens, 3 divisões, 31 blocos movidos |
| AmazonPhoto | 0,629 → 0,629 | 13 → 13 | 2 blocos movidos |
| CoauthorPhysics | 0,457 → 0,470 | 15 → 16 | 1 divisão, 37 blocos movidos |
| AmazonComputers | 0,535 → 0,547 | 11 → 28 | 11 divisões, 2 divisões completas, 12 blocos |

O twins sobe em todos os casos (é o critério de aceitação), por exemplo AmazonComputers 0,5506 → 0,5720.

### Resultado nos benchmarks pequenos e nos anéis

| Conjunto | Variante | Sem refino | R1 | R2 |
|----------|----------|-----:|-----:|-----:|
| 8 principais | P1A3I4S3 | 0,609 | **0,622** | 0,614 |
| 8 principais | P1A3I6S3 | 0,604 | 0,617 | 0,614 |
| 8 principais | P1A4I4S3 | 0,572 | 0,587 | 0,594 |
| 4 anéis de cliques | P1A3I6S3 | 0,995 | **0,995** | 0,818 |
| 4 anéis de cliques | P1A4I6S3 | 0,995 | 0,995 | 0,818 |
| 30 grafos com GT (dos 43) | P1A3I6S3 | 0,724 | 0,727 | 0,709 |

Nos principais, o ganho vem dos LFR (P1A3I4S3: LFR4 0,125 → 0,191; LFR3 0,352 → 0,384) e, com A4, do Dolphins (0,438 → 0,533). Leiden do zero nos 8 principais: 0,584.

### Achados

1. **O refino próprio funciona sem modularidade.** P1A3I4S3 ganha em 7 de 7 grafos reais e passa o Louvain (0,504 contra 0,494). A distância para o Leiden cai de 0,025 para 0,015, cerca de 40% da lacuna. O híbrido com o Leiden continua acima (0,528), mas troca o objetivo e perde os anéis.
2. **A proteção contra o limite de resolução se mantém** (anéis com I6: 0,995), porque o R1 nunca funde comunidades inteiras.
3. **R2 confirma que a fusão não pode ser decidida pelo twins.** Com I6, os anéis caem para 0,818: a fusão por twins junta as cliques aos pares. Com A4, os anéis têm τ = 1 (todo triângulo é próprio), e o twins vira σ_S3, que tem limite de resolução como a modularidade (F2: twins 0,508 com as 24 cliques, 0,542 com 4 comunidades). Isso sustenta a divisão de papéis do método: **a insularidade decide as fusões e o twins decide o posicionamento.**
4. **A5 piora com o refino (0/7).** O twins da A5 aceita divisões que reduzem o AMI (K sobe muito: PubMed 15 → 38, CoauthorPhysics 14 → 33). O termo regional vol_k/vol(R_k) favorece comunidades pequenas. A Etapa 6 expõe esse viés, que as Etapas 3↔4 não exploravam. A2/A6 quase não mudam: com η por ranking, os testes de bloco raramente melhoram o twins.
5. **Ainda existe espaço dentro do próprio objetivo.** No CoauthorCS, o twins A4 da partição "nossa + Leiden" (0,616, INV-005) supera o que o R1 alcança (0,602). A busca por blocos é melhor que a de vértices, mas ainda para num ótimo local.
6. **Custo:** cerca de 2× o tempo total (P1A3I4S3: AmazonComputers 418 → 867 s; CoauthorCS 15 → 51 s). Execuções com 3 em paralelo, como a rodada de referência.

### Testes descartados durante a implementação

- **Blocos = fragmentos do fecho triangular, sem aglomeração** (binário de teste, só Cora e CoauthorCS): pior (Cora A4 0,462 → 0,443; A3 0,464 → 0,454). Os fragmentos são pequenos demais para que mover um deles melhore o twins.

### Próximos passos (dependem do autor)

1. Adotar `--refino` nas variantes do texto (Pendência 14).
2. Estender a busca para fechar a distância restante dentro do próprio objetivo (item 5): perturbação e reinício (ILS), ou repetir a Etapa 6 em vários níveis (subcomunidades das subcomunidades).
3. Com o R1, o resultado sobre a A5 muda: além de mais lenta, ela tende a fragmentar. Isso entra na escolha da Pendência 12.

---

## INV-007 — O Twins atual, sozinho, resolve o anel de cliques?

**Data:** 2026-11-27 · **Ferramenta:** `./sim <edges> <partição> --A3 --S3` em partições prontas (cliques consecutivas do anel agrupadas).

| Grafo | Partição | Q | σ | τ | Ω |
|---|---|--:|--:|--:|--:|
| F1 | cliques (GT) | 0,8674 | 0,8674 | 0,9333 | 0,8096 |
| F1 | pares | **0,8712** | **0,8712** | 0,9667 | **0,8422** |
| F1 | trios | 0,8447 | 0,8447 | 0,9778 | 0,8259 |
| F2 | cliques (GT) | **0,0902** | 0,5076 | 0,9566 | 0,4856 |
| F2 | pares | 0,0883 | **0,5088** | 0,9783 | **0,4978** |

**Conclusão:** não. Avaliado isoladamente, Ω (A3/S3) prefere fundir as cliques aos pares. No F1, σ = Q (comunidades iguais), e τ também sobe com as fusões: os 2 vértices de cada clique com aresta para a vizinha têm η = 30/36 = 5/6, e a fusão elimina a alternativa. O resultado do rascunho do orientador (Ω = 1,0 na partição natural, Fig. 1) era da versão por arestas. O método acerta os anéis pela divisão de papéis (Etapa 3 move um vértice; Etapa 6 nunca funde; a insularidade I6 recusa fusões sem triângulo cruzado), coerente com INV-006 (R2: 0,995 → 0,818) e DEC-044 (sem insularidade os anéis seguem 0,999). Registrado na monografia, Seção "O índice Twins como função de avaliação".

**Exemplo de forças opostas (cap. 4, Tabela tab:tradeoff):** K_a + K_5 + v ligado a todo K_5 e a x vértices de K_a. Com a = 100, x = 18: σ prefere C1 (0,0395 × 0,0379), τ prefere C2 (0,9906 × 0,9606), Ω escolhe C1 (0,0380 × 0,0376). Com a = 20, x = 16: Ω escolhe C2 (0,1685 × 0,1513). Na versão triangular, a atratividade puxa v para a clique pequena porque, com v na grande, os vértices da pequena passam a ver os triângulos de v lá (η deles cai para 0,222 no caso a = 100, x = 15).

## INV-008 — A partir de quantas cliques o Twins prefere os pares? (2026-11-28)

**Pergunta:** a preferência de Ω por pares no F1 (INV-007) é só a herança do limite de resolução de Q, ou o Twins é pior?

**Montagem:** anéis de q cliques K5, clique i ligada à i+1 (mod q) por uma aresta (último vértice da i → primeiro da i+1), como o F1 (q = 24). Partições: cada clique; cliques consecutivas aos pares. `./sim <anel> <partição> --A3 --S3` (e `--A4 --S3`), binário com a DEC-045.

| q | Q cliques | Q pares | Ω cliques | Ω pares |
|---|--:|--:|--:|--:|
| 10 | **0,8091** | 0,7545 | **0,7552** | 0,7294 |
| 12 | **0,8258** | 0,7879 | **0,7707** | 0,7616 |
| 14 | **0,8377** | 0,8117 | 0,7818 | **0,7846** |
| 22 | 0,8636 | 0,8636 | 0,8061 | **0,8348** |
| 24 | 0,8674 | **0,8712** | 0,8096 | **0,8422** |
| 40 | 0,8841 | **0,9045** | 0,8252 | **0,8744** |

**Conclusão:** o Twins (A3/S3) prefere os pares a partir de 14 cliques; Q, a partir de 24 (empate em 22). σ = Q (comunidades iguais) herda o limite; τ independe de q (14/15 nas cliques, 29/30 nos pares): os 2 vértices-ponte de cada clique enxergam os triângulos da vizinha pela vizinhança fechada (ativismo A3) e têm η = 5/6. Ω(pares) > Ω(cliques) ⟺ Q_pares/Q_cliques > 28/29. Com A4, τ = 1 nas duas partições e Ω = Q: some a antecipação, fica o limite herdado. A proteção nos anéis vem só da divisão de papéis (DEC-040, INV-006). Usado na monografia, Seção "O índice Twins como função de avaliação".

## INV-009 — Quanto pesa o chute inicial (fecho triangular)? (2026-12-07)

**Pergunta do autor:** qual é o impacto real da partição inicial da Etapa 1? Desenho (DEC-047): otimizador {Leiden-Q, Leiden-Ω sem filtro, nosso pipeline com a Etapa 6} × início {vértices isolados, chute}, mais o chute sozinho (`--so-chute`). Ω = A3/S3. Leiden-Q: 10 sementes, mesma chamada nos dois braços.

AMI médio:

| | Pequenos (9) | Anéis (13) | Reais (7) |
|---|--:|--:|--:|
| Chute sozinho | 0,332 | **0,999** | 0,204 |
| Leiden-Q, isolados | 0,594 | 0,780 | 0,512 |
| Leiden-Q, chute | 0,603 | 0,779 | 0,513 |
| Leiden-Ω, isolados | 0,000 | 0,000 | 0,000 |
| Leiden-Ω, chute | 0,590 | 0,767 | 0,527 (6 grafos¹) |
| Pipeline principal (I6), isolados | 0,013 | 0,000 | — ² |
| Pipeline variante base (I4), isolados | 0,585 | 0,775 | — ² |
| Pipeline principal (I6), chute | 0,627 | **0,999** | 0,496 |
| Pipeline variante base (I4), chute | 0,632 | 0,774 | 0,504 |

¹ `p4_lt_reais` (P1A3I4S3 `--leiden-twins`; sem filtro a I não entra), binário anterior à DEC-045; CoauthorPhysics estourou 4 h. Nos mesmos 6 grafos: Leiden-Q 0,518 (isolados) e 0,522 (chute), principal 0,503, base 0,509.
² A P2 exige matrizes K×K com K ≈ n (inviável no CoauthorPhysics; p3).

Fontes: `results/chute_{pequenos,aneis,reais}`, `chute_lt_*`, `chute_p2_*`, `experiments/chute_leiden_q_*.csv`, `esc_*_r1`, `p4_lt_reais`.

**Leituras:**
1. **Para a modularidade, o chute é indiferente.** Leiden-Q a partir do chute × de isolados: +0,009 nos pequenos (5 melhores, 3 piores, p = 0,38), −0,001 nos anéis (11 de 13 idênticos), +0,001 nos reais (4 × 3, p = 1,0). O Leiden "esquece" o chute: nos anéis ele começa nas cliques verdadeiras e mesmo assim as funde em pares (limite de resolução).
2. **Para o Ω, o chute é necessário.** Partindo de isolados, τ = 0 e Ω = 0 em toda a vizinhança: o Leiden-Ω e o pipeline com I6 não saem do lugar (AMI 0). Só a variante base anda sem o chute, porque a I4 funde por arestas, como um guloso de modularidade, até surgirem triângulos internos (0,585 × 0,632 nos pequenos).
3. **O chute sozinho é fraco, menos nos anéis.** Fragmentado (K de 7 a 535 nos pequenos e de 1.472 a 16.686 nos reais), mas acerta as cliques dos anéis em 12 de 13 grafos (0,999). O que o pipeline principal faz nos anéis é *preservar* o chute: a I6 veta as fusões sem triângulo cruzado. Sem esse filtro, quem parte do mesmo chute perde as cliques (Leiden-Ω 0,767; Leiden-Q 0,779; variante base 0,774).
4. **Conclusão:** o chute é determinante para o Ω (condição necessária de partida), não para a modularidade; e a proteção contra o limite de resolução vem do par chute + I6, não de nenhum dos dois sozinho.
