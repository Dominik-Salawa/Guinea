#ifndef guin_PARSER_c
#define guin_PARSER_c

#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "../errors.h"
#include "../../etc/stdlib/stdio.h"
#include "../../etc/strings.h"
#include "../../etc/log.h"
#include "lexer.h"
#include "parser.h"
#include "parse-state.h"
#include "ast.h"
#include "expressions.h"

struct guin_ExpressionPrecedenceStruct {
    guin_ubyte rank;
    guin_ExpressionNodeType type;
};

// 0 == (literal value like int or string)
static struct guin_ExpressionPrecedenceStruct exprNodeOps[] = {
    { .rank=1,.type=guin_EXPRNODE_ASSIGN  },
    
	{ .rank=2,.type=guin_EXPRNODE_AND     },

    { .rank=3,.type=guin_EXPRNODE_OR      },
    
    { .rank=4,.type=guin_EXPRNODE_EQU     },
    { .rank=4,.type=guin_EXPRNODE_NOT_EQU },
    { .rank=4,.type=guin_EXPRNODE_GT      },
    { .rank=4,.type=guin_EXPRNODE_LT      },
    { .rank=4,.type=guin_EXPRNODE_GT_EQU  },
    { .rank=4,.type=guin_EXPRNODE_LT_EQU  },

    { .rank=5,.type=guin_EXPRNODE_ADD     },
    { .rank=5,.type=guin_EXPRNODE_SUB     },

    { .rank=6,.type=guin_EXPRNODE_MUL     },
    { .rank=6,.type=guin_EXPRNODE_DIV     },
    { .rank=6,.type=guin_EXPRNODE_MOD     },

    { .rank=7,.type=guin_EXPRNODE_POW     },

};

guin_ExpressionNodeType guin_LexTokenEnum_to_ValidExpressionNodeType_Operation(guin_LexTokenEnum x)
{
    switch (x)
    {
        case guin_TK_Number_val:     return guin_EXPRNODE_NUMBER;
        case guin_TK_Int_val:        return guin_EXPRNODE_INT;
        case guin_TK_String_val:     return guin_EXPRNODE_STRING;
        case guin_TK_Char_val:       return guin_EXPRNODE_CHAR;
        case guin_TK_Bool_val:       return guin_EXPRNODE_BOOL;

        case guin_TK_ADD:            return guin_EXPRNODE_ADD;
        case guin_TK_SUB:            return guin_EXPRNODE_SUB;
        case guin_TK_MUL:            return guin_EXPRNODE_MUL;
        case guin_TK_DIV:            return guin_EXPRNODE_DIV;
        case guin_TK_MOD:            return guin_EXPRNODE_MOD;
        case guin_TK_POW:            return guin_EXPRNODE_POW;

        case guin_TK_and:            return guin_EXPRNODE_AND;
        case guin_TK_or:             return guin_EXPRNODE_OR;

        case guin_TK_GT:             return guin_EXPRNODE_GT;
        case guin_TK_LT:             return guin_EXPRNODE_LT;
        case guin_TK_GT_EQU:         return guin_EXPRNODE_GT_EQU;
        case guin_TK_LT_EQU:         return guin_EXPRNODE_LT_EQU;
        case guin_TK_EQU:            return guin_EXPRNODE_EQU;
        case guin_TK_NOT_EQU:        return guin_EXPRNODE_NOT_EQU;
		case guin_TK_ASSIGN:		 return guin_EXPRNODE_ASSIGN;
		default: return guin_EXPRNODE_UNINIT;
    }
}

// 0 == (literal value like int or string)
guin_ubyte guin_get_Precedence_level(guin_ExpressionNodeType type)
{
    for (size_t i = 0; i < sizeof(exprNodeOps)/sizeof(struct guin_ExpressionPrecedenceStruct); i++)
        if (exprNodeOps[i].type == type) return exprNodeOps[i].rank;
    return 0;
}








