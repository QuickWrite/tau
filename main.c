#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "turingmachine.h"
#include "parser.h"
#include "cli.h"

enum Print_Iteration {
    PRINT_LAST = 0,
    PRINT_ALL = 1
};

struct Arguments {
    int view_width;
    int max_iter;
    int interactive;
    int help;
    int print_iterations;
    const char* print_iter;   /* "last", "all" or a number */
};

static struct Arguments arguments;

static struct CLIOption options[] = {
    {
        .short_name = 'h',
        .long_name = "help",
        .result = &arguments.help,
        .type = OPTION_TYPE_BOOLEAN,
        .description = "Prints this help message."
    },
    {
        .short_name = 'i',
        .long_name = "interactive",
        .result = &arguments.interactive,
        .type = OPTION_TYPE_BOOLEAN,
        .description = "Sets the Turing Machine into interactive mode",
        .constraints = "Prompts the user after every iteration"
    },
    {
        .short_name = 'w',
        .long_name = "view-width",
        .result = &arguments.view_width,
        .type = OPTION_TYPE_INT,
        .value_name = "w",
        .value_default = "9",
        .description = "Sets the amount of cells that are being printed.",
        .constraints = "Must be w >= 5"
    },
    {
        .short_name = 'm',
        .long_name = "max-iter",
        .result = &arguments.max_iter,
        .type = OPTION_TYPE_INT,
        .value_name = "i",
        .value_default = "5000",
        .description = "Sets the maximum amount of iterations the machine can do.",
        .constraints = "Must be i >= 1"
    },
    {
        .short_name = 'p',
        .long_name = "print-iter",
        .result = (void*)&arguments.print_iter,   /* see note below */
        .type = OPTION_TYPE_STRING,
        .value_name = "i",
        .value_default = "all",
        .description = "Sets the iterations in which the machine should be printed.",
        .constraints = "Must be 'last', 'all' or i > 0"
    },
    CLI_OPTION_END
};

// Copied from https://stackoverflow.com/a/12923949
typedef enum {
    STR2INT_SUCCESS,
    STR2INT_OVERFLOW,
    STR2INT_UNDERFLOW,
    STR2INT_INCONVERTIBLE
} str2int_errno;

str2int_errno str2int(int *out, const char *s, int base) {
    char *end;
    if (s[0] == '\0' || isspace(s[0]))
        return STR2INT_INCONVERTIBLE;
    errno = 0;
    long l = strtol(s, &end, base);
    if (l > INT_MAX || (errno == ERANGE && l == LONG_MAX))
        return STR2INT_OVERFLOW;
    if (l < INT_MIN || (errno == ERANGE && l == LONG_MIN))
        return STR2INT_UNDERFLOW;
    if (*end != '\0')
        return STR2INT_INCONVERTIBLE;
    *out = l;
    return STR2INT_SUCCESS;
}

void print_machine(const struct TuringMachine* const machine, const size_t view_width) {
    unsigned int whitespace_len = 0;

    const struct Tape* const tape = &machine->tape;

    const long top = view_width % 2 == 1 ? tape->cursor + (view_width / 2) + 1 : tape->cursor + (view_width / 2);

    printf("..., ");
    for (long i = tape->cursor - (view_width / 2); i < top; ++i) {
        printf(
            i == (long)tape->cursor ? "\033[31m%s\033[0m, " : "%s, ",
            tape->symbol_names[i < 0 || i >= (long)tape->size ? tape->def : tape->content[i]]
        );

        if (i <= (long)tape->cursor) {
            whitespace_len += strlen(tape->symbol_names[i < 0 ? tape->def : tape->content[i]]) + 2;
        }
    }

    whitespace_len += 2;

    printf(
        "...\n"
        "%*s^\n",
        whitespace_len, " "
    );

    if (machine->state != NULL) {
        printf("%*s\033[32m%s\033[0m\n", whitespace_len, " ", tape->symbol_names[machine->state->rules[tape->content[tape->cursor]].write_symbol]);
    }
}

enum Prompt_Result {
    PROMPT_NEXT,
    PROMPT_HALT
};

