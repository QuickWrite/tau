#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "turingmachine.h"
#include "parser.h"

enum Print_Iteration {
    PRINT_LAST = 0,
    PRINT_ALL = 1
};

struct Print {
    int iterations;
};

struct Arguments {
    size_t view_width;
    size_t max_iter;
    bool interactive;
    struct Print print;
};

void print_machine(const struct TuringMachine* const machine, const size_t view_width){
    unsigned int whitespace_len = 0;

    const struct Tape* const tape = &machine->tape;

    const long top = view_width % 2 == 1 ? tape->cursor + (view_width / 2) + 1 : tape->cursor + (view_width / 2);

    printf("..., ");
    for(long i = tape->cursor - (view_width / 2); i < top; ++i) {
        printf(
            i == (long)tape->cursor ? "\033[31m%s\033[0m, " : "%s, ", 
            tape->symbol_names[i < 0 || i >= (long)tape->size ? tape->def : tape->content[i]]
        );

        if(i <= (long)tape->cursor) {
            whitespace_len += strlen(tape->symbol_names[i < 0 ? tape->def : tape->content[i]]) + 2;
        }
    }

    whitespace_len += 2;

    printf(
        "...\n"
        "%*s^\n",
        whitespace_len, " "
    );

    if(machine->state != NULL) {
        printf("%*s\033[32m%s\033[0m\n", whitespace_len, " ", tape->symbol_names[machine->state->rules[tape->content[tape->cursor]].write_symbol]);
    }
}

enum Prompt_Result {
    PROMPT_NEXT,
    PROMPT_HALT
};

enum Prompt_Result prompt_user(const char* description, const char next, const char halt) {
    for(;;) {
        fprintf(stderr, "%s ", description);

        char c;
        scanf(" %c", &c);
        fprintf(stderr, "\n");

        if(c == next) {
            return PROMPT_NEXT;
        }

        if(c == halt) {
            return PROMPT_HALT;
        }

        fprintf(stderr, "Invalid command ('%c'). Try again.\n", c);
    }
}

// Copied from https://stackoverflow.com/a/12923949
typedef enum {
    STR2INT_SUCCESS,
    STR2INT_OVERFLOW,
    STR2INT_UNDERFLOW,
    STR2INT_INCONVERTIBLE
} str2int_errno;

/* Convert string s to int out.
 *
 * @param[out] out The converted int. Cannot be NULL.
 *
 * @param[in] s Input string to be converted.
 *
 *     The format is the same as strtol,
 *     except that the following are inconvertible:
 *
 *     - empty string
 *     - leading whitespace
 *     - any trailing characters that are not part of the number
 *
 *     Cannot be NULL.
 *
 * @param[in] base Base to interpret string in. Same range as strtol (2 to 36).
 *
 * @return Indicates if the operation succeeded, or why it failed.
 */
str2int_errno str2int(int *out, const char *s, int base) {
    char *end;
    if (s[0] == '\0' || isspace(s[0]))
        return STR2INT_INCONVERTIBLE;
    errno = 0;
    long l = strtol(s, &end, base);
    /* Both checks are needed because INT_MAX == LONG_MAX is possible. */
    if (l > INT_MAX || (errno == ERANGE && l == LONG_MAX))
        return STR2INT_OVERFLOW;
    if (l < INT_MIN || (errno == ERANGE && l == LONG_MIN))
        return STR2INT_UNDERFLOW;
    if (*end != '\0')
        return STR2INT_INCONVERTIBLE;
    *out = l;
    return STR2INT_SUCCESS;
}

void print_help(void) {
    printf(
        "\033[1;4mTAU Help\033[0m\n\n"
        "\033[3;4mGeneral command syntax:\033[0m\n"
        "  ./tau <filename> [flags]\n\n"
        "\033[3;4mFlags:\033[0m\n"
        "  --help           Prints this help message.\n"
        "  --interactive    Sets the Turing Machine into interactive mode which prompts the\n"
        "                   user after every iteration.\n\n"
        "  --view-width <w> Sets the amount of cells that are being printed.\n"
        "                   Can be set to w >= 5.\n"
        "                   \033[2m(default: 9)\033[0m\n"
        "  --max-iter   <i> Sets the maximum amount of iterations the Turing Machine can do.\n"
        "                   Can be set to i >= 1.\n"
        "                   \033[2m(default: 5000)\033[0m\n"
        "  --print-iter <i> Sets the iterations in which the turing machine should be printed.\n"
        "                   Can be set to i = 'last', 'all' or i > 0.\n"
        "                   \033[2m(default: all)\033[0m\n"
    );
}

