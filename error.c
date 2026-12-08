#include "error.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>
#include <stdlib.h>

struct PositionData {
    // 1-based line number
    unsigned int line;

    // 0-based column
    unsigned int column;

    // full line, '\n' included and '\0'-terminated
    char* line_content;

    // chars in line_content
    size_t line_length;
};

static struct PositionData get_position(FILE* fptr) {
    const long position = ftell(fptr);
    rewind(fptr);

    unsigned int line = 1;
    long line_start = 0;

    size_t cap = 128, len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) exit(EXIT_FAILURE);

    int c;
    long pos = 0;

    while (pos < position && (c = getc(fptr)) != EOF) {
        if (c == '\n') {
            ++line;
            line_start = pos + 1;
            len = 0;
        } else {
            if (len + 1 >= cap) {
                cap *= 2;

                char *tmp = realloc(buf, cap);
                if (tmp == NULL) exit(EXIT_FAILURE);

                buf = tmp;
            }

            buf[len++] = (char)c;
        }
        ++pos;
    }

    // Just assuming that a line ends with '\n'.
    while (len == 0 || buf[len - 1] != '\n') {
        c = getc(fptr);

        if (c == EOF) break;
        if (len + 1 >= cap) {
            cap *= 2;
            char *tmp = realloc(buf, cap);
            if (tmp == NULL) exit(EXIT_FAILURE);
            buf = tmp;
        }

        buf[len++] = (char)c;
    }
    buf[len] = '\0';

    fseek(fptr, position, SEEK_SET);

    return (struct PositionData) {
        .line = line,
        .column = (unsigned int)(position - line_start),
        .line_content = buf,
        .line_length = len,
    };
}

void print_parser_error(FILE* fptr, const char* file_name, const char* error_type, const char* error_message) {
    struct PositionData p = get_position(fptr);

    fprintf(stderr, "Char: %c\n", getc(fptr)); // TODO: Remove

    fprintf(stderr, "ERROR: %s\n", error_type);
    fprintf(stderr, "--> %s:%u:%u\n", file_name, p.line, p.column);

    // Copied and modified from https://stackoverflow.com/a/5604971
    int width = snprintf(NULL, 0, "%u", p.line);

    fprintf(stderr, "%*s |\n", width, "");
    fprintf(stderr, "%u | %s", p.line, p.line_content);

    if (p.line_length == 0 || p.line_content[p.line_length - 1] != '\n') {
        fputc('\n', stderr);
    }

    fprintf(stderr, "%*s | %*s^ %s\n", width, "", p.column, "", error_message);
}
