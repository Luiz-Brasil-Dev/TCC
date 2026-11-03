# Comparação SOTA vs matriz A×I (particionador local)

Documento base para conversa com o orientador. **Todas as combinações**
A1–A3 × I1–I3 (matrix_summary.csv (última entrada por combo×teste)). Baselines em
[`sota_summary.csv`](sota_summary.csv) (`./run_sota_compare.sh`).
Celegans = pseudo-GT.

**Tempo total (soma dos tempos no snapshot):** 9261 s (~2.6 h), 270 pares combo×teste.

## Dados dos testes locais (matriz A×I)

Cada combinação **A1–A3 × I1–I3** gera saída em `Tests{A}{I}/<grafo>/partitions.txt` (flags `--A*` / `--I*`, ver `docs/variantes.md`). **NMI** e **tempo** vêm de `experiments/matrix_summary.csv` (histórico; usa-se a linha mais recente por par combo×teste). **AMI** das variantes locais é recalculada a partir de `partitions.txt` e `Tests/<grafo>/communities.txt`. Corrida completa com debug: `experiments/runs/debug_full/` (log + `run_summary.csv` quando se passa `--summary`).

- **A1 × I1 … A3 × I3:** Matriz 3×3 de **atratividade** (A1, A2, A3) × **insularidade** (I1, I2, I3).
- **A1:** η clássica a partir de intensidade triangular \(t_{v,k}\) (default).
- **A2:** η por *engagement* (comunidades onde \(t_{v,k}\) é máximo relativo).
- **A3:** Mesmo η que A1; contagem alargada de triângulos em \(t_{v,k}\).
- **I1:** Insularidade original (critério base de fusão).
- **I2:** Fusões guiadas por arestas internas vs arestas de corte.
- **I3:** Fusões com triângulos internos vs ligações a triângulos na outra comunidade.

## Baselines SOTA escolhidos

Baselines via `scripts/run_sota_baselines.py` + **cdlib** sobre o mesmo `edges.txt` denso (vértices 0…n−1) usado pelo particionador. Métricas de qualidade: `eval_nmi` e AMI (sklearn); estrutura: modularidade Q e *twins* via `sim`.

- **Louvain (10 seeds):** Heurística **modularidade** de Blondel et al.; aglomerativa, escala bem em grafos reais. Reportamos média ± desvio de **10 execuções** (seeds 42…51) por instabilidade conhecida.
- **Leiden-Q (10 seeds):** **Leiden** (Traag et al.) optimizando modularidade, com garantia de comunidades **conectadas** (melhoria sobre Louvain). Mesmo protocolo de 10 seeds.
- **Greedy modularity:** Guloso **CNM** (Clauset–Newman–Moore): constrói hierarquia fundindo pares que mais aumentam Q; referência clássica e determinística (uma corrida).
- **Label propagation:** Propagação de rótulos (Raghavan et al.): cada nó adopta a etiqueta majoritária entre vizinhos; rápido, poucos hiperparâmetros, boa referência em grafos com GT.
- **Infomap:** Minimiza a **equação mapa** (Rosvall–Bergstrom): codificação de random walks; comunidades interpretadas como módulos de fluxo de informação.
- **Leiden-CPM γ=0,1:** Leiden com **Constant Potts Model** (resolução γ): controla tamanho/número de comunidades. Na tabela principal usamos **γ=0,1** (meio-termo entre fragmentação e colapso; γ=1 tende a over-splitting nestes benchmarks).
- **Walktrap:** Distâncias entre nós via **random walks** curtos (Pons–Latapy); aglomerativo; limitado a grafos médios (cdlib; aqui todos os benchmarks cabem no limite).

## Métricas

- **NMI:** `eval_nmi` — \(2I/(H_X+H_Y)\).
- **AMI:** sklearn (ajustada ao acaso).
- **Tempo:** `experiments/matrix_summary.csv` (coluna `seconds`).

## NMI — baselines SOTA (grafos principais)