bool check_long(struct Arguments* arguments, const int argc, const char** const argv) {
    if(argc == 0) {
        // error
        return false;
    }

    const char* name = &argv[0][2];

    if(strcmp(name, "help") == 0) {
        print_help();
        exit(EXIT_SUCCESS);
    }

    if(strcmp(name, "interactive") == 0) {
        arguments->interactive = true;
        return true;
    }

    if(argc < 2) {
        fprintf(stderr, "\033[31mIf a flag is being used that contains data, the data should be provided.\033[0m\n");
        return false;
    }

    const char* value = argv[1];

    if(strcmp(name, "print-iter") == 0) {
        if(strcmp(value, "last") == 0) {
            arguments->print.iterations = PRINT_LAST;
            return true;
        }

        if(strcmp(value, "all") == 0) {
            arguments->print.iterations = PRINT_ALL;
            return true;
        }

        int second;
        if(str2int(&second, value, 10) != STR2INT_SUCCESS || second <= 0) {
            fprintf(stderr, "\033[31mThe value of --print-iter has to be either 'last', 'all' or a number > 0.\033[0m\n");
            return false;
        }

        arguments->print.iterations = second;
        return true;
    }

    int second;
    if(str2int(&second, value, 10) != STR2INT_SUCCESS) {
        fprintf(stderr, "\033[31mThe content of the flag has to be a number.\033[0m\n");
        return false;
    }

    if(strcmp(name, "view-width") == 0) {
        if(second < 5) {
            fprintf(stderr, "\033[31mThe view cannot be smaller than 5.\033[0m\n");
            return false;
        }
        arguments->view_width = second;

        return true;
    }

    if(strcmp(name, "max-iter") == 0) {
        if(second < 1) {
            fprintf(stderr, "\033[31mThe iterations cannot be less than 1.\033[0m\n");
            return false;
        }

        arguments->max_iter = second;
        return true;
    }

    fprintf(stderr, "\033[31mUnknown flag: \033[32m'%s'\033[31m.\033[0m\n", argv[0]);
    return false;
}

bool parse_arguments(struct Arguments* arguments, const int argc, const char** const argv) {
    // This function currently only supports value flags
    // and not boolean flags. This could be added later on.
    for(int i = 2; i < argc; ++i) {
        if(argv[i][0] == '-') {
            // Check if long
            if(argv[i][1] == '-') {
                if(!check_long(arguments, argc - i, &argv[i])) {
                    // Error handling
                    return false;
                }
                ++i;
                continue;
            }

            fprintf(stderr, "\033[31mCurrently short flags are not supported.\033[0m\n");
            return false;
        } else {
            fprintf(stderr, "\033[31mUnknown element %s, maybe try removing it.\033[0m\n", argv[i]);
            return false;
        }
    }

    return true;
}

int main(const int argc, const char** const argv) {
    if(argc < 2) {
        fprintf(stderr, "A file path has to be provided: `%s <path>`\n", argv[0]);
        return 1;
    }

    struct Arguments arguments = {
        .view_width = 9,
        .max_iter = 5000,
        .interactive = false,
        .print = {
            .iterations = 1
        }
    };

    if(strcmp(argv[1], "--help") == 0) {
        print_help();
        return EXIT_SUCCESS;
    }

    if(argc > 2 && !parse_arguments(&arguments, argc, argv)) {
        fprintf(stderr, "Something went wrong: Aborting.\n");
        return 10;
    }
    
    struct TuringMachine* machine = parse(argv[1]);

    printf("\033[1;4mExecution sequence:\033[0m\n\n");

    for(size_t count = 0; machine->state != NULL; ++count, next_state(machine)) {
        switch (arguments.print.iterations) {
        case PRINT_LAST:
            break;

        default:
            assert(arguments.print.iterations > 0);

            if(count % arguments.print.iterations == 0) {
                printf("State: %s\n", machine->state->name);
                print_machine(machine, arguments.view_width);
                printf("\n");
            }
        }

        if(count >= arguments.max_iter) {
            fprintf(stderr, "\033[31mError: Maximum iterations reached: %zu.\033[0m ", arguments.max_iter);

            if(!arguments.interactive) {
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

        if (arguments.interactive && arguments.print.iterations > 0 && count % arguments.print.iterations == 0) {
            enum Prompt_Result prompt = prompt_user("(n)ext, (h)alt:", 'n', 'h');

            switch (prompt) {
            case PROMPT_NEXT:
                break; // Do nothing and continue
            case PROMPT_HALT:
                return 0;
            default:
                assert(false && "UNREACHABLE");
            }
        }
    }

    printf("State: HALT\n");
    print_machine(machine, arguments.view_width);

    return EXIT_SUCCESS;
}
