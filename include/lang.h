#ifndef MEOW_LANG_H
#define MEOW_LANG_H

#include "types.h"

typedef enum {
    LANG_OK,
    LANG_NEED_MORE,
    LANG_PARSE_ERROR,
    LANG_RUNTIME_ERROR
} LangResult;

void lang_init(void);
LangResult lang_run(const char *source, const char *origin);
const char *lang_error(void);
int lang_error_line(void);
int lang_is_block_start(const char *line);

#endif