| Método | Karate | Football | Dolphins | Polbooks | LFR1 | LFR3 | LFR4 | Email-Eu-core | Polblogs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Louvain (10 seeds) | 0,614±0,039 | 0,877±0,017 | 0,525±0,049 | 0,548±0,023 | 0,983 | 0,424±0,036 | 0,260±0,035 | 0,573±0,022 | 0,638±0,007 |
| Leiden-Q (10 seeds) | 0,687 | 0,880±0,017 | 0,553±0,044 | 0,561±0,018 | 1,000 | 0,438±0,028 | 0,250±0,034 | 0,575±0,014 | 0,641±0,014 |
| Greedy modularity | 0,692 | 0,744 | 0,573 | 0,531 | 0,944 | 0,405 | 0,249 | 0,427 | 0,650 |
| Label propagation | 1,000 | 0,881 | 0,584 | 0,524 | 0,904 | 0,124 | 0,229 | 0,000 | 0,696 |
| Infomap | 0,699 | 0,875 | 0,586 | 0,529 | 0,440 | 0,443 | 0,354 | 0,550 | 0,525 |
| Leiden-CPM γ=0,1 | 0,671 | 0,890 | 0,415 | 0,492 | 0,935 | 0,498 | 0,402 | 0,653 | 0,222 |
| Walktrap | 0,504 | 0,887 | 0,537 | 0,543 | 0,983 | 0,388 | 0,263 | 0,568 | 0,640 |

## NMI — baselines SOTA (LFR2)

| Método | LFR2 |
|---|---:|
| Louvain (10 seeds) | 0,639±0,041 |
| Leiden-Q (10 seeds) | 0,663±0,026 |
| Greedy modularity | 0,375 |
| Label propagation | 0,000 |
| Infomap | 0,713 |
| Leiden-CPM γ=0,1 | 0,679 |
| Walktrap | 0,560 |

## NMI — matriz local (A×I)

| Comb. | Karate | Football | Dolphins | Polbooks | LFR1 | LFR2 | LFR3 | LFR4 | Email-Eu-core | Polblogs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| A1I1 | 0,836 | 0,875 | 0,583 | 0,525 | 0,851 | 0,000 | 0,403 | 0,113 | 0,000 | 0,712 |
| A1I2 | 0,836 | 0,875 | 0,583 | 0,529 | 0,863 | 0,000 | 0,368 | 0,171 | 0,000 | 0,712 |
| A1I3 | 0,836 | 0,875 | 0,583 | 0,545 | 0,863 | 0,000 | 0,343 | 0,000 | 0,000 | 0,707 |
| A2I1 | 1,000 | 0,901 | 0,581 | 0,545 | 0,851 | 0,000 | 0,403 | 0,143 | 0,000 | 0,710 |
| A2I2 | 1,000 | 0,901 | 0,581 | 0,564 | 0,863 | 0,000 | 0,368 | 0,143 | 0,000 | 0,710 |
| A2I3 | 1,000 | 0,901 | 0,581 | 0,545 | 0,863 | 0,000 | 0,332 | 0,000 | 0,221 | 0,705 |
| A3I1 | 0,836 | 0,875 | 0,581 | 0,525 | 0,901 | 0,000 | 0,403 | 0,090 | 0,000 | 0,712 |
| A3I2 | 0,836 | 0,875 | 0,581 | 0,529 | 0,914 | 0,000 | 0,368 | 0,171 | 0,000 | 0,718 |
| A3I3 | 0,836 | 0,875 | 0,581 | 0,545 | 0,857 | 0,000 | 0,343 | 0,000 | 0,000 | 0,707 |

## AMI — baselines SOTA (grafos principais)

| Método | Karate | Football | Dolphins | Polbooks | LFR1 | LFR3 | LFR4 | Email-Eu-core | Polblogs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Louvain (10 seeds) | 0,594±0,042 | 0,845±0,020 | 0,510±0,051 | 0,532±0,025 | 0,980 | 0,323±0,038 | 0,124±0,035 | 0,548±0,022 | 0,635±0,007 |
| Leiden-Q (10 seeds) | 0,671 | 0,848±0,020 | 0,538±0,046 | 0,546±0,020 | 1,000 | 0,341±0,037 | 0,130±0,027 | 0,550±0,013 | 0,638±0,014 |
| Greedy modularity | 0,681 | 0,703 | 0,559 | 0,516 | 0,936 | 0,292 | 0,123 | 0,401 | 0,648 |
| Label propagation | 1,000 | 0,852 | 0,573 | 0,506 | 0,885 | 0,091 | 0,114 | 0,000 | 0,695 |
| Infomap | 0,687 | 0,841 | 0,572 | 0,510 | 0,423 | 0,274 | 0,159 | 0,516 | 0,517 |
| Leiden-CPM γ=0,1 | 0,646 | 0,860 | 0,363 | 0,459 | 0,920 | 0,302 | 0,184 | 0,484 | 0,152 |
| Walktrap | 0,473 | 0,856 | 0,523 | 0,528 | 0,980 | 0,226 | 0,110 | 0,476 | 0,637 |

