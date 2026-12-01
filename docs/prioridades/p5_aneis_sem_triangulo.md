# Prioridade 5 — Anéis de cliques ligadas sem formar triângulo

**Pedido da ata:** montar o anel de cliques com vértices que se ligam a outras cliques sem formar triângulo, e verificar se outros algoritmos identificam as cliques tão bem quanto o nosso.

**Resposta curta:** com a insularidade I6, o nosso método recupera as cliques em todos os 11 anéis testados (AMI 1,000), sem nenhum parâmetro, inclusive quando cada vértice tem mais arestas para fora da clique do que para dentro (μ = 0,6). Os métodos de modularidade (Louvain, Leiden, guloso) juntam cliques vizinhas em todos eles (AMI 0,54–0,86). Os únicos que chegam perto são o Leiden com CPM, se o γ for bem escolhido, o Infomap de dois níveis e o LabelPropagation; nenhum dos três acerta todos.

## 1. Por que este teste

O anel de cliques é o exemplo clássico do **limite de resolução** da modularidade (Fortunato e Barthélemy, 2007). Com muitas cliques pequenas, a aresta que liga duas cliques vizinhas já supera o número de ligações esperado ao acaso, e a modularidade prefere fundi-las aos pares.

O nosso método tem uma informação que a modularidade não usa: os triângulos. A insularidade I6 só aceita fundir duas comunidades se houver **triângulo cruzado** entre elas (DEC-037). O anel original (F1) tinha uma única aresta entre cliques vizinhas. O orientador pediu para estressar essa propriedade: muitas ligações entre cliques, todas sem formar triângulo.

## 2. Os grafos

Gerados com `scripts/tcc.py gerar-anel` (DEC-042). Cada grafo tem N cliques completas K_s. Uma ligação entre cliques só é criada se os dois extremos **não tiverem vizinho em comum**, então:

- cada vértice tem no máximo um vizinho em cada outra clique;
- nenhum triângulo usa vértices de cliques diferentes.

O gerador confere isso no fim: o total de triângulos do grafo tem de ser exatamente N·C(s, 3), os das cliques. O ground truth é a clique de cada vértice.

Há dois modos de ligação:

- **Emparelhado (E):** k ligações entre cada clique e a seguinte do anel, como um emparelhamento entre os vértices. Com k = s, todo vértice tem um vizinho na clique anterior e outro na seguinte.
- **Aleatório (A):** e rodadas; em cada uma, todo vértice cria uma ligação para um vértice sorteado de outra clique qualquer. Cada vértice termina com cerca de 2e vizinhos fora da clique.

| Grafo | Cliques × tamanho | Ligações entre cliques | n | m | Arestas entre cliques | μ |
|---|---|---|--:|--:|--:|--:|
| AnelST-E1 | 24 × K5 | emparelhado, k = 1 | 120 | 264 | 24 | 0,09 |
| AnelST-E2 | 24 × K5 | emparelhado, k = 2 | 120 | 288 | 48 | 0,17 |
| AnelST-E3 | 24 × K5 | emparelhado, k = 3 | 120 | 312 | 72 | 0,23 |
| AnelST-E5 | 24 × K5 | emparelhado, k = 5 (todos os vértices) | 120 | 360 | 120 | 0,33 |
| AnelST-A1 | 24 × K5 | aleatório, e = 1 | 120 | 360 | 120 | 0,33 |
| AnelST-A2 | 24 × K5 | aleatório, e = 2 | 120 | 480 | 240 | 0,50 |
| AnelST-A3 | 24 × K5 | aleatório, e = 3 | 120 | 600 | 360 | 0,60 |
| AnelST-G-E6 | 100 × K6 | emparelhado, k = 6 | 600 | 2.100 | 600 | 0,29 |
| AnelST-G-A2 | 100 × K6 | aleatório, e = 2 | 600 | 2.700 | 1.200 | 0,44 |
| F1 (referência) | 24 × K5 | uma aresta entre vizinhas | 120 | 264 | 24 | 0,09 |
| F2 (referência) | 23 × K5 + 1 × K100 | uma aresta entre vizinhas | 215 | 5.204 | 24 | < 0,01 |

