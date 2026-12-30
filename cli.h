#ifndef CLI_H
#define CLI_H

#include <stdio.h>

#define CLI_OPTION_END {0}
#define CLI_ARGUMENT_END {0}

enum CLIOptionType {
    OPTION_TYPE_BOOLEAN,
    OPTION_TYPE_INT,
    OPTION_TYPE_STRING
};

enum CLIOptionFlag {
    OPTION_FLAG_HIDDEN = 1 << 2
};

struct CLIOption {
    // The short name the option can assume. E.g. 'a' for -a
    char short_name;

    // The long name the option can assume. E.g. "option" for --option
    char* long_name;

    // The variable the result should be stored into
    void* result;

    // The data type the result of the option should have
    enum CLIOptionType type;

    // The flags the argument should assume
    int flags;

    // The name the value should have
    char* value_name;

    // The default value the option should assume if none are given
    char* value_default;

    // The description that the option should have
    char* description;

    // A description of the constraints of the option (e.g. "Must be >=5")
    char* constraints;
};

struct CLIArgument {
    // The name for the user for this argument
    char* name;

    // The location where to put the argument
    char** result;
};

struct CLIContext {
    struct CLIOption* options;
};

enum CLIParseErrorType {
    CLI_ERROR_NONE,
    CLI_ERROR_INVALID_OPTION_NAME,
    CLI_ERROR_MISSING_OPTION_VALUE,
    CLI_ERROR_INVALID_OPTION_VALUE
};

struct CLIParseError {
    enum CLIParseErrorType type;
    const char* data;
};

struct CLIParseError cli_parse(
    const struct CLIContext context,
    const char*** const arguments,
    int* const arguments_count,
    const int argc,
    const char*const * const argv
);

void cli_print_error(FILE* stream, const struct CLIParseError error);

void cli_print_help(FILE* stream, const struct CLIContext context);

#endif // CLI_H
