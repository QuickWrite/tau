#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"

#define FLAG_INDENT 2

#define ARGUMENT_LIST_INIT_CAP 8
#define argument_list_append(type, list, item)                                                                       \
    do {                                                                                                             \
        if ((list)->count >= (list)->capacity) {                                                                     \
            const unsigned int new_capacity = (list)->capacity == 0 ? ARGUMENT_LIST_INIT_CAP : (list)->capacity * 2; \
            type* new_items = (type*)realloc((list)->items, new_capacity*sizeof(*(list)->items));            \
            if (new_items == NULL) {                                                                                 \
                fprintf(stderr, "Out of memory error: Could not allocate more memory.\n");                           \
                exit(100);                                                                                           \
            }                                                                                                        \
            (list)->items = new_items;                                                                               \
            (list)->capacity = new_capacity;                                                                             \
        }                                                                                                            \
        (list)->items[(list)->count++] = (item);                                                                     \
    } while(0)

struct ArgumentList {
    const char** items;
    unsigned int count;
    unsigned int capacity;
};

static const struct CLIOption* find_short_option(const struct CLIOption* options, const char name) {
    for (
        const struct CLIOption* opt = options;
        opt->short_name != 0 || opt->long_name != NULL;
        opt++
    ) {
        if (opt->short_name == name)
            return opt;
    }

    return NULL;
}

static const struct CLIOption* find_long_option(
    const struct CLIOption* options,
    const char* name,
    const size_t name_len
) {
    for (
        const struct CLIOption* opt = options;
        opt->short_name != 0 || opt->long_name != NULL;
        opt++
    ) {
        if (
            opt->long_name != NULL &&
            strlen(opt->long_name) == name_len &&
            strncmp(opt->long_name, name, name_len) == 0
        )
            return opt;
    }

    return NULL;
}

static int store_option_value(const struct CLIOption* opt, const char* value) {
    if (opt->result == NULL)
        return 1;

    switch (opt->type) {
    case OPTION_TYPE_BOOLEAN:
        if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
            *(int*)opt->result = 1;
            return 1;
        }

        if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
            *(int*)opt->result = 0;
            return 1;
        }

        return 0;

    case OPTION_TYPE_INT: {
        char* end = NULL;
        errno = 0;

        const long parsed = strtol(value, &end, 10);
        if (errno != 0 || end == value || *end != '\0')
            return 0;

        *(int*)opt->result = (int)parsed;

        return 1;
    }

    case OPTION_TYPE_STRING:
        *(char**)opt->result = (char*)value;

        return 1;
    }

    return 0;
}

/* Zeroes every result and applies value_default, so unset options always have a
   defined value even when parsing later fails. */
static void apply_defaults(const struct CLIOption* options) {
    for (
        const struct CLIOption* opt = options;
        opt->short_name != 0 || opt->long_name != NULL;
        opt++
    ) {
        if (opt->result == NULL)
            continue;

        if (opt->value_default != NULL) {
            if (!store_option_value(opt, opt->value_default)) {
                fprintf(stderr, "Invalid default value \"%s\" for option --%s\n",
                        opt->value_default,
                        opt->long_name != NULL ? opt->long_name : "");

                exit(121);
            }

            continue;
        }

        switch (opt->type) {
        case OPTION_TYPE_BOOLEAN: *(int*)opt->result = 0;    break;
        case OPTION_TYPE_INT:     *(int*)opt->result = 0;    break;
        case OPTION_TYPE_STRING:  *(char**)opt->result = NULL; break;
        }
    }
}

struct CLIParseError cli_parse(
    const struct CLIContext context,
    const char*** const arguments,
    int* const arguments_count,
    const int argc,
    const char* const * const argv
) {
    struct ArgumentList argument_list = {0};
    struct CLIParseError error = { .type = CLI_ERROR_NONE, .data = NULL };

    apply_defaults(context.options);

    int argp = 1;
    for (; argp < argc; ++argp) {
        const char* arg = argv[argp];

        if (arg[0] != '-' || arg[1] == '\0') {
            argument_list_append(const char*, &argument_list, arg);
            continue;
        }

        if (arg[1] == '-') {
            if (arg[2] == '\0') { // "--" ends option parsing
                ++argp;
                break;
            }

            /* --name or --name=value */
            const char* name = arg + 2;
            const char* eq = strchr(name, '=');
            const size_t name_len = eq != NULL ? (size_t)(eq - name) : strlen(name);

            const struct CLIOption* opt = find_long_option(context.options, name, name_len);
            if (opt == NULL) {
                error = (struct CLIParseError){ CLI_ERROR_INVALID_OPTION_NAME, arg };
                goto fail;
            }

            const char* value = eq != NULL ? eq + 1 : NULL;

            if (opt->type == OPTION_TYPE_BOOLEAN) {
                if (value == NULL)
                    value = "true";
            } else if (value == NULL) {
                if (argp + 1 >= argc) {
                    error = (struct CLIParseError){ CLI_ERROR_MISSING_OPTION_VALUE, arg };
                    goto fail;
                }
                value = argv[++argp];
            }

            if (!store_option_value(opt, value)) {
                error = (struct CLIParseError){ CLI_ERROR_INVALID_OPTION_VALUE, value };
                goto fail;
            }
            continue;
        }

        /* Short options, possibly clustered: -a, -abc, -ofile, -o file */
        for (const char* p = arg + 1; *p != '\0'; ) {
            const char c = *p++;
            const struct CLIOption* opt = find_short_option(context.options, c);
            if (opt == NULL) {
                error = (struct CLIParseError){ CLI_ERROR_INVALID_OPTION_NAME, arg };
                goto fail;
            }

            const char* value = NULL;
            if (opt->type == OPTION_TYPE_BOOLEAN) {
                value = "true";
            } else if (*p != '\0') {
                value = p;                 /* rest of the cluster is the value */
                p += strlen(p);
            } else if (argp + 1 < argc) {
                value = argv[++argp];
            } else {
                error = (struct CLIParseError){ CLI_ERROR_MISSING_OPTION_VALUE, arg };
                goto fail;
            }

            if (!store_option_value(opt, value)) {
                error = (struct CLIParseError){ CLI_ERROR_INVALID_OPTION_VALUE, value };
                goto fail;
            }
        }
    }

    // everything after "--", plus the remaining argv on normal exit.
    for (; argp < argc; ++argp)
        argument_list_append(const char*, &argument_list, argv[argp]);

    *arguments = argument_list.items;
    *arguments_count = (int)argument_list.count;
    return error;

fail:
    free(argument_list.items);
    return error;
}