guin_AST* 
guin_eval_variable_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	guin_LexTokenEnum mutability = pState->current.type;
	if (mutability != guin_TK_var && mutability != guin_TK_const) {
		pState->errmsg = "Expected a valid mutability!";
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
		if (x) x->fail = true; else pState->err.out_of_mem = true;
		return x;
	}

	guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_DECLARATION);
	if (!x) goto out_of_mem_parser;

	x->declarationAST.info.mutable = mutability == guin_TK_var;

	x->declarationAST.info.type = guin_malloc(sizeof(guin_ASTType));
	if (!x->declarationAST.info.type) goto out_of_mem_parser;

	guin_advance_parser_MEM_SAFE(pState);

	// getting the Type
	guin_STATUS s = guin_get_parser_type(pState, x->declarationAST.info.type);
	if (s == guin_MEM_FAIL) goto out_of_mem_parser;		
	if (s == guin_FAIL) {
		if (!pState->errmsg) pState->errmsg = "Failed to get datatype of declaration!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}

	guin_advance_parser_MEM_SAFE(pState);
	if (pState->current.type != guin_TK_Identifier) {
		pState->errmsg = "Expected an identifier!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}
	x->declarationAST.info.identifier = guin_copystring_as_ptr(&pState->current.string);
	if (!x->declarationAST.info.identifier) goto out_of_mem_parser;

	if (in_global_scope) {
		guin_String* namespace = guin_get_current_Namespace_as_String_ptr(pState);
		if (!namespace) goto out_of_mem_parser;
		
		if (namespace->length != 0) {
			if (!guin_stringaddchar(namespace, ':')) goto out_of_mem_parser;
			if (!guin_stringconcat(namespace, x->declarationAST.info.identifier)) goto out_of_mem_parser;

			guin_clearstring_ptr(&x->declarationAST.info.identifier);
			x->declarationAST.info.identifier = namespace;
		} else 
			guin_clearstring_ptr(&namespace);
	}

	if (guin_get_var_info(pState, x->declarationAST.info.identifier->content)) {
		pState->errmsg = "Identifier already exists!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}

	guin_advance_parser_MEM_SAFE(pState);

	if (pState->current.type != guin_TK_ASSIGN) {
		pState->errmsg = "Expected `=`!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}

	guin_VariableInfoAST* vd;
	s = guin_add_ParseScopeNode_variable(pState, &vd, x->declarationAST.info.identifier, x->declarationAST.info.type, mutability == guin_TK_var);
	
	if (s == guin_MEM_FAIL) goto out_of_mem_parser;
	if (s == guin_FAIL) {
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}
	x->declarationAST.slot = vd->slot;
	guin_advance_parser_MEM_SAFE(pState);

	x->declarationAST.expression = guin_eval_expression_parser(pState, in_global_scope);
	if (!x->declarationAST.expression) goto out_of_mem_parser;

	if (x->declarationAST.expression->fail) {
		if (!pState->errmsg) pState->errmsg = "Expression failed!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}
	if (x->declarationAST.expression->empty) {
		pState->errmsg = "Expected an expression, got none!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}
	if (x->declarationAST.expression->incomplete) {
		pState->errmsg = "Expected a completed expression!";
		guin_destroy_AST(x);
		x->fail = true;
		return x;
	}

	return x;

out_of_mem_parser:
	pState->err.out_of_mem = true;
	guin_destroy_AST_ptr(&x);
	return NULL;
}



guin_AST* 
guin_eval_namespace_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	guin_advance_parser_MEM_SAFE(pState);

	if (guin_pState_current.type != guin_TK_Identifier) {
		pState->errmsg = "Expected an identifier!";
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
		if (x) x->fail = true; else pState->err.out_of_mem = true;
		return x;
	}

	if (!guin_push_Namespace(pState, guin_pState_current.string.content)) {
		if (pState->err.namespacing_depth) {
			pState->errmsg = "Namespacing depth exceeded!";
			guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
			if (x) x->fail = true; else pState->err.out_of_mem = true;
			return x;
		}
		pState->err.out_of_mem = true;
		return NULL;
	}

	guin_advance_parser_MEM_SAFE(pState);

	if (guin_pState_current.type != guin_TK_CURLY_L) {
		pState->errmsg = "Expected a `{`!";
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
		if (x) x->fail = true; else pState->err.out_of_mem = true;
		return x;
	}

	{
		// namespacing are compile-time only things, no need
		// to produce an actual valid AST Node
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_IGNORE);
		if (!x) pState->err.out_of_mem = true;
		return x;
	}

out_of_mem_parser:
	pState->err.out_of_mem = true;
	return NULL;
}




guin_AST* 
guin_eval_end_of_scope_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!guin_IS_ROOT_NAMESPACE(pState->namespacing.current)) {
		guin_pop_Namespace(pState);
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_IGNORE);
		if (!x) pState->err.out_of_mem = true;
		return x;
	}
	else {
		pState->errmsg = "Unknown end of scope/namespace encountered!";
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
		if (x) x->fail = true; else pState->err.out_of_mem = true;
		return x;
	}
}

