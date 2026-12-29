#include "qm_core.h"

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QM_LINE_BUF_SIZE 4096

static bool read_line(char *buf, size_t size) {
    if (fgets(buf, (int)size, stdin) == NULL) {
        return false;
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[--len] = '\0';
        if (len > 0 && buf[len - 1] == '\r') {
            buf[--len] = '\0';
        }
    } else if (!feof(stdin)) {
        /* Input exceeded buffer; drain rest of the line and signal caller. */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
        buf[0] = '\0';
        return true;
    }
    return true;
}

static bool parse_vars(const char *line, int *out_vars) {
    const char *p = line;
    while (isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return false;
    }

    errno = 0;
    char *end = NULL;
    long val = strtol(p, &end, 10);
    if (errno == ERANGE || end == p) {
        return false;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0' || val < 1 || val > QM_MAX_VARS) {
        return false;
    }
    *out_vars = (int)val;
    return true;
}

int main(void) {
    char line[QM_LINE_BUF_SIZE];
    int vars = 0;

    for (;;) {
        printf("Enter number of variables (1-%d): ", QM_MAX_VARS);
        fflush(stdout);
        if (!read_line(line, sizeof(line))) {
            fprintf(stderr, "\nInput ended unexpectedly.\n");
            return 1;
        }
        if (parse_vars(line, &vars)) {
            break;
        }
        printf("ERROR: Enter an integer between 1 and %d.\n", QM_MAX_VARS);
    }

    QmU64List minterms = {NULL, 0};
    for (;;) {
        printf("Enter comma-separated minterms (e.g. 0, 1, 2): ");
        fflush(stdout);
        if (!read_line(line, sizeof(line))) {
            fprintf(stderr, "\nInput ended unexpectedly.\n");
            return 1;
        }
        QmStatus st = qm_parse_u64_list(line, vars, &minterms);
        if (st == QM_OK) {
            break;
        }
        printf("ERROR: %s\n", qm_status_message(st));
    }

    bool add_dontcares = false;
    for (;;) {
        printf("Do you want to add don't-cares? [Y / n] ");
        fflush(stdout);
        if (!read_line(line, sizeof(line))) {
            fprintf(stderr, "\nInput ended unexpectedly.\n");
            qm_u64_list_free(&minterms);
            return 1;
        }
        if (line[0] != '\0' && line[1] == '\0') {
            int c = tolower((unsigned char)line[0]);
            if (c == 'y') {
                add_dontcares = true;
                break;
            }
            if (c == 'n') {
                break;
            }
        }
        printf("ERROR: Enter 'Y' or 'n'.\n");
    }

    QmU64List dontcares = {NULL, 0};
    QmStringList solutions = {NULL, 0};
    int exit_code = 0;

    if (add_dontcares) {
        for (;;) {
            printf("Enter comma-separated don't-cares (e.g. 3, 7): ");
            fflush(stdout);
            if (!read_line(line, sizeof(line))) {
                fprintf(stderr, "\nInput ended unexpectedly.\n");
                exit_code = 1;
                goto cleanup;
            }
            QmStatus st = qm_parse_u64_list(line, vars, &dontcares);
            if (st == QM_OK) {
                break;
            }
            printf("ERROR: %s\n", qm_status_message(st));
        }
    }

    QmStatus st = qm_solve(vars,
                           minterms.items, minterms.count,
                           dontcares.items, dontcares.count,
                           &solutions);
    if (st != QM_OK) {
        fprintf(stderr, "ERROR: %s\n", qm_status_message(st));
        exit_code = 1;
        goto cleanup;
    }

    printf("Possible Functions:\n");
    for (size_t i = 0; i < solutions.count; i++) {
        printf("%s\n", solutions.items[i]);
    }

cleanup:
    qm_string_list_free(&solutions);
    qm_u64_list_free(&dontcares);
    qm_u64_list_free(&minterms);
    return exit_code;
}
