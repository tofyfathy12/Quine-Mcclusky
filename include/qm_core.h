#ifndef QM_CORE_H
#define QM_CORE_H

#include <stddef.h>
#include <stdint.h>

#define QM_MAX_VARS 64

typedef enum {
    QM_OK = 0,
    QM_ERR_INVALID_INPUT,
    QM_ERR_OUT_OF_RANGE,
    QM_ERR_OVERLAP,
    QM_ERR_TOO_MANY_PI,
    QM_ERR_ALLOC
} QmStatus;

typedef struct {
    char **items;
    size_t count;
} QmStringList;

typedef struct {
    uint64_t *items;
    size_t count;
} QmU64List;

/* Parses a comma- (or whitespace-) separated list of minterms or don't-cares in [0, 2^vars - 1]. */
QmStatus qm_parse_u64_list(const char *input, int vars, QmU64List *out);

/* Computes all minimum-term SOP expressions via Quine-McCluskey + Petrick's method. */
QmStatus qm_solve(int vars,
                  const uint64_t *minterms, size_t minterms_count,
                  const uint64_t *dontcares, size_t dontcares_count,
                  QmStringList *out_functions);

void qm_u64_list_free(QmU64List *list);
void qm_string_list_free(QmStringList *list);
const char *qm_status_message(QmStatus status);

#endif