guin_AST* 
guin_eval_eof_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!in_global_scope || !guin_IS_ROOT_NAMESPACE(pState->namespacing.current)) {
		if (in_global_scope) {
			pState->errmsg = "Reached EOF while in an unterminated namespace!";
		} else {
			pState->errmsg = "Reached EOF while in an unterminated scope!";
		}
		guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
		if (x) x->fail = true; else pState->err.out_of_mem = true;
		return x;
	}

	guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_END);
	if (!x) pState->err.out_of_mem = true;
	return x;
}



guin_AST*
guin_eval_import_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_IMPORT);
	if (!x) return NULL;

	guin_advance_parser_MEM_SAFE(pState);
	
	if (pState->current.type != guin_TK_Identifier) {
		pState->errmsg = "Expected an identifier!";
		guin_destroy_AST_ptr(&x);
	}

	x->importAST.file_to_import = guin_init_String();
	if (!x->importAST.file_to_import.content) goto out_of_mem_parser;

	while (true) {
		if (!guin_stringconcat(&x->importAST.file_to_import, &pState->current.string)) 
			goto out_of_mem_parser;

		if (pState->ahead.type != guin_TK_DIV)
			break;

		guin_advance_parser_MEM_SAFE(pState);

		if (pState->ahead.type != guin_TK_Identifier) {
			pState->errmsg = "Expected an identifer!";
			guin_destroy_AST(x);
			x->fail = true;
			return x;
		}

		guin_advance_parser_MEM_SAFE(pState);

		if (!guin_stringaddchar(&x->importAST.file_to_import, '/'))
			goto out_of_mem_parser;
	}

	x->importAST.namespace_to_append = guin_get_current_Namespace_as_String_ptr(pState);
	if (!x->importAST.namespace_to_append) goto out_of_mem_parser;

	if (x->importAST.namespace_to_append->length == 0)
		guin_clearstring_ptr(&x->importAST.namespace_to_append);

	return x;

out_of_mem_parser:
	pState->err.out_of_mem = true;
	guin_destroy_AST_ptr(&x);
	return NULL;
}




guin_AST*
guin_eval_scope_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;
	guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_SCOPE);
	if (!x) pState->err.out_of_mem = true;

	x->scopeAST = guin_init_ASTScope();
	if (!x->scopeAST.nodes) {
		guin_destroy_AST_ptr(&x);
		return NULL;
	}

	if (!guin_add_ParseScopeNode(pState, guin_SCOPE_SCOPE, guin_ASTDATATYPE_NULL)) return NULL;

	while (pState->ahead.type != guin_TK_CURLY_R) {
		guin_AST* ast = guin_parse_segment(pState);

		if (!ast) {
			guin_destroy_AST_ptr(&x);
			return NULL;
		}
		else if (ast->fail) {
			if (!pState->errmsg) pState->errmsg = "Failed to fetch statement!";
			guin_destroy_AST_ptr(&ast);
			guin_destroy_AST(x);
			x->fail = true;
			return x;
		}
		else if (ast->nodetype == guin_ASTNODE_IGNORE) {
			guin_destroy_AST(ast);
		}
		else if (ast->nodetype == guin_ASTNODE_END) {
			pState->errmsg = "Expected the end of scope, got EOF!";
			guin_destroy_AST_ptr(&ast);
			guin_destroy_AST(x);
			x->fail = true;
			return x;
		}
		else if (!guin_add_AST_to_ASTScope(&x->scopeAST, ast)) {
			guin_destroy_AST_ptr(&x);
			guin_destroy_AST_ptr(&ast);
			return NULL;
		}
		guin_mfree(ast);
	}

	if (!guin_pop_ParseScopeNode(pState, &x->scopeAST, true) || !guin_advance_parser(pState))
		guin_destroy_AST_ptr(&x);
	return x;
}


