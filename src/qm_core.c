#include "qm_core.h"

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define QM_ALPHABET "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define QM_ALPHA_LEN 26
#define QM_MAX_PI 64

/* Each term represents fixed bits in `value` and don't-care ('_') positions in `mask`. */
typedef struct {
    uint64_t value;
    uint64_t mask;
} QmTerm;

typedef struct {
    QmTerm *items;
    size_t count;
    size_t cap;
} QmTermVec;

static uint64_t qm_valid_mask(int vars) {
    return (vars >= 64) ? UINT64_MAX : ((1ULL << vars) - 1ULL);
}

static int qm_popcount64(uint64_t x) {
    int count = 0;
    while (x != 0) {
        x &= (x - 1);
        count++;
    }
    return count;
}

static char *qm_strdup(const char *s) {
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1);
    if (copy != NULL) {
        memcpy(copy, s, len + 1);
    }
    return copy;
}

static int qm_cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static int qm_cmp_term(const void *a, const void *b) {
    const QmTerm *x = (const QmTerm *)a;
    const QmTerm *y = (const QmTerm *)b;
    if (x->mask != y->mask) {
        return (x->mask > y->mask) - (x->mask < y->mask);
    }
    return (x->value > y->value) - (x->value < y->value);
}

static int qm_cmp_mask_popcount(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;
    int px = qm_popcount64(x);
    int py = qm_popcount64(y);
    if (px != py) {
        return px - py;
    }
    return (x > y) - (x < y);
}

static bool qm_u64_push(QmU64List *list, size_t *cap, uint64_t value) {
    if (list->count == *cap) {
        size_t new_cap = (*cap == 0) ? 8 : (*cap * 2);
        if (new_cap <= *cap || new_cap > SIZE_MAX / sizeof(uint64_t)) {
            return false;
        }
        uint64_t *grown = (uint64_t *)realloc(list->items, new_cap * sizeof(uint64_t));
        if (grown == NULL) {
            return false;
        }
        list->items = grown;
        *cap = new_cap;
    }
    list->items[list->count++] = value;
    return true;
}

static bool qm_term_push(QmTermVec *vec, QmTerm term) {
    if (vec->count == vec->cap) {
        size_t new_cap = (vec->cap == 0) ? 16 : (vec->cap * 2);
        if (new_cap <= vec->cap || new_cap > SIZE_MAX / sizeof(QmTerm)) {
            return false;
        }
        QmTerm *grown = (QmTerm *)realloc(vec->items, new_cap * sizeof(QmTerm));
        if (grown == NULL) {
            return false;
        }
        vec->items = grown;
        vec->cap = new_cap;
    }
    vec->items[vec->count++] = term;
    return true;
}

static bool qm_str_push(QmStringList *list, size_t *cap, char *owned) {
    if (list->count == *cap) {
        size_t new_cap = (*cap == 0) ? 8 : (*cap * 2);
        if (new_cap <= *cap || new_cap > SIZE_MAX / sizeof(char *)) {
            free(owned);
            return false;
        }
        char **grown = (char **)realloc(list->items, new_cap * sizeof(char *));
        if (grown == NULL) {
            free(owned);
            return false;
        }
        list->items = grown;
        *cap = new_cap;
    }
    list->items[list->count++] = owned;
    return true;
}

