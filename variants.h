#ifndef VARIANTS_H
#define VARIANTS_H

/*
 * Matriz de experimentos: atratividade A1|A2|A3 × insularidade I1|I2|I3.
 * Ver experiments/variants.md.
 */

typedef enum {
    ATTRACTIVITY_A1 = 1, /* tvk: triângulos internos; η = t/(t+tmax) */
    ATTRACTIVITY_A2 = 2, /* tvk: igual A1; η = 1/N (empates) */
    ATTRACTIVITY_A3 = 3  /* tvk: internos + wedges quase-contidos; η = A1 */
} AttractivityVariant;

typedef enum {
    INSULARITY_I1 = 1, /* T_in(from) < T_cross(from,into) */
    INSULARITY_I2 = 2, /* E_in(from) <= e(from,into) */
    INSULARITY_I3 = 3  /* T_in(from) <= E_tri(from,into) */
} InsularityVariant;

static inline const char *attractivity_name(AttractivityVariant a) {
    switch (a) {
    case ATTRACTIVITY_A1:
        return "A1";
    case ATTRACTIVITY_A2:
        return "A2";
    case ATTRACTIVITY_A3:
        return "A3";
    }
    return "?";
}

static inline const char *insularity_name(InsularityVariant i) {
    switch (i) {
    case INSULARITY_I1:
        return "I1";
    case INSULARITY_I2:
        return "I2";
    case INSULARITY_I3:
        return "I3";
    }
    return "?";
}

/* Aceita "A1"/"a1"/"1". Devolve 0 se inválido. */
static inline int parse_attractivity(const char *s, AttractivityVariant *out) {
    if (!s || !out)
        return 0;
    if ((s[0] == 'A' || s[0] == 'a') && s[1] && !s[2]) {
        if (s[1] == '1') {
            *out = ATTRACTIVITY_A1;
            return 1;
        }
        if (s[1] == '2') {
            *out = ATTRACTIVITY_A2;
            return 1;
        }
        if (s[1] == '3') {
            *out = ATTRACTIVITY_A3;
            return 1;
        }
    }
    return 0;
}

static inline int parse_insularity(const char *s, InsularityVariant *out) {
    if (!s || !out)
        return 0;
    if ((s[0] == 'I' || s[0] == 'i') && s[1] && !s[2]) {
        if (s[1] == '1') {
            *out = INSULARITY_I1;
            return 1;
        }
        if (s[1] == '2') {
            *out = INSULARITY_I2;
            return 1;
        }
        if (s[1] == '3') {
            *out = INSULARITY_I3;
            return 1;
        }
    }
    return 0;
}

#endif