guin_AST*
guin_eval_if_while_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	guin_ExpressionAST* expr = NULL;
	guin_AST* ast_for_ifwhile = NULL;
	guin_AST* x = guin_init_AST_ptr((pState->current.type == guin_TK_if)? guin_ASTNODE_IF : guin_ASTNODE_WHILE);
	if (!x) {
		pState->err.out_of_mem = true;
		return NULL;
	}

	bool on_expression_if = true;
	guin_IfWhileAST* curr = &x->ifWhileAST;
	do {
		if (on_expression_if) {
			guin_advance_parser_MEM_SAFE(pState);
			if (pState->current.type != guin_TK_PARENTHESIS_L) {
				pState->errmsg = "Expected `(`!";
				x->fail = true;
				return x;
			}

			guin_advance_parser_MEM_SAFE(pState);

			expr = guin_eval_expression_parser(pState, in_global_scope);
			if (!expr) goto out_of_mem_parser;

			if (expr->fail) {
				guin_destroy_ExpressionAST_ptr(&expr);
				if (!pState->errmsg) pState->errmsg = "Failed to get an expression!";
				x->fail = true;
				return x;
			}
			else if (expr->incomplete) {
				guin_destroy_ExpressionAST_ptr(&expr);
				pState->errmsg = "Expression left incomplete!";
				x->fail = true;
				return x;
			}
			else if (expr->empty) {
				guin_destroy_ExpressionAST_ptr(&expr);
				pState->errmsg = "Expected an expression!";
				x->fail = true;
				return x;
			}

			guin_advance_parser_MEM_SAFE(pState);
			if (pState->current.type != guin_TK_PARENTHESIS_R) {
				guin_destroy_ExpressionAST_ptr(&expr);
				pState->errmsg = "Expected `)`!";
				x->fail = true;
				return x;
			}

			curr->expression = expr;
			expr = NULL;
		}

		if (!guin_add_ParseScopeNode(pState, (x->nodetype == guin_ASTNODE_IF)? ((!on_expression_if)? guin_SCOPE_ELSE : guin_SCOPE_IF) : guin_SCOPE_WHILE, guin_ASTDATATYPE_NULL))
			goto out_of_mem_parser;

		ast_for_ifwhile = guin_parse_segment(pState);
		if (!ast_for_ifwhile) goto out_of_mem_parser;
		if (ast_for_ifwhile->fail) {
			guin_destroy_AST_ptr(&ast_for_ifwhile);
			guin_destroy_ExpressionAST_ptr(&expr);
			guin_destroy_AST(x);
			x->fail = true;
			if (!pState->errmsg) pState->errmsg = "Failed to get an expression!";
			return x;
		}
		else if (ast_for_ifwhile->nodetype == guin_ASTNODE_END) {
			guin_destroy_AST_ptr(&ast_for_ifwhile);
			guin_destroy_ExpressionAST_ptr(&expr);
			guin_destroy_AST(x);
			x->fail = true;
			if (!pState->errmsg) pState->errmsg = (x->nodetype == guin_ASTNODE_IF)? "Expected a statement for if, got EOF!" : "Expected a statement for while, got EOF!" ;
			return x;
		}

		guin_printf("type: %d\n", ast_for_ifwhile->nodetype);
		if (!guin_add_AST_to_ASTScope(&curr->statement, ast_for_ifwhile))
			goto out_of_mem_parser;
		guin_mfree(ast_for_ifwhile);
		ast_for_ifwhile = NULL;

		if (!guin_pop_ParseScopeNode(pState, &curr->statement, true))
			goto out_of_mem_parser;


		// ast is dealt with, now focus on adding a new branch

		if (pState->ahead.type == guin_TK_else) {
			if (x->nodetype == guin_ASTNODE_WHILE) {
				guin_destroy_AST(x);
				x->fail = true;
				pState->errmsg = "While statements cannot have else condition branches!";
				return x;
			}
			
			if (!on_expression_if) {
				guin_advance_parser_MEM_SAFE(pState);
				guin_destroy_ExpressionAST_ptr(&expr);
				guin_destroy_AST(x);
				x->fail = true;
				pState->errmsg = "Cannot continue the recently closed if-branch with another else!";
				return x;
			}

			guin_advance_parser_MEM_SAFE(pState);

			guin_IfWhileAST* else_branch = guin_malloc(sizeof(guin_IfWhileAST));
			if (!else_branch) goto out_of_mem_parser;

			if (!guin_init_IfWhileAST(else_branch)) {
				guin_mfree(else_branch);
				goto out_of_mem_parser;
			}

			curr->else_elif_chain = else_branch;
			curr = else_branch;
			on_expression_if = pState->ahead.type == guin_TK_if;
			if (on_expression_if) guin_advance_parser_MEM_SAFE(pState);
		} else {
			break;
		}
	} while (true);

	return x;