void cli_print_error(FILE* stream, struct CLIParseError error) {
    switch (error.type) {
    case CLI_ERROR_NONE:
        fprintf(stream, "There was no error even though the cli_print_error() function was called\n");
        break;
    case CLI_ERROR_INVALID_OPTION_NAME:
        fprintf(stream, "The option %s could not be found\n", error.data);
        break;
    case CLI_ERROR_MISSING_OPTION_VALUE:
        fprintf(stream, "The option %s requires a value\n", error.data);
        break;
    case CLI_ERROR_INVALID_OPTION_VALUE:
        fprintf(stream, "The value %s is not valid for this option\n", error.data);
        break;
    default:
        assert(0 && "UNREACHABLE");
        exit(120);
    }
}

struct ColumnWidths { unsigned int name; unsigned int value; };

struct ColumnWidths calculate_column_widths(const struct CLIOption* const options) { unsigned int name_width = 0; unsigned int value_width = 0;
    const struct CLIOption* opts = options;

    while (opts->short_name != 0 || opts->long_name != NULL) {
        unsigned int name_len = (opts->short_name != 0) * 2
                                + ((opts->long_name != NULL) ? strlen(opts->long_name) + 2 : 0)
                                + (opts->short_name != 0 && opts->long_name != NULL) * 2;

        if (name_width < name_len) {
            name_width = name_len;
        }

        unsigned int value_len = opts->type == OPTION_TYPE_BOOLEAN ? 0
                                    : (opts->value_name != NULL ? strlen(opts->value_name) + 2 : 3);

        if (value_width < value_len) {
            value_width = value_len;
        }

        opts++;
    }

    return (struct ColumnWidths){ name_width, value_width };
}

static void print_spaces(FILE *stream, const int count) {
    if (count > 0)
        fprintf(stream, "%*s", count, "");
}

void cli_print_help(FILE *stream, const struct CLIContext context) {
    struct ColumnWidths w = calculate_column_widths(context.options);
    unsigned int desc_col = w.name + 2 + w.value + 2; /* where descriptions start */

    for (
        const struct CLIOption *opt = context.options;
        opt->short_name != 0 || opt->long_name != NULL;
        opt++
    ) {
        if (opt->flags & OPTION_FLAG_HIDDEN)
            continue;

        print_spaces(stream, FLAG_INDENT);

        int name_printed = 0;
        if (opt->short_name != 0 && opt->long_name != NULL)
            name_printed = fprintf(stream, "-%c, --%s", opt->short_name, opt->long_name);
        else if (opt->short_name != 0)
            name_printed = fprintf(stream, "-%c", opt->short_name);
        else
            name_printed = fprintf(stream, "--%s", opt->long_name);

        print_spaces(stream, (int)w.name - name_printed);
        fputs("  ", stream);

        int value_printed = 0;
        if (opt->type != OPTION_TYPE_BOOLEAN)
            value_printed = fprintf(stream, "<%s>", opt->value_name != NULL ? opt->value_name : "");

        print_spaces(stream, (int)w.value - value_printed);
        fputs("  ", stream);

        if (opt->description != NULL)
            fputs(opt->description, stream);
        fputc('\n', stream);

        if (opt->constraints != NULL) {
            print_spaces(stream, FLAG_INDENT);
            fprintf(stream, "%*s%s\n", (int)desc_col, "", opt->constraints);
        }
        if (opt->value_default != NULL) {
            print_spaces(stream, FLAG_INDENT);
            fprintf(stream, "%*s\033[2m(default: %s)\033[0m\n", (int)desc_col, "", opt->value_default);
        }
    }
}