void qm_u64_list_free(QmU64List *list) {
    if (list == NULL) {
        return;
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

void qm_string_list_free(QmStringList *list) {
    if (list == NULL) {
        return;
    }
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i]);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

const char *qm_status_message(QmStatus status) {
    switch (status) {
    case QM_OK:
        return "OK";
    case QM_ERR_INVALID_INPUT:
        return "Invalid input format. Enter comma-separated non-negative integers.";
    case QM_ERR_OUT_OF_RANGE:
        return "Value is out of range for the selected number of variables.";
    case QM_ERR_OVERLAP:
        return "A minterm cannot also appear in don't-cares.";
    case QM_ERR_TOO_MANY_PI:
        return "Too many prime implicants (maximum 64 supported by Petrick's method).";
    case QM_ERR_ALLOC:
        return "Out of memory.";
    default:
        return "Unknown error.";
    }
}

QmStatus qm_parse_u64_list(const char *input, int vars, QmU64List *out) {
    if (out == NULL) {
        return QM_ERR_INVALID_INPUT;
    }
    out->items = NULL;
    out->count = 0;

    if (input == NULL || vars < 1 || vars > QM_MAX_VARS) {
        return QM_ERR_INVALID_INPUT;
    }

    uint64_t max_val = qm_valid_mask(vars);
    size_t cap = 0;
    const char *p = input;

    while (isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return QM_ERR_INVALID_INPUT;
    }

    while (*p != '\0') {
        if (*p == '-') {
            p++;
            if (!isdigit((unsigned char)*p)) {
                qm_u64_list_free(out);
                return QM_ERR_INVALID_INPUT;
            }
            qm_u64_list_free(out);
            return QM_ERR_OUT_OF_RANGE;
        }
        if (!isdigit((unsigned char)*p)) {
            qm_u64_list_free(out);
            return QM_ERR_INVALID_INPUT;
        }

        const char *start = p;
        while (isdigit((unsigned char)*p)) {
            p++;
        }
        if (*p != '\0' && *p != ',' && !isspace((unsigned char)*p)) {
            qm_u64_list_free(out);
            return QM_ERR_INVALID_INPUT;
        }

        errno = 0;
        char *end = NULL;
        unsigned long long raw = strtoull(start, &end, 10);
        if (errno == ERANGE || end != p || (uint64_t)raw > max_val) {
            qm_u64_list_free(out);
            return QM_ERR_OUT_OF_RANGE;
        }
        if (!qm_u64_push(out, &cap, (uint64_t)raw)) {
            qm_u64_list_free(out);
            return QM_ERR_ALLOC;
        }

        while (isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == ',') {
            p++;
            while (isspace((unsigned char)*p)) {
                p++;
            }
            if (*p == '\0') {
                qm_u64_list_free(out);
                return QM_ERR_INVALID_INPUT;
            }
        }
    }

    return QM_OK;
}

static size_t qm_dedup_u64(uint64_t *arr, size_t count) {
    if (count == 0) {
        return 0;
    }
    qsort(arr, count, sizeof(uint64_t), qm_cmp_u64);
    size_t write = 1;
    for (size_t read = 1; read < count; read++) {
        if (arr[read] != arr[write - 1]) {
            arr[write++] = arr[read];
        }
    }
    return write;
}

static bool qm_has_overlap(const uint64_t *a, size_t na, const uint64_t *b, size_t nb) {
    size_t i = 0;
    size_t j = 0;
    while (i < na && j < nb) {
        if (a[i] == b[j]) {
            return true;
        }
        if (a[i] < b[j]) {
            i++;
        } else {
            j++;
        }
    }
    return false;
}

static size_t qm_dedup_terms(QmTerm *arr, size_t count) {
    if (count == 0) {
        return 0;
    }
    qsort(arr, count, sizeof(QmTerm), qm_cmp_term);
    size_t write = 1;
    for (size_t read = 1; read < count; read++) {
        if (arr[read].value != arr[write - 1].value || arr[read].mask != arr[write - 1].mask) {
            arr[write++] = arr[read];
        }
    }
    return write;
}

static bool qm_term_covers(QmTerm term, uint64_t minterm) {
    return (minterm & ~term.mask) == term.value;
}

static char *qm_format_term(QmTerm term, int vars) {
    uint64_t valid = qm_valid_mask(vars);
    if ((term.mask & valid) == valid) {
        return qm_strdup("1");
    }

    /* Worst case per variable: letter + digit + prime = 3 bytes, plus NUL. */
    char *buf = (char *)malloc((size_t)vars * 3 + 1);
    if (buf == NULL) {
        return NULL;
    }

    size_t pos = 0;
    for (int idx = 0; idx < vars; idx++) {
        uint64_t bit = 1ULL << (vars - 1 - idx);
        if ((term.mask & bit) != 0) {
            continue;
        }
        int excess = idx / QM_ALPHA_LEN;
        buf[pos++] = QM_ALPHABET[idx % QM_ALPHA_LEN];
        if (excess > 0) {
            buf[pos++] = (char)('0' + excess);
        }
        if ((term.value & bit) == 0) {
            buf[pos++] = '\'';
        }
    }
    buf[pos] = '\0';
    return buf;
}

static char *qm_format_solution(uint64_t cover_mask, const QmTerm *pis, size_t pi_count, int vars) {
    size_t cap = 32;
    size_t len = 0;
    char *out = (char *)malloc(cap);
    if (out == NULL) {
        return NULL;
    }
    out[0] = '\0';

    bool first = true;
    for (size_t i = 0; i < pi_count; i++) {
        if ((cover_mask & (1ULL << i)) == 0) {
            continue;
        }
        char *term_str = qm_format_term(pis[i], vars);
        if (term_str == NULL) {
            free(out);
            return NULL;
        }
        size_t sep_len = first ? 0 : 3;
        size_t term_len = strlen(term_str);
        size_t needed = len + sep_len + term_len + 1;
        if (needed > cap) {
            while (cap < needed) {
                if (cap > SIZE_MAX / 2) {
                    free(term_str);
                    free(out);
                    return NULL;
                }
                cap *= 2;
            }
            char *grown = (char *)realloc(out, cap);
            if (grown == NULL) {
                free(term_str);
                free(out);
                return NULL;
            }
            out = grown;
        }
        if (!first) {
            memcpy(out + len, " + ", 3);
            len += 3;
        }
        memcpy(out + len, term_str, term_len + 1);
        len += term_len;
        free(term_str);
        first = false;
    }
    return out;
}

/* Removes exact duplicates and proper supersets (absorption law: X + XY = X). */
static size_t qm_absorb_masks(uint64_t *masks, size_t count) {
    if (count == 0) {
        return 0;
    }
    qsort(masks, count, sizeof(uint64_t), qm_cmp_mask_popcount);
    size_t kept = 0;
    for (size_t i = 0; i < count; i++) {
        bool absorbed = false;
        for (size_t j = 0; j < kept; j++) {
            if ((masks[j] & masks[i]) == masks[j]) {
                absorbed = true;
                break;
            }
        }
        if (!absorbed) {
            masks[kept++] = masks[i];
        }
    }
    return kept;
}

static QmStatus qm_find_prime_implicants(const uint64_t *pool, size_t pool_count, QmTermVec *out_pis) {
    QmTermVec current = {NULL, 0, 0};
    for (size_t i = 0; i < pool_count; i++) {
        QmTerm t = {pool[i], 0};
        if (!qm_term_push(&current, t)) {
            free(current.items);
            return QM_ERR_ALLOC;
        }
    }

    while (current.count > 0) {
        bool *used = (bool *)calloc(current.count, sizeof(bool));
        if (used == NULL) {
            free(current.items);
            return QM_ERR_ALLOC;
        }

        QmTermVec next = {NULL, 0, 0};
        for (size_t i = 0; i < current.count; i++) {
            for (size_t j = i + 1; j < current.count; j++) {
                if (current.items[i].mask != current.items[j].mask) {
                    continue;
                }
                uint64_t diff = current.items[i].value ^ current.items[j].value;
                /* Combine terms differing in exactly one fixed bit position. */
                if (diff != 0 && (diff & (diff - 1)) == 0) {
                    used[i] = true;
                    used[j] = true;
                    QmTerm merged = {current.items[i].value & current.items[j].value,
                                     current.items[i].mask | diff};
                    if (!qm_term_push(&next, merged)) {
                        free(used);
                        free(current.items);
                        free(next.items);
                        return QM_ERR_ALLOC;
                    }
                }
            }
        }

        for (size_t i = 0; i < current.count; i++) {
            if (!used[i] && !qm_term_push(out_pis, current.items[i])) {
                free(used);
                free(current.items);
                free(next.items);
                return QM_ERR_ALLOC;
            }
        }

        free(used);
        free(current.items);
        next.count = qm_dedup_terms(next.items, next.count);
        current = next;
    }

    out_pis->count = qm_dedup_terms(out_pis->items, out_pis->count);
    return QM_OK;
}

static QmStatus qm_petrick_covers(const uint64_t *minterms, size_t minterms_count,
                                  const QmTerm *pis, size_t pi_count,
                                  QmU64List *out_covers) {
    uint64_t *col_masks = (uint64_t *)calloc(minterms_count, sizeof(uint64_t));
    if (col_masks == NULL) {
        return QM_ERR_ALLOC;
    }

    for (size_t c = 0; c < minterms_count; c++) {
        for (size_t r = 0; r < pi_count; r++) {
            if (qm_term_covers(pis[r], minterms[c])) {
                col_masks[c] |= (1ULL << r);
            }
        }
    }

    /* Pull out essential PIs first so Petrick only expands the reduced cyclic chart. */
    uint64_t essential = 0;
    for (size_t c = 0; c < minterms_count; c++) {
        if (qm_popcount64(col_masks[c]) == 1) {
            essential |= col_masks[c];
        }
    }

    QmU64List products = {NULL, 0};
    size_t prod_cap = 0;
    if (!qm_u64_push(&products, &prod_cap, essential)) {
        free(col_masks);
        return QM_ERR_ALLOC;
    }

    for (size_t c = 0; c < minterms_count; c++) {
        if ((col_masks[c] & essential) != 0) {
            continue;
        }
        uint64_t opts = col_masks[c];
        QmU64List next = {NULL, 0};
        size_t next_cap = 0;

        for (size_t i = 0; i < products.count; i++) {
            uint64_t remaining = opts;
            while (remaining != 0) {
                uint64_t lsb = remaining & (~remaining + 1ULL);
                remaining ^= lsb;
                if (!qm_u64_push(&next, &next_cap, products.items[i] | lsb)) {
                    free(col_masks);
                    qm_u64_list_free(&products);
                    qm_u64_list_free(&next);
                    return QM_ERR_ALLOC;
                }
            }
        }

        qm_u64_list_free(&products);
        next.count = qm_absorb_masks(next.items, next.count);
        products = next;
        prod_cap = next_cap;
    }

    free(col_masks);

    int min_terms = QM_MAX_PI + 1;
    for (size_t i = 0; i < products.count; i++) {
        int pc = qm_popcount64(products.items[i]);
        if (pc < min_terms) {
            min_terms = pc;
        }
    }

    size_t out_cap = 0;
    for (size_t i = 0; i < products.count; i++) {
        if (qm_popcount64(products.items[i]) == min_terms) {
            if (!qm_u64_push(out_covers, &out_cap, products.items[i])) {
                qm_u64_list_free(&products);
                qm_u64_list_free(out_covers);
                return QM_ERR_ALLOC;
            }
        }
    }

    qm_u64_list_free(&products);
    return QM_OK;
}

QmStatus qm_solve(int vars,
                  const uint64_t *minterms, size_t minterms_count,
                  const uint64_t *dontcares, size_t dontcares_count,
                  QmStringList *out_functions) {
    if (out_functions == NULL) {
        return QM_ERR_INVALID_INPUT;
    }
    out_functions->items = NULL;
    out_functions->count = 0;

    if (vars < 1 || vars > QM_MAX_VARS || minterms == NULL || minterms_count == 0) {
        return QM_ERR_INVALID_INPUT;
    }
    if (dontcares_count > 0 && dontcares == NULL) {
        return QM_ERR_INVALID_INPUT;
    }

    uint64_t max_val = qm_valid_mask(vars);
    for (size_t i = 0; i < minterms_count; i++) {
        if (minterms[i] > max_val) {
            return QM_ERR_OUT_OF_RANGE;
        }
    }
    for (size_t i = 0; i < dontcares_count; i++) {
        if (dontcares[i] > max_val) {
            return QM_ERR_OUT_OF_RANGE;
        }
    }

    uint64_t *m_sorted = (uint64_t *)malloc(minterms_count * sizeof(uint64_t));
    if (m_sorted == NULL) {
        return QM_ERR_ALLOC;
    }
    memcpy(m_sorted, minterms, minterms_count * sizeof(uint64_t));
    size_t m_count = qm_dedup_u64(m_sorted, minterms_count);

    uint64_t *d_sorted = NULL;
    size_t d_count = 0;
    if (dontcares_count > 0) {
        d_sorted = (uint64_t *)malloc(dontcares_count * sizeof(uint64_t));
        if (d_sorted == NULL) {
            free(m_sorted);
            return QM_ERR_ALLOC;
        }
        memcpy(d_sorted, dontcares, dontcares_count * sizeof(uint64_t));
        d_count = qm_dedup_u64(d_sorted, dontcares_count);
        if (qm_has_overlap(m_sorted, m_count, d_sorted, d_count)) {
            free(m_sorted);
            free(d_sorted);
            return QM_ERR_OVERLAP;
        }
    }

    size_t pool_count = m_count + d_count;
    uint64_t *pool = (uint64_t *)malloc(pool_count * sizeof(uint64_t));
    if (pool == NULL) {
        free(m_sorted);
        free(d_sorted);
        return QM_ERR_ALLOC;
    }
    memcpy(pool, m_sorted, m_count * sizeof(uint64_t));
    if (d_count > 0) {
        memcpy(pool + m_count, d_sorted, d_count * sizeof(uint64_t));
    }
    free(d_sorted);

    QmTermVec pis = {NULL, 0, 0};
    QmStatus status = qm_find_prime_implicants(pool, pool_count, &pis);
    free(pool);
    if (status != QM_OK) {
        free(m_sorted);
        free(pis.items);
        return status;
    }
    if (pis.count > QM_MAX_PI) {
        free(m_sorted);
        free(pis.items);
        return QM_ERR_TOO_MANY_PI;
    }

    QmU64List covers = {NULL, 0};
    status = qm_petrick_covers(m_sorted, m_count, pis.items, pis.count, &covers);
    free(m_sorted);
    if (status != QM_OK) {
        free(pis.items);
        return status;
    }

    size_t out_cap = 0;
    for (size_t i = 0; i < covers.count; i++) {
        char *expr = qm_format_solution(covers.items[i], pis.items, pis.count, vars);
        if (expr == NULL || !qm_str_push(out_functions, &out_cap, expr)) {
            qm_u64_list_free(&covers);
            free(pis.items);
            qm_string_list_free(out_functions);
            return QM_ERR_ALLOC;
        }
    }

    qm_u64_list_free(&covers);
    free(pis.items);
    return QM_OK;
}