μ = fração das arestas que ligam cliques diferentes. Com μ > 0,5 (AnelST-A3), cada vértice tem, em média, mais vizinhos fora da sua clique do que dentro. Pela definição clássica de comunidade "forte" por contagem de arestas, as cliques deixam de ser comunidades. Elas continuam sendo a única estrutura triangular do grafo.

## 3. Resultados

AMI contra as cliques. Louvain, Leiden (Q), Infomap de dois níveis e LabelPropagation: média de 10 sementes. Os demais métodos fazem uma execução (os nossos são determinísticos).

| Grafo | μ | Nosso A3I6 | Nosso A3I4 | Louvain | Leiden (Q) | Guloso (Q) | Walktrap | Infomap 2 níveis | Infomap multinível | LabelProp. | Leiden CPM γ=0,3 |
|---|--:|--:|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| AnelST-E1 | 0,09 | **1,000** | 0,803 | 0,813 | 0,823 | 0,817 | 0,832 | **1,000** | 0,589 | 0,992 | **1,000** |
| AnelST-E2 | 0,17 | **1,000** | 0,803 | 0,811 | 0,821 | 0,777 | 0,752 | **1,000** | 0,589 | 0,983 | **1,000** |
| AnelST-E3 | 0,23 | **1,000** | 0,704 | 0,777 | 0,767 | 0,777 | 0,771 | 0,930 | 0,574 | 0,947 | **1,000** |
| AnelST-E5 | 0,33 | **1,000** | 0,704 | 0,774 | 0,756 | 0,635 | 0,665 | 0,814 | 0,447 | 0,930 | **1,000** |
| AnelST-A1 | 0,33 | **1,000** | 0,850 | 0,858 | 0,859 | 0,862 | 0,834 | 0,944 | 0,945 | 0,977 | **1,000** |
| AnelST-A2 | 0,50 | **1,000** | 0,765 | 0,791 | 0,802 | 0,753 | 0,938 | 0,889 | 0,894 | 0,894 | **1,000** |
| AnelST-A3 | 0,60 | **1,000** | 0,771 | 0,780 | 0,773 | 0,601 | 0,894 | 0,795 | 0,805 | 0,517 | **1,000** |
| AnelST-G-E6 | 0,29 | **1,000** | 0,643 | 0,672 | 0,668 | 0,539 | 0,665 | 0,789 | 0,526 | 0,950 | 0,996 |
| AnelST-G-A2 | 0,44 | **1,000** | 0,716 | 0,707 | 0,700 | 0,614 | 0,722 | 0,928 | 0,929 | 0,968 | **1,000** |
| F1 | 0,09 | **1,000** | 0,803 | 0,811 | 0,827 | 0,803 | 0,832 | **1,000** | 0,589 | 0,994 | **1,000** |
| F2 | < 0,01 | **1,000** | 0,659 | 0,688 | 0,700 | 0,665 | 0,826 | **1,000** | 0,664 | 0,998 | **1,000** |

A4I6 dá os mesmos resultados de A3I6 em todos os grafos. A Etapa 6 (`--refino`) não muda A3I6 e melhora A3I4 nos aleatórios (AnelST-A3: 0,771 → 0,911).

### Sensibilidade do Leiden com CPM ao γ

O CPM (Traag, Van Dooren e Nesterov, 2011) não tem limite de resolução, mas exige o parâmetro γ, que é a densidade mínima de uma comunidade. Nas cliques (densidade 1) com ligações esparsas, há uma faixa de γ que funciona, mas ela muda de grafo para grafo:

| Grafo | γ = 0,05 | γ = 0,1 | γ = 0,2 | γ = 0,3 | γ = 0,5 | γ = 0,8 |
|---|--:|--:|--:|--:|--:|--:|
| AnelST-E5 | 0,752 (K = 10) | 0,832 (14) | 0,963 (22) | 1,000 (24) | 0,935 (27) | 0,935 (27) |
| AnelST-A3 | 0,503 (4) | 0,847 (15) | 1,000 (24) | 1,000 (24) | 1,000 (24) | 1,000 (24) |
| AnelST-G-E6 | 0,788 (41) | 0,853 (57) | 0,984 (96) | 0,996 (99) | 0,912 (124) | 0,912 (124) |

Com γ pequeno o CPM funde cliques, como a modularidade. Com γ grande ele divide cliques no AnelST-E5 e no AnelST-G-E6 (K = 27 e 124). No mundo real, o γ certo não é conhecido.

