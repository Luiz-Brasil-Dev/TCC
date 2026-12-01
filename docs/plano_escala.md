# Contexto para os testes em escala (dezenas de milhares de vértices)

Documento de passagem entre sessões (2026-11-03). Objetivo do próximo passo: avaliar o particionador em cenários reais **com ground truth** e n na casa de dezenas de milhares. Este arquivo reúne o que já se sabe para planejar esses testes. Estado do código: branch `otimizacoes-estatisticas`, commit `cae85e8`.

> **Situação em 2026-11-03 (fim do dia):** o bloqueio de escala foi resolvido em boa parte (τ incremental, DEC-032; `tvk` esparso e heaps, DEC-033; candidatas restritas opcionais, DEC-034). As 3 variantes rodaram nos 7 grafos reais com GT até 34 mil vértices, em 0,1 s a 39 min (o tempo depende da densidade). OgbnArxiv não terminou. **Na qualidade, ficamos abaixo dos SOTA em todos os 7 grafos** (melhor AMI médio 0,404 contra 0,519 do Leiden). A causa foi investigada em [investigacoes.md › INV-001](investigacoes.md#inv-001--por-que-o-método-fragmenta-os-grafos-reais-grandes): twins com S2 premia a fragmentação. Próximo passo proposto: integridade S3 com termo nulo (Pendência 9 em [decisoes.md](decisoes.md#pendências-e-questões-em-aberto)).

---

## 1. Variantes escolhidas

Todas com P1 (P2 degenera, ver `variantes.md`) e S2 (integridade principal, DEC-028).

| Variante | Papel | AMI médio (10 principais) | AMI sem LFR2/LFR4 | ARI | Tempo Email / Polblogs |
|----------|-------|------:|------:|------:|------:|
| **P1A3I3S2** | Principal: melhor equilíbrio qualidade × custo; não colapsa Email-Eu-core | 0,500 | 0,625 | 0,451 | 21,9 / 8,2 s |
| **P1A2I3S2** | Melhor AMI médio; referência de qualidade | 0,506 | 0,633 | 0,453 | 30,9 / 9,7 s |
| **P1A3I2S2** | Contraste de insularidade: Etapa 4 mais barata (sem matriz de corte), melhor ARI e mais vitórias por grafo (Polblogs 0,713, Polbooks 0,562); colapsa Email-Eu-core | 0,491 | 0,604 | 0,461 | 22,4 / 10,7 s |

Referências SOTA no mesmo conjunto (AMI médio, `experiments/sota_summary.csv`): Leiden_Q 0,577 (0,634 sem LFR2/LFR4), Louvain 0,562 (0,611), Walktrap 0,533, Infomap 0,518, LabelPropagation 0,472. Nos 22 sintéticos F com GT, as variantes P1 têm AMI 0,762 e 13/22 recuperações exatas (Leiden 0,775 e 11/22).

**Por que não as outras:** S1 tem a mesma qualidade e custa dezenas de vezes mais (BFS, fora de escopo). I1 com S2 colapsa Email-Eu-core e Polblogs em K = 1–2 (AMI médio 0,418). A1 fica atrás de A2/A3 em todas as insularidades. Nos grafos sintéticos (F*), todas as variantes P1 empatam.

**Fraqueza conhecida:** em LFR2 e LFR4 (grafos com mistura alta) todas as variantes colapsam em K = 1 (AMI 0). Essa é quase toda a diferença para o Leiden. Testes em escala devem incluir uma varredura de μ para medir onde o colapso começa.

---

## 2. Escalabilidade medida: **o código atual não chega a dezenas de milhares**

LFR gerado com `networkx.LFR_benchmark_graph(n, tau1=3, tau2=1.5, mu=0.1, average_degree=10, max_degree=50, min_community=20, max_community=100, seed=42)`, uma execução por vez, código do commit `cae85e8`:

| n | m | K (GT) | P1A3I3S2 | P1A2I3S2 | P1A3I2S2 | AMI |
|--:|--:|--:|--:|--:|--:|--:|
| 1.000 | 5.376 | 22 | 1,9 s | 1,6 s | 1,9 s | 0,97–0,98 |
| 2.000 | 10.804 | 50 | 21,7 s | 17,4 s | 21,1 s | 0,99 |
| 4.000 | 20.610 | 94 | 423 s | 288 s | 450 s | 0,985–0,989 |

O tempo cresce cerca de **11× a 20× a cada vez que n dobra (≈ n⁴)**. Extrapolando: n = 8.000 levaria horas, e n ≥ 20.000 é inviável. A qualidade em LFR com μ = 0,1 é excelente.

### Causa (gprof, LFR n = 2.000, P1A3I3S2)

**~99% do tempo está em `objective_metrics` → `attractivity`** (o gprof rotula o código inlined como `community_integrity_k`). O cálculo de τ percorre os n vértices para cada uma das K comunidades e calcula η em O(K) por membro, ou seja, **O(n·K) por trial**. Como K cresce com n (P1 cria K₀ ≈ 2–10% de n comunidades), cada trial custa O(n²). As Etapas 2 e 5 testam **todas** as K comunidades por vértice, o que dá O(|O|·n·K²). A Etapa 3 testa as comunidades vizinhas e faz trials proporcionais a n por varredura.

Nos grafos pequenos (K ≤ 30) esse termo era só ~18%; em escala ele domina. O laço de pares de vizinhos (60% em Email/Polblogs) cai para menos de 1%.

### O que precisa mudar antes dos testes grandes

> **Atualização 2026-11-03:** o item 1 (τ incremental) foi feito em ponto fixo (DEC-032). LFR com n = 4.000 caiu de 423 s para 1,2 s; n = 32.000 leva 89–124 s com 503 MB, e o crescimento agora é pouco acima de n². As três variantes escolhidas não mudaram de partição. O que falta para ficar abaixo de n² (M1–M6: `tvk` esparso, filas bucket, CSR, σ incremental e candidatas restritas nas Etapas 2/5) está em [desempenho.md › Melhorias possíveis](desempenho.md#melhorias-possíveis). A lista abaixo é a original.

1. **τ incremental (obrigatório).** τ = (1/n) Σ_v η(v, c(v)). Um move de v só altera `tvk[x][·]` para x a distância ≤ 2 de v, nas comunidades de origem e destino. Basta manter η por vértice (e talvez o top-2 de `tvk[x][·]` por vértice, para obter t_max em O(1)) e atualizar só os afetados: O(|N²(v)|) por trial em vez de O(n·K). σ em S2 já é O(1) por comunidade, mas a soma Σ_k também é O(K) e pode ser mantida da mesma forma.
   - **Atenção (DEC-018):** a soma incremental muda a ordem das operações de ponto flutuante. O twins pode diferir nos últimos bits e inverter comparações `>`, alterando partições. É uma mudança que exige **DEC própria e nova rodada** de todas as variantes escolhidas. Antes de aceitar, comparar com `tcc.py compare` e quantificar quantas partições mudam (espera-se poucas ou nenhuma). Alternativa mais segura: somas compensadas (Kahan) ou inteiras onde der.
2. **Etapas 2 e 5 com candidatas restritas (mudança de método).** Hoje cada órfão testa todas as K comunidades. Restringir às comunidades dos vizinhos (como na Etapa 3) muda os resultados de vértices sem vizinho rotulado, então precisa de DEC e rodada. Com τ incremental, avaliar se ainda é necessário.
3. **Termos O(n·K) de memória e tempo** (gargalo 2 em `desempenho.md`): `tvk` (n·K doubles), índice de membros da Etapa 3 (n·K ints, realocado a cada chamada), `calloc(K)` por candidato. Com n = 100.000 e K ≈ 2.500 (2,5%), `tvk` sozinho ocupa ~2 GB. Considerar `tvk` esparso (só comunidades com t > 0 por vértice; a maioria dos vértices toca poucas).
4. **Varreduras lineares** (argmax da gulosa O(K₀·n), fronteira O(n) por órfão): ficam quadráticas e somam ~|O|·n ≈ 10⁹ com n = 50.000. Bucket queue com o mesmo desempate (resultado idêntico).
5. Depois das mudanças, repetir a curva acima (n = 1k, 2k, 4k, 8k, 16k, 32k) para confirmar a nova ordem de crescimento.

---

## 3. Datasets candidatos (a verificar na próxima sessão)

> **Atualização 2026-11-03 (DEC-031):** oito grafos reais com GT disjunto já foram baixados, verificados nas fontes e importados em `Tests/` (grupo `reais_grandes` do `tcc.py`): Cora 2.485, AmazonPhoto 7.487, LastFMAsia 7.624, AmazonComputers 13.381, CoauthorCS 18.333, PubMed 19.717, CoauthorPhysics 34.493 e OgbnArxiv 169.343 vértices (maior componente conexa). Tabela completa, fontes e descartes em [decisoes.md › DEC-031](decisoes.md#dec-031). Reimportar: `bash scripts/fetch_benchmark_sources.sh && .venv/bin/python scripts/import_benchmarks.py reais_grandes`. O recorte SNAP top-5000 abaixo deixou de ser necessário para a faixa de 10k–50k. Antes de DEC-032, um teste com P1A1I1 S1 levou 114 s no Cora e passou de 10 min no LastFMAsia.

A tabela abaixo é a lista original, feita de memória.

| Fonte | Tamanho aproximado | Ground truth | Observações |
|-------|--------------------|--------------|-------------|
| **LFR gerado** (`generate_lfr.py` na raiz, networkx) | qualquer n | exato, disjunto | Padrão da literatura. Permite curva de escala e varredura de μ (0,1 → 0,6). Registrar parâmetros e semente (Pendência 4: LFR1/LFR2 não têm). Para n grande o gerador do networkx fica lento e pode falhar em convergir; alternativa é o gerador original em C de Lancichinetti. |
| SNAP **com-Amazon**, **com-DBLP**, **com-Youtube** | ~10⁵–10⁶ vértices | "top 5000" comunidades, **sobrepostas** | Precisa de um recorte: induzir o subgrafo nas comunidades top-5000 e tornar o GT disjunto (descartar vértices em mais de uma comunidade, ou ficar com a maior). Essa regra deve virar uma DEC. Dá para chegar a dezenas de milhares escolhendo quantas comunidades incluir. |
| SNAP **email-Eu-core** | 1.005 | departamentos | Já usado (986 vértices após o recorte). |
| Redes de citação (Cora, CiteSeer, PubMed) | ~3k, ~3k, ~20k | classes de tópico | GT é rótulo de classe, não comunidade estrutural; bom só como teste complementar. |
| Facebook100 (ex.: Caltech, universidades maiores) | 10³–10⁴ por rede | atributos (ano, dormitório) | GT fraco (metadado). |

O formato aceito é `Tests/<nome>/edges.txt` + `communities.txt` no espaço denso (ver `arquitetura.md › Formatos`). `scripts/import_benchmarks.py` e `scripts/fetch_benchmark_sources.sh` são o ponto de partida para novos importadores. O GT precisa ser **disjunto** e cobrir todos os vértices que aparecem nas arestas.

---

## 4. Infraestrutura existente

- `scripts/tcc.py run --rodada R --grafos <nomes|grupo|caminhos> --variantes P1A3I3S2,P1A2I3S2,P1A3I2S2 -j N --timeout S`: grava `results/R/` com `manifest.json` e `summary.csv` (Q, σ, τ, twins, NMI, AMI, ARI, tempo). AMI/ARI só saem se o `tcc.py` rodar com o Python do `.venv` (scikit-learn); com `python3` do sistema essas colunas ficam vazias.
- Pode valer criar um grupo `escala` no `tcc.py` (lista `GROUPS`) e um modo para medir pico de memória (`/usr/bin/time -f %M`). Hoje o `tcc.py` não mede memória.
- `optim` sem `--debug` não chama Python. Com `--debug`, gera PNGs e chama `eval_nmi`, o que é inviável em escala.
- Baselines SOTA: `scripts/run_sota_baselines.py` (igraph/leidenalg/Infomap), que deve escalar sem problemas. Os tempos são de bibliotecas em C/C++.
- Regras do projeto: decisões em `docs/decisoes.md` (próxima: DEC-031), ganhos em `docs/desempenho.md`, regressão bit a bit para refatorações (DEC-015) e ordem de ponto flutuante preservada (DEC-018), o que torna o item 2.1 uma mudança de método.

---

## 5. Sugestão de ordem de trabalho

1. τ incremental (+ σ), com DEC e uma rodada de comparação nas variantes escolhidas (grupos `rapido` e `principais` mais os F*).
2. Repetir a curva de escala em LFR (μ = 0,1) até n = 32k, medindo tempo e memória.
3. Varredura de μ em LFR com n fixo (por exemplo, 10k) para mapear o colapso em K = 1, contra Leiden/Louvain.
4. Importar 1–2 redes reais com GT (recorte SNAP top-5000 com regra de disjunção registrada) na faixa de 10k–50k vértices.
5. Rodar as três variantes + baselines SOTA e comparar AMI/ARI/NMI e tempo.