## AMI — baselines SOTA (LFR2)

| Método | LFR2 |
|---|---:|
| Louvain (10 seeds) | 0,611±0,042 |
| Leiden-Q (10 seeds) | 0,637±0,028 |
| Greedy modularity | 0,344 |
| Label propagation | 0,000 |
| Infomap | 0,676 |
| Leiden-CPM γ=0,1 | 0,573 |
| Walktrap | 0,518 |

## AMI — matriz local (A×I)

| Comb. | Karate | Football | Dolphins | Polbooks | LFR1 | LFR2 | LFR3 | LFR4 | Email-Eu-core | Polblogs |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| A1I1 | 0,833 | 0,836 | 0,571 | 0,505 | 0,820 | 0,000 | 0,329 | 0,061 | 0,000 | 0,712 |
| A1I2 | 0,833 | 0,836 | 0,571 | 0,515 | 0,837 | 0,000 | 0,303 | 0,128 | 0,000 | 0,711 |
| A1I3 | 0,833 | 0,836 | 0,571 | 0,534 | 0,837 | 0,000 | 0,310 | 0,000 | 0,000 | 0,707 |
| A2I1 | 1,000 | 0,873 | 0,569 | 0,530 | 0,820 | 0,000 | 0,329 | 0,078 | 0,000 | 0,709 |
| A2I2 | 1,000 | 0,873 | 0,569 | 0,554 | 0,837 | 0,000 | 0,303 | 0,078 | 0,000 | 0,709 |
| A2I3 | 1,000 | 0,873 | 0,569 | 0,534 | 0,837 | 0,000 | 0,298 | 0,000 | 0,183 | 0,705 |
| A3I1 | 0,833 | 0,836 | 0,569 | 0,505 | 0,881 | 0,000 | 0,329 | 0,063 | 0,000 | 0,711 |
| A3I2 | 0,833 | 0,836 | 0,569 | 0,515 | 0,897 | 0,000 | 0,303 | 0,128 | 0,000 | 0,718 |
| A3I3 | 0,833 | 0,836 | 0,569 | 0,534 | 0,833 | 0,000 | 0,310 | 0,000 | 0,000 | 0,707 |

## Tempo de execução (segundos)

Uma linha por grafo; colunas = todas as combinações A×I.

| Grafo | A1I1 | A1I2 | A1I3 | A2I1 | A2I2 | A2I3 | A3I1 | A3I2 | A3I3 | Média |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Karate | 2 | 2 | 2 | 2 | 1 | 2 | 1 | 4 | 5 | 2 |
| Football | 2 | 3 | 2 | 2 | 3 | 2 | 2 | 6 | 5 | 3 |
| Dolphins | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 6 | 6 | 3 |
| Polbooks | 3 | 2 | 2 | 2 | 2 | 2 | 9 | 9 | 12 | 5 |
| LFR1 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 7 | 9 | 3 |
| LFR2 | 19 | 16 | 16 | 15 | 16 | 16 | 13 | 110 | 86 | 34 |
| LFR3 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 8 | 7 | 3 |
| LFR4 | 2 | 2 | 2 | 2 | 2 | 2 | 1 | 8 | 7 | 3 |
| Email-Eu-core | 435 | 419 | 414 | 588 | 590 | 790 | 151318 | 382 | 381 | 17257 |
| Polblogs | 509 | 517 | 521 | 747 | 694 | 703 | 473 | — | 517 | 585 |
| Celegans | 13 | 11 | 9 | 11 | 12 | 11 | 10 | 51 | 47 | 19 |
| F22 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 4 | 4 | 2 |
| F23 | 1 | 1 | 1 | 1 | 0 | 1 | 1 | 3 | 3 | 1 |
| F13 | 2 | 2 | 1 | 2 | 2 | 2 | 1 | 3 | 4 | 2 |
| F16 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 4 | 4 | 2 |

## Reprodução

```bash
./run_tests_matrix.sh --summary experiments/runs/debug_full/run_summary.csv
./run_sota_compare.sh
python3 scripts/generate_comparacao_sota_md.py
```

