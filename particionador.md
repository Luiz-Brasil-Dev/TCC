# Particionador por triângulos

Resumo do pipeline implementado em `partitioner.c`, exposto por `partition_by_triangles()` em `partitioner.h`. O executável de referência é o `optim` (`optim.c`).

## Entrada e execução

```text
./optim edges.txt diretorio_saida/
```

- **Primeiro argumento:** ficheiro de arestas (texto: um par `u v` por linha; ou `.bin` no formato usado por `graph_stats.c`).
- **Segundo argumento:** diretório onde gravar as partições por fase (criado se não existir). Pode ser `NULL` em chamadas programáticas para não escrever ficheiros.

O programa imprime no fim **modularidade Q**, **twins** e **triplete** sobre a partição final (`objective.c`).

## Formato da partição

- Índice do vértice: `0 … n−1` (alinhado com o maior ID em `edges.txt`).
- Ficheiro de comunidades: **uma linha por vértice**, linha `i` = comunidade do vértice `i` (rótulos inteiros ≥ 0 após todas as etapas, exceto a exceção da **Fase1.txt** abaixo).

## Funções objetivo (`objective.c`)

| Nome        | Fórmula (conceito) | Uso no particionador      |
|------------|---------------------|---------------------------|
| **twins**  | σ · τ (integridade × atratividade) | Etapas 2 e 3 |
| **triplete** | σ · τ · ι (com insularidade) | Etapa 4     |

- **σ (integridade)** e **τ (atratividade):** definidos como no código; dependem de `GraphStats` (graus, arestas internas, matriz `dvk`, etc.).
- **ι (insularidade):** média dos termos ψ por par ordenado de comunidades `(k,j)`, como em `insularity()` — compara tamanhos e arestas entre pares.

## Etapas do algoritmo

### 1. Grafo e triângulos

- Lê arestas, remove laços e duplicatas, constrói listas de adjacência ordenadas.
- Conta em quantos triângulos cada vértice participa e ordena vértices por essa contagem (maior primeiro).

### 2. Fase gulosa (sementes por triângulos)

- Percorre a ordem; cada vértice ainda **sem comunidade** e com **pelo menos um triângulo** abre uma nova comunidade.
- Marca o **fecho triangular** da semente: a semente e todos os vértices que com ela formam triângulos (pares de vizinhos com aresta entre si).
- Vértices **sem triângulos** (`tri_count == 0`) não recebem comunidade nesta fase (**órfãos**).

### 3. Etapa 1 — métricas e ficheiro `Fase1.txt`

- **Antes** de atribuir rótulo provisório aos órfãos, se existir `output_dir`, grava-se **`Fase1.txt`**: nas linhas dos órfãos usa-se **`-1`** (ainda sem comunidade). Isto é só para leitura humana; o resto do pipeline usa inteiros ≥ 0.
- Em seguida, órfãos recebem **0 provisório** para poder calcular `GraphStats` e imprimir métricas (σ, τ, ι, twins, triplete, Q) e o vetor de comunidades no terminal.

### 4. Etapa 2 — órfãos

- Para cada vértice que era órfão, testa-se todas as comunidades existentes e escolhe-se a que **maximiza twins**.

### 5. Etapa 3 — bordas (twins)

- Só **vértices de fronteira** (com pelo menos um vizinho noutra comunidade).
- Tentam-se mudanças de comunidade que **aumentem twins**; repetem-se passadas até estabilizar (limite de iterações).

### 6. Etapa 4 — insularidade (triplete, nível de comunidade)

- Não se move vértice a vértice: consideram-se **pares de comunidades** `(k,j)`.
- Para cada par, funde-se a **menor comunidade (por número de vértices)** na **maior**; em empate de tamanho, funde-se o menor **ID** no maior.
- Simula-se a fusão (cópia da partição, fusão, renumerar IDs contíguos `0…K−1`), avalia-se **triplete**; escolhe-se a fusão que **mais aumenta** triplete e repete-se enquanto houver melhoria.
- **Debug:** em cada passada imprime-se no terminal (e, se houver `output_dir`, em **`Fase4_debug.txt`**) o triplete atual, σ/τ/ι, e para cada par candidato: tamanhos, arestas internas, arestas entre comunidades, ψ do par **(menor→maior)**, triplete após a fusão e Δ.

## Ficheiros de saída (`output_dir`)

| Ficheiro | Conteúdo |
|----------|----------|
| `Fase1.txt` | Partição após a gulosa; órfãos como **`-1`** |
| `Fase2.txt` | Após órfãos (twins) |
| `Fase3.txt` | Após refinamento de bordas (twins) |
| `Fase4.txt` | Após fusões por insularidade (triplete) |
| `partitions.txt` | Igual à partição final (mesmo que `Fase4.txt` em condições normais) |
| `Fase4_debug.txt` | Traço detalhado das decisões da etapa 4 |

## Avaliação externa

O programa `sim` lê uma partição já gravada e imprime métricas de modularidade, twins e triplete, sem rerodar o particionador.

---

*Documento alinhado ao código em `partitioner.c`, `objective.c` e `graph_stats.c`.*