enum Prompt_Result prompt_user(const char* description, const char next, const char halt) {
    for (;;) {
        fprintf(stderr, "%s ", description);

        char c;
        scanf(" %c", &c);
        fprintf(stderr, "\n");

        if (c == next)
            return PROMPT_NEXT;

        if (c == halt)
            return PROMPT_HALT;

        fprintf(stderr, "Invalid command ('%c'). Try again.\n", c);
    }
}

static bool validate_arguments(struct Arguments* args) {
    if (args->view_width < 5) {
        fprintf(stderr, "\033[31mThe view cannot be smaller than 5.\033[0m\n");
        return false;
    }

    if (args->max_iter < 1) {
        fprintf(stderr, "\033[31mThe iterations cannot be less than 1.\033[0m\n");
        return false;
    }

    if (strcmp(args->print_iter, "last") == 0) {
        args->print_iterations = PRINT_LAST;
        return true;
    }

    if (strcmp(args->print_iter, "all") == 0) {
        args->print_iterations = PRINT_ALL;
        return true;
    }

    int parsed;
    if (str2int(&parsed, args->print_iter, 10) != STR2INT_SUCCESS || parsed <= 0) {
        fprintf(stderr, "\033[31mThe value of --print-iter has to be either 'last', 'all' or a number > 0.\033[0m\n");
        return false;
    }

    args->print_iterations = parsed;
    return true;
}

static void print_heading(const char* const text) {
    printf("\033[1;4m%s\033[0m\n\n", text);
}

int main(const int argc, const char** const argv) {
    const struct CLIContext context = {
        .options = options,
    };

    const char** positional = NULL;
    int positional_count = 0;

    struct CLIParseError error = cli_parse(context, &positional, &positional_count, argc, argv);
    if (error.type != CLI_ERROR_NONE) {
        cli_print_error(stderr, error);
        fputc('\n', stderr);
        free(positional);
        return 10;
    }

    if (arguments.help) {
        print_heading("TAU Help");
        printf(
            "An esoteric Turing machine programming language.\n\n"
            "\033[3;4mGeneral command syntax:\033[0m\n"
            "  ./tau <filename> [flags]\n\n"
            "\033[3;4mFlags:\033[0m\n"
        );
        cli_print_help(stdout, context);
        free(positional);
        return EXIT_SUCCESS;
    }

    if (positional_count != 1) {
        fprintf(stderr, "A single file path has to be provided: `%s <path> [flags]`\n", argv[0]);
        free(positional);
        return 1;
    }

    if (!validate_arguments(&arguments)) {
        free(positional);
        return 10;
    }

    struct TuringMachine* machine = parse(positional[0]);
    free(positional);

    const size_t view_width = (size_t)arguments.view_width;

    print_heading("Execution sequence:");

    for (size_t count = 0; machine->state != NULL; ++count, next_state(machine)) {
        switch (arguments.print_iterations) {
        case PRINT_LAST:
            break;

        default:
            assert(arguments.print_iterations > 0);

            if (count % (size_t)arguments.print_iterations == 0) {
                printf("State: %s\n", machine->state->name);
                print_machine(machine, view_width);
                printf("\n");
            }
        }

        if (count >= (size_t)arguments.max_iter) {
            fprintf(stderr, "\033[31mError: Maximum iterations reached: %d.\033[0m ", arguments.max_iter);

            if (!arguments.interactive) {
                fprintf(stderr, "\033[31mStopping.\033[0m\n");
                return 2;
            }

            enum Prompt_Result prompt = prompt_user("(c)ontinue + reset counter, (h)alt:", 'c', 'h');
            switch (prompt) {
            case PROMPT_NEXT:
                count = 0;
                continue;
            case PROMPT_HALT:
                return 0;
            default:
                assert(false && "UNREACHABLE");
            }
        }

        if (arguments.interactive && arguments.print_iterations > 0
            && count % (size_t)arguments.print_iterations == 0) {
            enum Prompt_Result prompt = prompt_user("(n)ext, (h)alt:", 'n', 'h');

            switch (prompt) {
            case PROMPT_NEXT:
                break;
            case PROMPT_HALT:
                return 0;
            default:
                assert(false && "UNREACHABLE");
            }
        }
    }

    printf("State: HALT\n");
    print_machine(machine, view_width);

    return EXIT_SUCCESS;
}
