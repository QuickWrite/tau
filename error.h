#ifndef ERROR_H
#define ERROR_H

#include <stdio.h>

void print_parser_error(FILE* fptr, const char* file_name, const char* error_type, const char* const error_message);

#endif // ERROR_H