out_of_mem_parser:
	pState->err.out_of_mem = true;
	guin_destroy_AST_ptr(&x);
	guin_destroy_AST_ptr(&ast_for_ifwhile);
	guin_destroy_ExpressionAST_ptr(&expr);
	return NULL;
}

guin_AST*
guin_eval_ignore_tk_parser(guin_ParseState* pState, const bool in_global_scope)
{
	guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_IGNORE);
	if (!x) pState->err.out_of_mem = true;
	return x;
}



typedef guin_AST* (*guin_EvalFunc)(guin_ParseState* pState, const bool in_global_scope);
#define guin_CAN_IN_GLOBAL_SCOPE (1)
#define guin_CAN_IN_LOCAL_SCOPE  (2)
#define guin_CAN_IN_BOTH_SCOPE   (3)

typedef struct guin_ParseEvalLog {
	const guin_EvalFunc func;
	const guin_ubyte status;
	const bool requires_semi_colon;
} guin_ParseEvalLog;

static const guin_ParseEvalLog parse_table[256] = {
	[guin_TK_var]            = {guin_eval_variable_parser,     guin_CAN_IN_BOTH_SCOPE,		.requires_semi_colon=true},
	[guin_TK_const]          = {guin_eval_variable_parser,     guin_CAN_IN_BOTH_SCOPE,		.requires_semi_colon=true},
	[guin_TK_namespace]      = {guin_eval_namespace_parser,    guin_CAN_IN_GLOBAL_SCOPE,	.requires_semi_colon=false},
	[guin_TK_import]		 = {guin_eval_import_parser,	   guin_CAN_IN_GLOBAL_SCOPE,	.requires_semi_colon=true},

	[guin_TK_if]	     	 = {guin_eval_if_while_parser,	   guin_CAN_IN_LOCAL_SCOPE,	    .requires_semi_colon=false},
	[guin_TK_while]  		 = {guin_eval_if_while_parser,	   guin_CAN_IN_LOCAL_SCOPE,	    .requires_semi_colon=false},

	[guin_TK_CURLY_L]		 = {guin_eval_scope_parser, 	   guin_CAN_IN_BOTH_SCOPE,		.requires_semi_colon=false},
	[guin_TK_SEMI_COLON]     = {guin_eval_ignore_tk_parser,    guin_CAN_IN_BOTH_SCOPE,   	.requires_semi_colon=false},
	[guin_TK_CURLY_R]        = {guin_eval_end_of_scope_parser, guin_CAN_IN_BOTH_SCOPE,		.requires_semi_colon=false},
	[guin_TK_EOF]            = {guin_eval_eof_parser,          guin_CAN_IN_BOTH_SCOPE,		.requires_semi_colon=false},
};

