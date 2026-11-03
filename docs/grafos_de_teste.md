# Grafos de teste F12–F21 — articulação, σ e τ

Complementam **F1–F11** com casos estruturais focados em **vértices de articulação** (remoção desconecta o grafo) e em vulnerabilidades de **integridade (σ)** e **atratividade (τ)**.

Convenção: `communities.txt` = uma comunidade por linha, linha `i` → **vértice denso** `i` (o `i`-ésimo menor ID presente nas arestas).

> Nota (2026-10-26): a convenção original dizia "IDs 0-based contíguos", mas nem todos os arquivos a seguem — p. ex. o `edges.txt` de **F13** usa os IDs 0, 1, 2, 4, 5, 6, 7 (sem o 3). Os ground truths existentes foram conferidos e estão no espaço denso; os rótulos nos desenhos abaixo referem-se aos IDs do `edges.txt`. Ver [arquitetura.md › Formatos](arquitetura.md#formatos-de-arquivo).

## Mapa de cobertura (F1–F21)

| Grafo | Estrutura | Articuladores | Foco principal |
|-------|-----------|---------------|----------------|
| F1 | Anel de cliques | pontes entre cliques | Escala, muitos gargalos |
| F2 | Hub central K100 | vértice hub | τ com competição A2/A3 |
| F3–F8 | Bowtie / ponte local | 5–6, cordas extras | Perturbações incrementais |
| F9 | Cadeia de K3 | conectores | Baseline cadeia curta |
| F10/F11 | Caminho + densos + (corda) | 4, 5, 8 | Órfãos, 2-core, corda A3 |
| **F12** | Dois K4 + ponte | 3, 4 | Simetria perfeita σ/τ |
| **F13** | Bowtie (K4∪K4 em {4}) | 4 | Escolha obrigatória de lado |
| **F14** | K3–v–K3, v sem △ | 2, 3, 4 | Órfão na articulação |
| **F15** | 4×K3 em cadeia | 2,3,5,6,8,9 | Sequência longa de gargalos |
| **F16** | 3 petalas △ no centro | 0 | Hub grau 3 com △ no centro |
| **F17** | Dois K4, dupla ponte | *(nenhum)* | Controle negativo |
| **F18** | Y de três K3 | 0,1,4,7 | Centro sem △, 3 ramos |
| **F19** | K5–K3 assimétrico | 4, 5 | Insularidade + σ desigual |
| **F20** | K4–K4 + caminho pendente | 3,4,8,9 | 2-core + σ de caminho |
| **F21** | Roda W5 | *(nenhum)* | Controle negativo vs F16 |

## Detalhe dos novos grafos

### F12 — Dumbbell simétrico (dois K4)

```
[0—1—2—3]═══[4—5—6—7]   (═══ = clique completo K4 em cada bloco, ponte 3–4)
```

- **Articuladores:** 3, 4  
- **Ground truth:** `{0,1,2,3}` | `{4,5,6,7}`  
- **Intuição:** migração de 3 ou 4 reduz σ num dos lados; twins não deve subir na Etapa 3.  
- **Variantes:** comparar A1 vs A3 (sem corda cruzada, unlike F10).

### F13 — Bowtie (cliques compartilham um vértice)

Dois K4 compartilham apenas o vértice **4**.

- **Articulador:** 4 (único ponto de corte global)  
- **Ground truth:** `{0,1,2,4}` | `{5,6,7}` (4 fica no bloco esquerdo)  
- **Intuição:** partição “natural” exige sacrificar um lado; τ de 4 empata entre comunidades.

### F14 — Ponte sem triângulos

Dois K3 ligados por **3** (grau 2, zero triângulos).

- **Articuladores:** 2, 3, 4  
- **Ground truth:** `{0,1,2,3}` | `{4,5,6}`  
- **Intuição:** 3 é órfão na gulosa (Etapa 1); Etapa 2 testa se twins escolhe o lado certo; η=0 em A1.

### F15 — Cadeia de quatro K3

Extensão de F9 com mais articuladores em série.

- **Ground truth:** quatro comunidades de três vértices  
- **Intuição:** cada conector é fronteira; verificar estabilidade ao longo da cadeia.

### F16 — Três petalas triangulares

Centro **0** liga três triângulos `(0,1,2)`, `(0,3,4)`, `(0,5,6)`.

- **Articulador:** 0  
- **Ground truth:** `{0,1,2}` | `{3,4}` | `{5,6}`  
- **Intuição:** 0 tem triângulos mas só pode ficar num ramo; A3 inflaciona `tvk` dos ramos rivais.

### F17 — Dupla ponte (controle negativo)

Igual a F12, mas com aresta extra **2–5**: remover 3 ou 4 **não** desconecta o grafo.

- **Intuição:** fronteira existe, mas não há articulação — útil como contraste no relatório.

### F18 — Y de três K3

Três cliques unidos só em **0** (centro sem triângulos).

- **Ground truth:** `{0,1,2,3}` | `{4,5,6}` | `{7,8,9}` (0 com primeiro ramo)  
- **Intuição:** similar a F13, mas hub grau 3 e blocos menores.

### F19 — K5 ligado a K3

Bloco grande (5 nós) + bloco pequeno (3 nós) na ponte **4–5**.

- **Intuição:** Etapa 4 (I1/I2/I3) vê pares desiguais; σ_k muito diferente entre lados.

### F20 — Caminho pendente na ponte

F12 + caminho **4–8–9–10**; vértices 8–10 ficam **fora do 2-core**.

- **Intuição:** etapa final atribui folhas por twins; caminho longo penaliza σ se cair no bloco errado.

### F21 — Roda W5 (controle negativo)

Ciclo 1–2–3–4–5–1 com centro 0; **nenhum articulador**.

- **Intuição:** comunidade única; contrastar com F16 (onde 0 **é** articulador).

## Como rodar

```bash
make
./optim Tests/F12/edges.txt saida/F12/ --A1 --I1 --debug
./sim Tests/F12/edges.txt saida/F12/partitions.txt
./eval_nmi Tests/F12/communities.txt saida/F12/partitions.txt
```

Matriz sugerida: `--A1`, `--A2`, `--A3` × `--I1`, `--I2`, `--I3` nos grafos **F12, F13, F14, F16, F19, F20**.

## Resultado rápido com `--A1 --I1` (sanidade)

| Grafo | NMI vs ground truth | Nota |
|-------|---------------------|------|
| F12, F14, F15, F17–F21 | 1.0 | Partição estável |
| F13, F16 | 0.0 | Algoritmo funde tudo numa comunidade (twins favorece fusão no articulador) — **casos adversários úteis** |

## Partições “atacadas” (opcional)

Como em F1a–F1d / F3a–F3d, podes duplicar um grafo e gravar `communities.txt` com o articulador do lado errado (ex.: F12a = migrar vértice 3 para comunidade 1) e medir σ, τ com `sim` sem rerodar o particionador.
