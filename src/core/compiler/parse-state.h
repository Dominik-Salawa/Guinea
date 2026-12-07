#ifndef guin_PARSE_STATE_h
#define guin_PARSE_STATE_h

#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "../../etc/strings.h"
#include "lexer.h"
#include "parser.h"
#include "ast.h"
#include "../../../include/declarations.h"

typedef struct guin_ParseState guin_ParseState;
typedef struct guin_ExpressionAST guin_ExpressionAST;

#define guin_parser_is_primitive_type(x) ((x) >= guin_TK_void && x <= guin_TK_string)

typedef enum guin_ScopeType {
    guin_SCOPE_UNINIT = 0,
    guin_SCOPE_GLOBAL,
    guin_SCOPE_FUNCTION,
    guin_SCOPE_IF,


    guin_SCOPE_LOOP_SCOPE_START,
    guin_SCOPE_WHILE,
    guin_SCOPE_FOR,
    guin_SCOPE_LOOP_SCOPE_END,


    guin_SCOPE_SCOPE,
} guin_ScopeType;

typedef enum guin_ScopeSearchType {
    guin_SCOPE_SEARCH_GLOBAL,
    guin_SCOPE_SEARCH_FUNCTION,
    guin_SCOPE_SEARCH_LOOP,
} guin_ScopeSearchType;

typedef struct guin_ParseScopeNode {
    struct guin_ParseScopeNode* prev;
    guin_ScopeType scopetype;
    guin_ASTDatatype ret_type;
	guin_ASTScope scope_nodes;
	guin_ExpressionAST* expression;

    struct {
        guin_VariableInfoAST* arr;
        size_t size;
        size_t length;
    } var_info;
} guin_ParseScopeNode;


typedef struct guin_NamespaceParseNode {
	struct {
    	struct guin_NamespaceParseNode* names;
		size_t length;
		size_t size;
	} subnames;
	char* name;
	struct guin_NamespaceParseNode* prev;
} guin_NamespaceParseNode;

// source is located in src/declarations.c
extern const size_t MAX_NAMESPACE_DEPTH;
#define guin_IS_ROOT_NAMESPACE(x) ((x)? (x)->prev == NULL : false)

bool guin_init_NamespaceParseNode(guin_NamespaceParseNode* node, const char* name, guin_NamespaceParseNode* prev);
bool guin_init_NamespaceParseNode_chown_of_name(guin_NamespaceParseNode* node, char* name, guin_NamespaceParseNode* prev);
void guin_destroy_NamespaceParseNode(guin_NamespaceParseNode* x);
// deep copies the string, returns false if it fails to add
guin_NamespaceParseNode* guin_add_NamespaceParseNode_in_Namespace(guin_NamespaceParseNode* parent, const char* name);
// claims ownership of the string, returns false if it fails to add
guin_NamespaceParseNode* guin_add_NamespaceParseNode_in_Namespace_chown_of_name(guin_NamespaceParseNode* parent, char* name);
// DO NOT DESTROY
// recommend to make a tmp array of top to bottom of Namespaces, with the length of it in order to find
// the correct one
// returns NULL if not found
guin_NamespaceParseNode* guin_find_Namespace(guin_ParseState* pState, const char** names, const size_t names_len);
// DO NOT DESTROY
// recommend to make a tmp array of top to bottom of Namespaces, with the length of it in order to find
// the correct one
// returns NULL if not found
guin_NamespaceParseNode* guin_find_Namespace_in_Namespace(guin_NamespaceParseNode* pState, const char** names, const size_t names_len);
void guin_log_Namespace(guin_NamespaceParseNode* parent);

// WILL change an err in pState, pState->err.namespacing_depth = true so
// pls check if it does so
guin_NamespaceParseNode* guin_push_Namespace_chown_of_name(guin_ParseState* pState, char* name);
guin_NamespaceParseNode* guin_push_Namespace(guin_ParseState* pState, const char* name);
void guin_pop_Namespace(guin_ParseState* pState);

// will get you the current namespace in string form
// will not end with semi-colon (;), for vairables,
// must concatenate manually
guin_String* guin_get_current_Namespace_as_String_ptr(guin_ParseState* pState);



typedef struct guin_ParseState {
    guin_LexToken prev;
    guin_LexToken current;
    guin_LexToken ahead;
    guin_LexToken super_ahead;

	struct {
		size_t depth;
		guin_NamespaceParseNode* current;

		/*
		Please note that start is meant to hold all the
		namespacing nodes, do not use `name` or `prev`
		as THEY ARE INVALID.
		*/
		guin_NamespaceParseNode* start;
	} namespacing;

    guin_ParseScopeNode* scope_top;
    guin_ParseScopeNode* scope_base_aka_global;
    guin_LexState lState;
    char* errmsg;
	
	char* filename;
	bool filename_is_rodata;

	struct {
		bool namespacing_depth;
		bool out_of_mem;
	} err;
} guin_ParseState;

guin_ParseScopeNode* guin_init_ParseScopeNode_ptr(guin_ScopeType scopetype, guin_ASTDatatype ret_type);
void guin_destroy_ParseScopeNode(guin_ParseScopeNode** pScope);
bool guin_add_ParseScopeNode(guin_ParseState* pState, guin_ScopeType scopetype, guin_ASTDatatype ret_type);
bool guin_pop_ParseScopeNode(guin_ParseState* pState, guin_ASTScope* x);
guin_ParseScopeNode* guin_get_descendant_of_Scope_ParseScopeNode(guin_ParseState* pState, guin_ScopeSearchType searchtype);
guin_STATUS guin_add_ParseScopeNode_variable(guin_ParseState* pState, guin_VariableInfoAST** initialisation, guin_String* identifier, guin_ASTType* datatype, bool mutable);
guin_VariableInfoAST* guin_get_var_info(guin_ParseState* pState, char* name);

// pt is an address you give to expect to overwrite
guin_STATUS guin_get_parser_type(guin_ParseState* pState, guin_ASTType* pt);

bool guin_init_ParseState(guin_ParseState* pState, guin_String* file_content);
void guin_destroy_ParseState(guin_ParseState* pState);
bool guin_advance_parser(guin_ParseState* pState);

#define guin_advance_parser_MEM_SAFE(pState)\
do {\
	if ((pState)->err.out_of_mem || !guin_advance_parser(pState))\
		goto out_of_mem_parser;\
} while (0)

#endif
