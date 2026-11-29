#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#include "core/ver.h"

static inline bool Advance_CLI(int* i, const char** argv, const int argc) 
{
	if (*i == argc-1) return false;
	int ii = *i + 1;
	while (argv[ii][0] == '-' && ii < argc-1) ++ii;
	int old = *i;
	*i = ii;
	return old != ii && argv[ii][0] != '-';
}

// only used inside int main(...)
#define Advance() Advance_CLI(&i, argv, argc)

int main(const int argc, const char** argv, const char** envp)
{
    if (argc == 1) {
		printf("%s\n *v%d.%d.%d - Apache v2.0 licensed\n\nUsage: %s <command> <options>\nFor more info, visit https://guinealang.org/ or use `-h`.\n", guin_banner_text, guin_MAJOR_VER, guin_MINOR_VER, guin_BUGFIX_VER, argv[0]);
        return 0;
    }

    return 0;
}
