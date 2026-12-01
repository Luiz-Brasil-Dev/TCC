# Prioridade 6 — Paralelismo como trabalho futuro

**Pedido da ata:** incluir no texto (trabalhos futuros) uma discussão sobre o possível paralelismo dos algoritmos, com impacto direto na escalabilidade.

**Estado atual:** a implementação é sequencial (um núcleo). Nada do que está abaixo foi implementado ou medido; é uma análise do código para orientar o texto.

## 1. Onde está o tempo

Pela análise de complexidade ([p1_complexidade.md](p1_complexidade.md)), quase todo o tempo está em **avaliar candidatos**: mover um vértice (ou bloco), ler o twins e desfazer. No perfil de P1A3I4S3 no AmazonPhoto (gprof), as funções desse caminho somam cerca de 85% do tempo:

- atualização da intensidade triangular t_{x,k}: 25%;
- recálculo de η dos vértices afetados: 25%;
- atualização das linhas esparsas: 23%;
- arestas e volumes: 12%.

A leitura do grafo, a Etapa 1 e a Etapa 4 são uma parcela pequena. Portanto, o paralelismo que importa é o das **avaliações de movimento** nas Etapas 2, 3, 5 e 6.

## 2. O obstáculo: a avaliação hoje altera o estado

Hoje cada candidato é avaliado movendo o vértice de verdade na estrutura incremental (`GraphStats`) e desfazendo. Duas avaliações não podem rodar ao mesmo tempo sobre a mesma estrutura.

O primeiro passo seria uma **avaliação sem efeito colateral**: calcular o ganho de twins de mover v para c sem alterar o estado.

- **Δσ** já é O(1): só mudam os termos das duas comunidades envolvidas.
- **Δτ** exige saber como muda o η de cada vértice afetado (o conjunto D_v). É possível calcular esses deltas num buffer local de cada thread, lendo o estado sem escrevê-lo.

Com isso, os κ_v candidatos de um vértice, ou candidatos de vértices diferentes, podem ser avaliados em paralelo.

## 3. Movimentos simultâneos: quem pode se mover junto

Avaliar em paralelo é o passo fácil; **aplicar** movimentos em paralelo exige que eles não interfiram. Dois movimentos interferem se os conjuntos de vértices afetados se sobrepõem:

| Atratividade | Vértices afetados por mover v | Movimentos simultâneos seguros |
|---|---|---|
| A1–A3 | N[v] e as vizinhanças dos vértices dos triângulos de v (até distância 2 de v) | vértices a distância maior que 4 entre si (coloração de G⁴) |
| A4–A6 | só os vértices dos triângulos de v (distância 1) | vértices a distância maior que 2 (coloração de G²) |

É a mesma estratégia das versões paralelas do Louvain, que colorem o grafo e movem em paralelo os vértices de uma mesma cor (Lu, Halappanavar e Kalyanaraman, 2015). Com A4–A6 a coloração é mais barata e as classes de cor são maiores, ou seja, mais paralelismo: é mais um argumento a favor dos triângulos próprios (Pendência 12), além de já serem 3–12× mais rápidas em sequência nos grafos com d̄ ≥ 8.

Uma alternativa sem coloração (usada no PLM do NetworKit, Staudt e Meyerhenke, 2016) é deixar as threads moverem vértices com informação levemente desatualizada e corrigir na passada seguinte. O resultado deixa de ser determinístico.

## 4. Por etapa

| Etapa | Paralelismo natural | Conflito | Muda o resultado? |
|---|---|---|---|
| 0. Leitura e triângulos (M7) | total: triângulos por vértice são independentes | nenhum | não |
| 1. Fecho triangular (P1) | baixo: cada semente depende das anteriores | sementes vizinhas competem pelos mesmos vértices | sim, se várias sementes forem processadas juntas |
| 2 e 5. Órfãos e periferia | avaliação dos candidatos de cada vértice | a ordem por fronteira é sequencial | sim, se a ordem mudar |
| 3. Refino de bordas | alto: avaliação de todos os vértices de borda; movimentos por classes de cor | vértices próximos (tabela da Seção 3) | sim (a ordem dos movimentos muda) |
| 4. Fusões por insularidade | ganhos de todos os pares em paralelo (O(1) cada) | fusões que compartilham uma comunidade | sim, se as fusões forem escolhidas como emparelhamento em vez da varredura sequencial |
| 6. Refino por twins | subcomunidades de cada comunidade em paralelo; testes de comunidades não vizinhas em paralelo | comunidades vizinhas (coloração do grafo de comunidades) | sim |

## 5. Determinismo

O τ já é somado em **ponto fixo inteiro** (DEC-032). Somas inteiras dão o mesmo resultado em qualquer ordem, então uma redução paralela de τ é exata e reprodutível. O σ ainda é somado em `double`, e a soma em paralelo mudaria os últimos bits. Para manter a reprodutibilidade, seria preciso levar σ para ponto fixo também (como já se fez com τ) ou fixar a ordem da redução.

A ordem dos movimentos é o outro fator. Uma coloração determinística, processada cor a cor e com vértices em ordem fixa dentro de cada cor, dá o mesmo resultado em qualquer número de threads. Mas esse resultado é diferente do da versão sequencial atual, o que exige DEC própria e nova rodada de experimentos.

## 6. Memória

Cada thread precisaria de seu próprio buffer de trabalho (lista de vértices afetados, acumuladores do delta de t_{x,k}), da ordem de O(n) cada. Com p threads, O(p·n): em CoauthorPhysics (n = 34.493), alguns MB por thread. As matrizes K×K continuam sendo o limite com K grande, independentemente do paralelismo.

## 7. Texto sugerido para "Trabalhos futuros"

> A implementação atual é sequencial. A análise de complexidade mostra que mais de 80% do tempo está na avaliação de movimentos candidatos, que hoje altera a estrutura incremental e a desfaz. Uma versão paralela começaria por uma avaliação sem efeito colateral do ganho de twins, em que a variação de σ é imediata e a de τ é calculada num buffer local de cada thread. A aplicação simultânea de movimentos exige que os vértices movidos não compartilhem triângulos afetados: com a atratividade por triângulos próprios (A4), basta que estejam a distância maior que dois, o que permite usar a coloração do grafo adotada nas versões paralelas do Louvain. Como a atratividade já é somada em ponto fixo inteiro, a redução paralela de τ é exata e independente da ordem; estender esse tratamento à integridade tornaria a versão paralela determinística. As fusões por insularidade também se prestam ao paralelismo, porque cada teste é O(1) sobre contagens já mantidas. A paralelização deve ter impacto maior justamente nos grafos densos, em que o custo por movimento é maior.

## Referências

- H. Lu, M. Halappanavar e A. Kalyanaraman. Parallel heuristics for scalable community detection. *Parallel Computing*, 47, 2015.
- C. L. Staudt e H. Meyerhenke. Engineering parallel algorithms for community detection in massive networks. *IEEE Transactions on Parallel and Distributed Systems*, 27(1), 2016.

As referências devem ser conferidas antes de entrar no texto final.