## 4. Leitura

1. **Só a I6 acerta todos os anéis, sem parâmetro e de forma determinística.** O motivo é estrutural: sem triângulo cruzado, a I6 nunca aprova a fusão, qualquer que seja o número de arestas entre as cliques. A Etapa 3 não move vértices entre cliques, porque um vértice que sai da sua clique perde todos os seus triângulos.
2. **A modularidade junta cliques em todos os casos**, e piora quando há mais ligações concentradas entre vizinhas (emparelhado; μ de 0,09 a 0,33: Leiden 0,82 → 0,76; anel grande AnelST-G-E6: 0,67). É o limite de resolução previsto. A nossa I4, que usa o mesmo termo nulo da modularidade, tem o mesmo problema (0,64–0,85).
3. **Os que chegam perto dependem de parâmetro ou de sorte.** O CPM precisa de γ ajustado por grafo. O LabelPropagation é instável quando a mistura sobe (AnelST-A3: 0,517 ± 0,424 entre sementes). O Infomap de dois níveis cai com as ligações emparelhadas (AnelST-E5: 0,814; AnelST-G-E6: 0,789).
4. **O Infomap hierárquico** (pacote `infomap` 2.15 via cdlib, o usado nas tabelas SOTA do TCC) agrupa as cliques em poucos módulos de topo nos anéis emparelhados (K = 3–8, AMI 0,45–0,59). A diferença para o de dois níveis (igraph) é de configuração do método, e o texto deve dizer qual foi usado.
5. **Leiden-twins** (o estudo da Prioridade 4): sem filtro, o Leiden otimizando o twins também funde cliques (AMI 0,61–0,95), porque o twins com S3 tem termo nulo e herda o limite de resolução. Com o filtro I6 nos nós agregados, acerta todos (1,000). Isso reforça a divisão de papéis do método: **a insularidade decide as fusões**.

## 5. Ressalvas

- Cliques completas são uma estrutura idealizada. O teste mostra que a I6 separa comunidades **ligadas sem triângulos**; ele não diz nada sobre comunidades reais ligadas por muitos triângulos.
- A propriedade tem o outro lado: duas comunidades verdadeiras ligadas só por arestas sem triângulo nunca serão fundidas pela I6, mesmo que o ground truth as considere uma só. Nos grafos reais, isso aparece como K um pouco maior com I6 do que com I4 (Pendência 11).
- Com μ = 0,6 (AnelST-A3), separar as cliques é uma escolha: segue os triângulos, não a densidade de arestas.

## Reprodução

```bash
# grafos (Tests/ não vai para o git; parâmetros também em Tests/<grafo>/gerador.json)
.venv/bin/python scripts/tcc.py gerar-anel --nome AnelST-E5 --cliques 24 --tamanho 5 --emparelhado 5
.venv/bin/python scripts/tcc.py gerar-anel --nome AnelST-A3 --cliques 24 --tamanho 5 --aleatorio 3
# (demais: E1/E2/E3 com --emparelhado 1/2/3; A1/A2 com --aleatorio 1/2;
#  G-E6: --cliques 100 --tamanho 6 --emparelhado 6; G-A2: --cliques 100 --tamanho 6 --aleatorio 2; semente 42)
# nosso método
.venv/bin/python scripts/tcc.py run --rodada p5_aneis --grafos aneis_st,F1,F1b,F1d,F2 --variantes P1A3I4S3,P1A3I6S3,P1A4I4S3,P1A4I6S3 -j 4
# baselines (uma execução) e 10 sementes + CPM
.venv/bin/python scripts/run_sota_baselines.py --grafos aneis_st,F1,F1b,F1d,F2 --rodada p5_aneis --variantes P1A3I4S3,P1A3I6S3,P1A4I6S3 --csv experiments/aneis_sem_triangulo.csv --sem-tex
.venv/bin/python results/investigacao_aneis/sementes_cpm.py > results/investigacao_aneis/sementes_cpm.md
```

Rodadas: `p5_aneis`, `p5_aneis_r1` (com `--refino`), `p4_lt_base` e `p4_ltf_base` (Leiden-twins). Tabela consolidada: `results/investigacao_aneis/consolidado.md`.
