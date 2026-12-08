#ifndef MEOW_PARSER_H
#define MEOW_PARSER_H

#include "ast.h"
#include "types.h"

NodeList *parse_source(const char *source, char *error, u32 error_size,
                       int *error_line, int *need_more);

#endif
