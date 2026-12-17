#ifndef guin_DECLARATIONS_c
#define guin_DECLARATIONS_c

#include "../include/declarations.h"
#include "core/compiler/lexer.h"
#include <stdlib.h>

const size_t MAX_NAMESPACE_DEPTH = 10;
const size_t MAX_SCOPE_DEPTH = 300;

guin_number32 guin__NaN__(void)
{
    union {
        guin_uint32 i;
        guin_number32 n;
    } u;

    u.i = 0x7FF80000;
    return u.n;
}

void* guin_malloc(size_t size)
	{ return malloc(size); }
void* guin_remalloc(void* ptr, size_t size)
	{ return realloc(ptr, size); }
void  guin_mfree(void* ptr)
	{ free(ptr); }

const char* const guin_banner_text =
"  ____       _\n"
" / ___|_   _(_)_ __   ___  __ _\n"
"| |  _| | | | | '_ \\ / _ \\/ _` |\n"
"| |_| | |_| | | | | |  __/ (_| |\n"
" \\____|\\__,_|_|_| |_|\\___|\\__,_|";

#endif
