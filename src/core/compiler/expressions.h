#ifndef guin_EXPRESSIONS_h
#define guin_EXPRESSIONS_h

#include <stdbool.h>
#include "ast.h"

typedef struct guin_ExpressionAST guin_ExpressionAST;
typedef struct guin_ParseState guin_ParseState;

// Must start at the token where the expression should start, if it fails there, it wont move the position
// If it is returned as incomplete, it means it was able to chain for a bit but was broken, if that is
// the case, expect the Parse position to be a token ahead of the broken chain
guin_ExpressionAST* guin_eval_expression_parser(guin_ParseState* pState, const bool in_global_scope);
// it will move the parser forward by at least one, usually ending
// on a field access dot (.) when it cant chain further
// ONLY call it when on the identifier
guin_String* guin_expression_get_Namespace_string(guin_ParseState* pState);

#endif
