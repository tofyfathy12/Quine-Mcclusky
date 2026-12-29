#include "qm_core.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool list_contains(const QmStringList *list, const char *target) {
    for (size_t i = 0; i < list->count; i++) {
        if (strcmp(list->items[i], target) == 0) {
            return true;
        }
    }
    return false;
}

static size_t count_terms(const char *sop) {
    size_t count = 1;
    for (const char *p = sop; *p != '\0'; p++) {
        if (*p == '+') {
            count++;
        }
    }
    return count;
}

static void test_standard_4var(void) {
    uint64_t m[] = {0, 1, 2, 5, 6, 7, 8, 9, 10, 14};
    QmStringList out = {NULL, 0};
    assert(qm_solve(4, m, 10, NULL, 0, &out) == QM_OK);
    assert(out.count == 1);
    assert(count_terms(out.items[0]) == 3);
    assert(strstr(out.items[0], "B'C'") != NULL);
    assert(strstr(out.items[0], "CD'") != NULL);
    assert(strstr(out.items[0], "A'BD") != NULL);
    qm_string_list_free(&out);
}

static void test_dontcares_4var(void) {
    uint64_t m[] = {4, 8, 10, 11, 12, 15};
    uint64_t d[] = {9, 14};
    QmStringList out = {NULL, 0};
    assert(qm_solve(4, m, 6, d, 2, &out) == QM_OK);
    assert(out.count == 2);
    for (size_t i = 0; i < out.count; i++) {
        assert(count_terms(out.items[i]) == 3);
        assert(strstr(out.items[i], "AC") != NULL);
        assert(strstr(out.items[i], "BC'D'") != NULL);
        assert(strstr(out.items[i], "AB'") != NULL || strstr(out.items[i], "AD'") != NULL);
    }
    qm_string_list_free(&out);
}

static void test_tautology_and_single(void) {
    uint64_t all[] = {0, 1, 2, 3, 4, 5, 6, 7};
    QmStringList out = {NULL, 0};
    assert(qm_solve(3, all, 8, NULL, 0, &out) == QM_OK);
    assert(out.count == 1);
    assert(list_contains(&out, "1"));
    qm_string_list_free(&out);

    uint64_t one[] = {5};
    assert(qm_solve(3, one, 1, NULL, 0, &out) == QM_OK);
    assert(out.count == 1);
    assert(list_contains(&out, "AB'C"));
    qm_string_list_free(&out);
}

static void test_duplicates_and_cyclic_tie(void) {
    uint64_t dup[] = {3, 1, 3, 0, 1};
    QmStringList out = {NULL, 0};
    assert(qm_solve(2, dup, 5, NULL, 0, &out) == QM_OK);
    assert(out.count == 1);
    assert(count_terms(out.items[0]) == 2);
    assert(strstr(out.items[0], "A'") != NULL);
    assert(strstr(out.items[0], "B") != NULL);
    qm_string_list_free(&out);

    /* Classic 3-variable cyclic chart with two tied 3-term minimal SOP covers. */
    uint64_t cyclic[] = {0, 1, 2, 5, 6, 7};
    assert(qm_solve(3, cyclic, 6, NULL, 0, &out) == QM_OK);
    assert(out.count == 2);
    assert(count_terms(out.items[0]) == 3);
    assert(count_terms(out.items[1]) == 3);
    qm_string_list_free(&out);
}

static void test_64_variables_sparse(void) {
    uint64_t pair[] = {0ULL, 1ULL};
    QmStringList out = {NULL, 0};
    assert(qm_solve(64, pair, 2, NULL, 0, &out) == QM_OK);
    assert(out.count == 1);
    assert(strstr(out.items[0], "A'") != NULL);
    assert(strstr(out.items[0], "A1'") != NULL);
    assert(strstr(out.items[0], "K2'") != NULL);
    assert(strstr(out.items[0], "L2") == NULL);
    qm_string_list_free(&out);

    uint64_t max_m[] = {UINT64_MAX};
    assert(qm_solve(64, max_m, 1, NULL, 0, &out) == QM_OK);
    assert(out.count == 1);
    assert(strstr(out.items[0], "L2") != NULL);
    assert(strchr(out.items[0], '\'') == NULL);
    qm_string_list_free(&out);
}

static void test_parser_and_errors(void) {
    QmU64List list = {NULL, 0};
    assert(qm_parse_u64_list("", 4, &list) == QM_ERR_INVALID_INPUT);
    assert(qm_parse_u64_list("   ", 4, &list) == QM_ERR_INVALID_INPUT);
    assert(qm_parse_u64_list("0, 1,", 4, &list) == QM_ERR_INVALID_INPUT);
    assert(qm_parse_u64_list(", 0, 1", 4, &list) == QM_ERR_INVALID_INPUT);
    assert(qm_parse_u64_list("12abc", 4, &list) == QM_ERR_INVALID_INPUT);
    assert(qm_parse_u64_list("-1", 4, &list) == QM_ERR_OUT_OF_RANGE);
    assert(qm_parse_u64_list("16", 4, &list) == QM_ERR_OUT_OF_RANGE);
    assert(qm_parse_u64_list("18446744073709551616", 64, &list) == QM_ERR_OUT_OF_RANGE);
    assert(qm_parse_u64_list("18446744073709551615", 64, &list) == QM_OK);
    assert(list.count == 1 && list.items[0] == UINT64_MAX);
    qm_u64_list_free(&list);

    uint64_t m[] = {1, 2};
    uint64_t d[] = {2, 3};
    QmStringList out = {NULL, 0};
    assert(qm_solve(4, m, 2, d, 2, &out) == QM_ERR_OVERLAP);
    assert(qm_solve(0, m, 2, NULL, 0, &out) == QM_ERR_INVALID_INPUT);
    assert(qm_solve(65, m, 2, NULL, 0, &out) == QM_ERR_INVALID_INPUT);
    qm_string_list_free(&out);
}

static void test_too_many_prime_implicants(void) {
    /* 65 even-parity 8-bit minterms: pairwise Hamming distance >= 2, so 65 isolated PIs. */
    uint64_t m[65];
    size_t count = 0;
    for (uint64_t x = 0; x < 256 && count < 65; x++) {
        uint64_t t = x;
        int ones = 0;
        while (t != 0) {
            t &= (t - 1);
            ones++;
        }
        if ((ones % 2) == 0) {
            m[count++] = x;
        }
    }
    assert(count == 65);
    QmStringList out = {NULL, 0};
    assert(qm_solve(8, m, count, NULL, 0, &out) == QM_ERR_TOO_MANY_PI);
    qm_string_list_free(&out);
}

int main(void) {
    test_standard_4var();
    test_dontcares_4var();
    test_tautology_and_single();
    test_duplicates_and_cyclic_tie();
    test_64_variables_sparse();
    test_parser_and_errors();
    test_too_many_prime_implicants();
    printf("All qm_core unit tests passed.\n");
    return 0;
}
