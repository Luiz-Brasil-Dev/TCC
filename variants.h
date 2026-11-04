#ifndef VARIANTS_H
#define VARIANTS_H

#include <stdio.h>
#include <string.h>

/*
 * Variantes do particionador (eixos independentes). Registo completo, fórmulas e estado
 * de cada uma em docs/variantes.md.
 *
 *   P — partição inicial   (P1 default)
 *   A — atratividade τ     (A1 default)
 *   I — insularidade       (I1 default; só Etapa 4; I4/I5 = DEC-037)
 *   S — integridade σ      (S1 default; S3 = DEC-035)
 */

typedef enum {
    ATTRACTIVITY_A1 = 1, /* tvk: triângulos internos; η = t/(t+tmax) */
    ATTRACTIVITY_A2 = 2, /* tvk: igual A1; η = 1/N (empates) */
    ATTRACTIVITY_A3 = 3, /* tvk: internos + wedges quase-contidos; η = A1 */
    ATTRACTIVITY_A4 = 4, /* tvk: só triângulos que contêm v (o_{v,i}); η = A1 (DEC-038) */
    ATTRACTIVITY_A5 = 5, /* tvk de A4; η = o_{v,k}/Σ_i o_{v,i} − vol_k/vol(R_k) (DEC-038) */
    ATTRACTIVITY_A6 = 6  /* tvk de A4; η de A2 = 1/#{i : o_{v,i} ≥ o_{v,k}} (DEC-038) */
} AttractivityVariant;

typedef enum {
    INSULARITY_I1 = 1, /* T_in(from) < T_cross(from,into) */
    INSULARITY_I2 = 2, /* E_in(from) <= e(from,into) */
    INSULARITY_I3 = 3, /* T_in(from) <= E_tri(from,into) */
    INSULARITY_I4 = 4, /* termo nulo: 2m·e(i,j) > vol_i·vol_j; funde com o vizinho de maior excesso (DEC-037) */
    INSULARITY_I5 = 5, /* ganho de Σ n_k·σ_k (fórmula S3) > 0; funde com o vizinho de maior ganho (DEC-037) */
    INSULARITY_I6 = 6  /* I4 exigindo T_cross(i,j) > 0 (evidência triangular entre as duas) (DEC-037) */
} InsularityVariant;

typedef enum {
    INTEGRITY_S1 = 1, /* eficiência Latora–Marchiori E_k */
    INTEGRITY_S2 = 2, /* densidade ρ_k = 2m_k/(n_k(n_k-1)) */
    INTEGRITY_S3 = 3  /* fração interna menos esperada: 2m_k/vol_k − vol_k/2m (DEC-035) */
} IntegrityVariant;

typedef enum {
    INITIAL_P1 = 1, /* fecho triangular guloso */
    INITIAL_P2 = 2  /* singleton por vértice no 2-core; fora do núcleo = -1 */
} InitialPartitionVariant;

/* Seleção completa de variantes de uma execução. */
typedef struct {
    InitialPartitionVariant initial;
    AttractivityVariant attractivity;
    InsularityVariant insularity;
    IntegrityVariant integrity;
} VariantSet;

#define VARIANT_SET_DEFAULT                                                                         \
    { .initial = INITIAL_P1, .attractivity = ATTRACTIVITY_A1, .insularity = INSULARITY_I1,          \
      .integrity = INTEGRITY_S1 }

/* "A1", "I3", … — valores fora do enum devolvem "?". */
static inline const char *variant_code_name(char letter, int value) {
    static const char *const names[4][7] = {
        {"?", "P1", "P2", "?", "?", "?", "?"},
        {"?", "A1", "A2", "A3", "A4", "A5", "A6"},
        {"?", "I1", "I2", "I3", "I4", "I5", "I6"},
        {"?", "S1", "S2", "S3", "?", "?", "?"},
    };
    const char *letters = "PAIS";
    const char *pos = strchr(letters, letter);
    if (!pos || letter == '\0' || value < 0 || value > 6)
        return "?";
    return names[pos - letters][value];
}

static inline const char *initial_name(InitialPartitionVariant p) { return variant_code_name('P', (int)p); }
static inline const char *attractivity_name(AttractivityVariant a) { return variant_code_name('A', (int)a); }
static inline const char *insularity_name(InsularityVariant i) { return variant_code_name('I', (int)i); }
static inline const char *integrity_name(IntegrityVariant s) { return variant_code_name('S', (int)s); }

/* Número de variantes por eixo (P2, A3, I6, S3). */
static inline int variant_axis_max(char letter) {
    switch (letter) {
    case 'P':
        return 2;
    case 'A':
        return 6;
    case 'S':
        return 3;
    case 'I':
        return 6;
    }
    return 0;
}

/*
 * Interpreta uma flag de linha de comando "--X<n>" (X ∈ allowed_axes, ex. "PAIS" ou "AS").
 * Devolve 0 se arg não é flag de variante, 1 se aplicou, -1 em erro (já reportado em stderr):
 * valor fora do intervalo ou duas flags diferentes no mesmo eixo.
 * seen_mask guarda os eixos já fixados (bit por posição em "PAIS").
 */
static inline int parse_variant_flag(const char *arg, const char *allowed_axes, VariantSet *v, unsigned *seen_mask) {

    if (!arg || arg[0] != '-' || arg[1] != '-' || arg[2] == '\0' || !strchr(allowed_axes, arg[2]))
        return 0;

    char axis = arg[2];
    int max = variant_axis_max(axis);
    if (max == 0 || arg[3] < '1' || arg[3] > '0' + max || arg[4] != '\0') {
        fprintf(stderr, "Flag inválida: %s\n", arg);
        return -1;
    }

    int value = arg[3] - '0';
    int current = axis == 'P' ? (int)v->initial
                : axis == 'A' ? (int)v->attractivity
                : axis == 'I' ? (int)v->insularity
                              : (int)v->integrity;

    unsigned bit = 1u << (strchr("PAIS", axis) - "PAIS");
    if ((*seen_mask & bit) && current != value) {
        fprintf(stderr, "Erro: só uma flag por eixo de variante (--%c1…).\n", axis);
        return -1;
    }

    switch (axis) {
    case 'P':
        v->initial = (InitialPartitionVariant)value;
        break;
    case 'A':
        v->attractivity = (AttractivityVariant)value;
        break;
    case 'I':
        v->insularity = (InsularityVariant)value;
        break;
    default:
        v->integrity = (IntegrityVariant)value;
        break;
    }
    *seen_mask |= bit;
    return 1;
}

#endif