guin_AST* 
guin_parse_segment(guin_ParseState* pState)
{
	if (!pState) return NULL;

	if (!guin_advance_parser(pState)) {
		pState->err.out_of_mem = true;
		return NULL;
	}

	const bool in_global_scope = pState->scope_top == pState->scope_base_aka_global;

	guin_ParseEvalLog entry = parse_table[pState->current.type];
	guin_log("fetched %p %s\n", (void*)entry.func, guin_LexTokenEnum_to_string(pState->current.type));
	if (entry.func) {
		// if its allowed in global scopes
		if (!(entry.status & guin_CAN_IN_GLOBAL_SCOPE) && in_global_scope) {
			pState->errmsg = "Cannot use a statement in a global space!";
			guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
			if (x) x->fail = true; else pState->err.out_of_mem = true;
			return x;
		}

		// if its allowed in local scopes
		if (!(entry.status & guin_CAN_IN_LOCAL_SCOPE) && !in_global_scope) {
			pState->errmsg = "Cannot use a statement in a local space!";
			guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_NULL);
			if (x) x->fail = true; else pState->err.out_of_mem = true;
			return x;
		}

		guin_AST* x = entry.func(pState, in_global_scope);
		if (!x) return NULL;

		if (x->fail)
			return x;

		if (entry.requires_semi_colon) {
			if (pState->ahead.type != guin_TK_SEMI_COLON) {
				guin_destroy_AST(x);
				x->fail = true;
				pState->errmsg = "Expected a semi-colon!";
				return x;
			}

			if (!guin_advance_parser(pState)) {
				guin_destroy_AST_ptr(&x);
				pState->err.out_of_mem = true;
				return NULL;
			}
		}

		return x;
	}
	// else if: see if its unknown, then see if its an end of a scope/namespace, else if its an expression, else, fail

	guin_AST* x = guin_init_AST_ptr(guin_ASTNODE_EXPRESSION);
	if (!x) {
		pState->err.out_of_mem = true;
		return NULL;
	}

	if (pState->current.type == guin_TK_UNKNOWN) {
		x->fail = true;
		pState->errmsg = "Unknown token!";
		return x;
	}

	guin_ExpressionAST* expr = guin_eval_expression_parser(pState, in_global_scope);
	if (!expr) {
		guin_destroy_AST_ptr(&x);
		pState->err.out_of_mem = true;
		return NULL;
	}
	else if (expr->empty) {
		pState->errmsg = "Failed to fetch a statement!";
		x->fail = true;
		guin_destroy_ExpressionAST_ptr(&expr);
		return x;
	}
	else if (in_global_scope) {
		pState->errmsg = "Expressions are not allowed in global scopes!";
		x->fail = true;
		guin_destroy_ExpressionAST_ptr(&expr);
		return x;
	}
	else if (expr->incomplete) {
		pState->errmsg = "Expression was left incomplete!";
		x->fail = true;
		guin_destroy_ExpressionAST_ptr(&expr);
		return x;
	}
	else if (expr->fail) {
		x->fail = true;
		guin_destroy_ExpressionAST_ptr(&expr);
		return x;
	}

	if (pState->ahead.type != guin_TK_SEMI_COLON) {
		pState->errmsg = "Expected a semi-colon!";
		x->fail = true;
		guin_destroy_ExpressionAST_ptr(&expr);
		return x;
	}

	if (!guin_advance_parser(pState)) {
		guin_destroy_ExpressionAST_ptr(&expr);
		guin_destroy_AST_ptr(&x);
		pState->err.out_of_mem = true;
		return NULL;
	}

	x->expressionAST = *expr;
	guin_mfree(expr);
	return x;
}





guin_STATUS
guin_compile_parser(guin_ParseState* pState, guin_ASTScope* a)
{
	if (!pState || !a) return guin_FAIL;

	*a = guin_init_ASTScope();
	if (!a->nodes) {
		*a = (guin_ASTScope){0};
		return guin_MEM_FAIL;
	}

	guin_AST* ast = NULL;
	while (true) {
		ast = guin_parse_segment(pState);
		if (!ast) goto out_of_mem_parser;

		if (ast->fail) {
			guin_ERROR_std_err_message(stderr, pState->filename, pState->lState.string, pState->errmsg, "", pState->current.line, pState->current.column, pState->current.length);
			guin_destroy_AST_ptr(&ast);
			return guin_FAIL;
		}

		if (ast->nodetype == guin_ASTNODE_IGNORE) {
			guin_destroy_AST_ptr(&ast);
			continue;
		}

		if (ast->nodetype == guin_ASTNODE_END) {
			guin_destroy_AST_ptr(&ast);
			break;
		}

		if (!guin_add_AST_to_ASTScope(a, ast)) goto out_of_mem_parser;
		if (ast) guin_mfree(ast);
	}

	return guin_SUCCESS;

out_of_mem_parser:
	pState->err.out_of_mem = true;
	guin_destroy_AST_ptr(&ast);
	guin_destroy_ASTScope(a);
	*a = (guin_ASTScope){0};
	return guin_MEM_FAIL;
}


#endif
