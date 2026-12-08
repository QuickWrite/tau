#include "lexer.h"
#include "error.h"

#include <assert.h>
#include <ctype.h>
#include <stdlib.h>

#define new_token(name, pos) (struct Token){.type = (name), .position = (pos)}

struct Lexer init_lexer(const char* const file_name) {
    FILE* fptr = fopen(file_name, "r");

    if(fptr == NULL) {
        return (struct Lexer){0};
    }

    struct Lexer lexer = {
        .fptr = fptr,
        .file_name = file_name
    };

    next_token(&lexer);

    return lexer;
}

void skip_whitespace(struct Lexer* const lexer) {
    int c;
    while((c = getc(lexer->fptr)) != EOF && isspace(c));

    if(c != EOF) {
        ungetc(c, lexer->fptr);
    }
}

void skip_comment(struct Lexer* const lexer) {
    int c;
    while((c = getc(lexer->fptr)) != EOF && c != '\n');
}

void skip_delimiter(struct Lexer* const lexer) {
    int c;
    while((c = getc(lexer->fptr)) != EOF && c == '-');

    if(c != EOF) {
        ungetc(c, lexer->fptr);
    }
}

char* get_identifier(struct Lexer* const lexer, int first, size_t pos) {
    size_t size = 16;
    char* buf = calloc(size, sizeof(char));
    if(buf == NULL) {
        fprintf(stderr, "Couldn't allocate enough memory.\n");
        exit(100);
    }

    buf[0] = (char)first;

    int c;
    size_t i = 1;
    for(; i < 255; ++i) {
        c = getc(lexer->fptr);

        if(!isalnum(c) && c != '_') {
            break;
        }

        if(i + 1 >= size) {
            size *= 2;
            char* tmp = realloc(buf, size);

            if(tmp == NULL) {
                free(buf);
                fprintf(stderr, "Couldn't allocate enough memory.\n");
                exit(100);
            }

            buf = tmp;
        }

        buf[i] = (char)c;
    }

    if(i >= 255) {
        fseek(lexer->fptr, (long)pos, SEEK_SET);
        print_parser_error(lexer->fptr, lexer->file_name, "Lexer error", "Identifiers cannot be larger than '255' characters long.");
        exit(5);
    }

    buf[i] = '\0';

    char* tmp = realloc(buf, i + 1);
    if(tmp == NULL) {
        free(buf);
        fprintf(stderr, "Couldn't allocate enough memory.\n");
        exit(100);
    }
    buf = tmp;

    if(c != EOF) {
        ungetc(c, lexer->fptr);
    }

    return buf;
}

void next_token(struct Lexer* const lexer) {
    start:
    skip_whitespace(lexer);

    long position = ftell(lexer->fptr);

    struct Token next;

    int c = getc(lexer->fptr);
    switch (c) {
    case EOF:
        next = new_token(TOK_EOF, position);
        break;

    case '#':
        // This is a comment. It should not be returned as a token as it is completely useless for a parser
        skip_comment(lexer);

        goto start;

    case '=':
        next = new_token(TOK_EQUALS, position);
        break;
    case ',':
        next = new_token(TOK_COMMA, position);
        break;
    case '_':
        next = new_token(TOK_UNDERSCORE, position);
        break;
    case '{':
        next = new_token(TOK_OPEN_CURLY, position);
        break;
    case '}':
        next = new_token(TOK_CLOSE_CURLY, position);
        break;

    case '-':
        skip_delimiter(lexer);

        next = new_token(TOK_DELIMITER, position);
        break;

    default:
        if(isalpha(c) || isdigit(c)) {
            next = new_token(TOK_IDENTIFIER, position);
            next.content = get_identifier(lexer, c, (size_t)position);

            break;
        }

        fseek(lexer->fptr, position, SEEK_SET);
        print_parser_error(lexer->fptr, lexer->file_name, "Lexer Error", "Cannot decipher this token.");
        exit(5);
    }

    lexer->curr_token = lexer->next_token;
    lexer->next_token = next;
}
