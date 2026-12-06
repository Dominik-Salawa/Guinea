#ifndef guin_PARSE_STATE_c
#define guin_PARSE_STATE_c

#include <stdbool.h>
#include "../../../include/declarations.h"
#include "parse-state.h"
#include "../../etc/log.h"


// pt is an address you give to expect to overwrite
guin_STATUS
guin_get_parser_type(guin_ParseState* pState, guin_ASTType* pt)
{
	if (!pState || !pt) {
		return guin_FAIL;
	}
	*pt = (guin_ASTType){0};

	if (pState->current.type == guin_TK_not) {
		pt->can_be_nil = false;
		guin_advance_parser_MEM_SAFE(pState);
	}
	else pt->can_be_nil = true;

	if (guin_LexTokenEnum_to_ASTDatatype(pState->current.type) != guin_ASTDATATYPE_NULL) {
		pt->main = guin_LexTokenEnum_to_ASTDatatype(pState->current.type);

		if (pt->main == guin_ASTDATATYPE_FUNCTION) {
			guin_advance_parser_MEM_SAFE(pState);

			guin_ASTType* pt2 = guin_malloc(sizeof(guin_ASTType));
			if (!pt2) goto out_of_mem_parser;

			guin_STATUS s = guin_get_parser_type(pState, pt2);
			if (s != guin_SUCCESS) {
				*pt = (guin_ASTType){0};
				guin_destroy_ASTType(pt2);
				guin_mfree(pt2);
				return s;
			}

			pt->subscript = pt2;
		}
	} else {
		return guin_FAIL;
	}
	return guin_SUCCESS;

out_of_mem_parser:
	if (pt->subscript) {
		guin_destroy_ASTType(pt->subscript);
		guin_mfree(pt->subscript);
	}
	*pt = (guin_ASTType){0};
	pState->err.out_of_mem = true;
	return guin_MEM_FAIL;
}



guin_ParseScopeNode* 
guin_init_ParseScopeNode_ptr(guin_ScopeType scopetype, guin_ASTDatatype ret_type)
{
    guin_ParseScopeNode* x = guin_malloc(sizeof(guin_ParseScopeNode));
    if (!x) return NULL;

    guin_ParseScopeNode y = (guin_ParseScopeNode){0};
    y.scopetype = scopetype;
    y.ret_type = ret_type;
    y.var_info.size = 4;
    y.var_info.arr = guin_malloc(sizeof(guin_VariableInfoAST) * y.var_info.size);
    if (!y.var_info.arr) {
        guin_mfree(x);
        return NULL;
    }

    for (size_t i = 0; i < y.var_info.size; i++)
        y.var_info.arr[i] = (guin_VariableInfoAST){0};

    *x = y;
    return x;
}

void
guin_destroy_ParseScopeNode(guin_ParseScopeNode** pScope)
{
    if (!pScope)    return;
    if (!(*pScope)) return;

    guin_ParseScopeNode* pScope_ref = *pScope;

    for (size_t i = 0; i < pScope_ref->var_info.length; ++i) {
        guin_destroy_VariableInfoAST(&pScope_ref->var_info.arr[i]);
    }

	guin_destroy_ASTScope(&pScope_ref->scope_nodes);
    guin_mfree(pScope_ref->var_info.arr);
    pScope_ref->var_info.arr = NULL;
    guin_mfree(*pScope);
    *pScope = NULL;
}

bool
guin_add_ParseScopeNode(guin_ParseState* pState, guin_ScopeType scopetype, guin_ASTDatatype ret_type)
{
    guin_ParseScopeNode* x = guin_init_ParseScopeNode_ptr(scopetype, ret_type);
    if (!x) return false;

    guin_log("adding scope...\n");
    x->prev = pState->scope_top;
    pState->scope_top = x;

    if (guin_log_on) {
        int count = 0;
        guin_ParseScopeNode* tmp = x;
        guin_log("Layers:\n");
        while (tmp) {
            ++count;
            guin_log(" - %d\n", tmp->scopetype);
            tmp = tmp->prev;
        }
        guin_log("Scope depth: %d\n", count);
    }

    return true;
}

// x is meant to be empty
bool 
guin_pop_ParseScopeNode(guin_ParseState* pState, guin_ASTScope* x)
{
    if (!pState) return false;

    // invalid
    if (!pState->scope_top) return false;
    // this means we are in the global scope
    if (!pState->scope_top->prev) return false;

    // delete
    guin_ParseScopeNode* current = pState->scope_top;
    pState->scope_top = current->prev;

	*x = current->scope_nodes;
	current->scope_nodes = (guin_ASTScope){0};

    for (size_t i = 0; i < current->var_info.length; ++i) {
        guin_AST toadd = (guin_AST){
            .nodetype=guin_ASTNODE_CLEAR_LOCAL_SLOT,
            .clearLocalSlotAST.slot = current->var_info.arr[i].slot
        };
		if (!guin_add_AST_to_ASTScope(x, &toadd)) return false;
    }

    guin_destroy_ParseScopeNode(&current);
    return true;
}


guin_ParseScopeNode* 
guin_get_descendant_of_Scope_ParseScopeNode(guin_ParseState* pState, guin_ScopeSearchType searchtype)
{
    if (!pState) return NULL;

    if (searchtype == guin_SCOPE_SEARCH_GLOBAL)
        return pState->scope_base_aka_global;
        
    for (guin_ParseScopeNode* pScope = pState->scope_top; pScope != NULL; pScope = pScope->prev) {
        if (searchtype == guin_SCOPE_SEARCH_LOOP && (pScope->scopetype > guin_SCOPE_LOOP_SCOPE_START && pScope->scopetype < guin_SCOPE_LOOP_SCOPE_END)) {
            return pScope;
        }
        else if (searchtype == guin_SCOPE_SEARCH_FUNCTION && pScope->scopetype == guin_SCOPE_FUNCTION) {
            return pScope;
        }
    }

    return NULL;
}

// deep copies the string
// initialisation is meant to be cp for you, if it is NULL after the function,
// check the return STATUS
guin_STATUS 
guin_add_ParseScopeNode_variable(guin_ParseState* pState, guin_VariableInfoAST** initialisation, guin_String* identifier, guin_ASTType* datatype, bool mutable)
{
    if (!pState || !identifier) return guin_FAIL;
	*initialisation = NULL;

	if (identifier->length == 0) {
		guin_log("identifier has no length!\n");
		return guin_FAIL;
	}

    if (!pState->scope_top) {
        guin_log("there is no scope top!\n");
        return guin_FAIL;
    }

    guin_ParseScopeNode* top = pState->scope_top;

    if (top->var_info.length >= top->var_info.size) {
        size_t original_size = top->var_info.size;
        while (top->var_info.length >= top->var_info.size) top->var_info.size *= 2;
        guin_VariableInfoAST* tmp = guin_remalloc(top->var_info.arr, top->var_info.size * sizeof(guin_VariableInfoAST));
        if (!tmp) {
            top->var_info.size = original_size;
            return guin_MEM_FAIL;
        }
        top->var_info.arr = tmp;
    }

    int slot_number;
    if (top->prev) {
        // a local scope value only here
        while (true) {
            if (top->var_info.length > 0 && top->prev) {
                slot_number = top->var_info.arr[top->var_info.length-1].slot+1;
                break;
            } 
            else if (!top->prev) { 
                // this means we have gone so far down that it required us to reach the global scope, 
                // meaning its the only local variable currently existing
                slot_number = 1;
                break;
            }
            else {
                top = top->prev;
            }
        }
        top = pState->scope_top;
    } else {
        slot_number = 0;
    }

	guin_ASTType* dt = guin_cp_ASTType_as_ptr(datatype);
	if (!dt) {
		return guin_MEM_FAIL;
	}
	guin_String* str = guin_copystring_as_ptr(identifier);
	if (!str) {
		guin_destroy_ASTType_ptr(&dt);
		return guin_MEM_FAIL;
	}
	
    top->var_info.arr[top->var_info.length] = (guin_VariableInfoAST){
        .type = dt,
        .identifier = str,
        .slot = slot_number,
		.mutable = mutable
    };
	*initialisation = &top->var_info.arr[top->var_info.length++];
    return guin_SUCCESS;
}

// DO NOT guin_mfree
guin_VariableInfoAST* 
guin_get_var_info(guin_ParseState* pState, char* name)
{
    if (!pState || !name) return NULL;
    guin_ParseScopeNode* current = pState->scope_top;
    while (current) {
        guin_log("checking %zu %zu\n", current->var_info.length, current->var_info.size);
        for (size_t i = 0; i < current->var_info.length; ++i) {
            guin_log("comparing %s... %d\n", current->var_info.arr[i].identifier->content);
            if (strcmp(current->var_info.arr[i].identifier->content, name) == 0) {
                return &current->var_info.arr[i];
            }
        }
        current = current->prev;
    }
    return NULL;
}



bool 
guin_init_ParseState(guin_ParseState* pState, guin_String* file_content)
{
	if (!pState || !file_content) return false;

    guin_ParseState x = {0};
	if (!guin_init_LexState(&x.lState, file_content))
		return false;

    x.scope_top = guin_init_ParseScopeNode_ptr(guin_SCOPE_GLOBAL, guin_ASTDATATYPE_NULL);
	if (!x.scope_top) return false;

    x.scope_base_aka_global = x.scope_top;
	x.namespacing.start = guin_malloc(sizeof(guin_NamespaceParseNode));

	if (!x.namespacing.start) {
		guin_destroy_ParseState(&x);
		return false;
	}

	if (!guin_init_NamespaceParseNode(x.namespacing.start, NULL, NULL)) {
		guin_destroy_ParseState(&x);
		return false;
	}

	x.namespacing.current = x.namespacing.start;

	*pState = x;
    return true;
}

void 
guin_destroy_ParseState(guin_ParseState* pState)
{
    guin_ParseScopeNode* top = pState->scope_top;

    while (top) {
        guin_ParseScopeNode* next = top->prev;
        guin_destroy_ParseScopeNode(&top);
		guin_mfree(top);
        top = next;
    }

    guin_destroy_LexToken(&pState->prev);
    guin_destroy_LexToken(&pState->current);
    guin_destroy_LexToken(&pState->ahead);
    guin_destroy_LexToken(&pState->super_ahead);
	guin_destroy_LexState(&pState->lState);
	guin_destroy_NamespaceParseNode(pState->namespacing.start);
	guin_mfree(pState->namespacing.start);
}

bool 
guin_advance_parser(guin_ParseState* pState)
{
    if (pState->lState.index != 0) {
        guin_destroy_LexToken(&pState->prev);
        pState->prev          = pState->current;
        pState->current       = pState->ahead;
        pState->ahead         = pState->super_ahead;
        pState->super_ahead   = guin_advance_lexer(&pState->lState);
		if (!pState->super_ahead.type) {
			pState->err.out_of_mem = true;
			return false;
		}
    } else if (pState->current.type != guin_TK_EOF) {
        pState->current       = guin_advance_lexer(&pState->lState);
        pState->ahead         = guin_advance_lexer(&pState->lState);
        pState->super_ahead   = guin_advance_lexer(&pState->lState);
		if (!pState->current.type || !pState->ahead.type || !pState->super_ahead.type) {
			pState->err.out_of_mem = true;
			return false;
		}
    }
	return true;
}


bool 
guin_init_NamespaceParseNode(guin_NamespaceParseNode* node, const char* name, guin_NamespaceParseNode* prev)
{
	if (!node) return false;
	if (name) {
		size_t n = strlen(name);
		char* mem = guin_malloc(n+1);
		if (!mem) return false;
		for (size_t i = 0; i < n; ++i) 
			mem[i] = name[i];
		mem[n] = '\0';
		return guin_init_NamespaceParseNode_chown_of_name(node, mem, prev);
	}
	else {
		return guin_init_NamespaceParseNode_chown_of_name(node, NULL, prev);
	}
}
void 
guin_destroy_NamespaceParseNode(guin_NamespaceParseNode* x)
{
	if (x->subnames.names) {
		for (size_t i = 0; i < x->subnames.length; ++i)
			guin_destroy_NamespaceParseNode(&x->subnames.names[i]);
	}

	if (x->name) guin_mfree(x->name);
	if (x->subnames.names) guin_mfree(x->subnames.names);
}

// will take ownership of name
bool
guin_init_NamespaceParseNode_chown_of_name(guin_NamespaceParseNode* node, char* name, guin_NamespaceParseNode* prev)
{
	if (!node) return false;
	*node = (guin_NamespaceParseNode){0};
	node->name = name;
	node->prev = prev;

	node->subnames.size = 1;
	node->subnames.names = guin_malloc(node->subnames.size * sizeof(guin_NamespaceParseNode));

	if (!node->subnames.names) {
		if (name) guin_mfree(name);
		return false;
	}

	return true;
}

// deep copies the string, returns false if it fails to add
guin_NamespaceParseNode*
guin_add_NamespaceParseNode_in_Namespace(guin_NamespaceParseNode* parent, const char* name)
{
	if (!parent || !name) return false;
	size_t n = strlen(name);
	char* mem = guin_malloc(n+1);
	if (!mem) return false;
	for (size_t i = 0; i < n; ++i) 
		mem[i] = name[i];
	mem[n] = '\0';
	return guin_add_NamespaceParseNode_in_Namespace_chown_of_name(parent, mem);
}

guin_NamespaceParseNode*
guin_add_NamespaceParseNode_in_Namespace_chown_of_name(guin_NamespaceParseNode* parent, char* name)
{
	if (!parent || !name) {
		if (name) guin_mfree(name);
		return false;
	}

	if (!parent->subnames.names) {
		if (name) guin_mfree(name);
		return NULL;
	}

	{ // if it already exists in the current branch
		const char* m = name;
		guin_NamespaceParseNode* c = guin_find_Namespace_in_Namespace(parent, &m, 1);
		if (c) {
			guin_mfree(name);
			return c;
		}
	}

	if (parent->subnames.length >= parent->subnames.size) {
		parent->subnames.size *= 2;
		guin_NamespaceParseNode* tmp = guin_remalloc(parent->subnames.names, parent->subnames.size*sizeof(guin_NamespaceParseNode));
		if (!tmp) {
			parent->subnames.size /= 2;
			if (name) guin_mfree(name);
			return NULL;
		}
		parent->subnames.names = tmp;
	}

	guin_NamespaceParseNode* x = &parent->subnames.names[parent->subnames.length];

	if (guin_init_NamespaceParseNode_chown_of_name(x, name, parent)) {
		++parent->subnames.length;
		return x;
	}

	return NULL;
}
// DO NOT DESTROY
// recommend to make a tmp array of top to bottom of Namespaces, with the length of it in order to find
// the correct one
// returns NULL if not found
guin_NamespaceParseNode* 
guin_find_Namespace(guin_ParseState* pState, const char** names, const size_t names_len)
{
	if (!pState || !names || names_len == 0) return NULL;

	for (size_t i = 0; i < pState->namespacing.start->subnames.length; ++i) {
		guin_NamespaceParseNode* namespace = &pState->namespacing.start->subnames.names[i];
		for (size_t j = 0; j < names_len; ++j) {
			if (strcmp(names[j], namespace->name) == 0)
				return namespace;
		}
		guin_NamespaceParseNode* x = guin_find_Namespace_in_Namespace(namespace, names, names_len);
		if (x) return x;
	}

	return NULL;
}
// DO NOT DESTROY
// recommend to make a tmp array of top to bottom of Namespaces, with the length of it in order to find
// the correct one
// returns NULL if not found
guin_NamespaceParseNode* 
guin_find_Namespace_in_Namespace(guin_NamespaceParseNode* parent, const char** names, const size_t names_len)
{
	if (!parent || !names || names_len == 0) return NULL;

	for (size_t i = 0; i < parent->subnames.length; ++i) {
		if (strcmp(names[0], parent->subnames.names[i].name) == 0) {
			if (names_len == 1)
				return &parent->subnames.names[i];
			else
				return guin_find_Namespace_in_Namespace(&parent->subnames.names[i], names+1, names_len-1);
		}
	}

	return NULL;
}

void 
guin_log_Namespace(guin_NamespaceParseNode* parent)
{
	if (!parent) {
		guin_log("(null)\n");
		return;
	}

	if (!parent->subnames.names) return;

	if (parent->name)
		guin_log("%s\n", parent->name);
	else
		guin_log("root\n");

	guin_log_push_layer();
	for (size_t i = 0; i < parent->subnames.length; ++i)
		guin_log_Namespace(&parent->subnames.names[i]);
	guin_log_pop_layer();
}


// WILL change an err in pState, pState->err.namespacing_depth = true so
// pls check if it does so
guin_NamespaceParseNode*
guin_push_Namespace(guin_ParseState* pState, const char* name)
{
	if (!pState || !name)
		return NULL;

	if (pState->namespacing.depth > MAX_NAMESPACE_DEPTH) {
		pState->err.namespacing_depth = true;
		return NULL;
	}

	size_t n = strlen(name);
	char* str = guin_malloc(n+1);
	if (!str) return NULL;

	for (size_t i = 0; i < n; ++i)
		str[i] = name[i];
	str[n] = '\0';

	return guin_push_Namespace_chown_of_name(pState, str);
}

guin_NamespaceParseNode* 
guin_push_Namespace_chown_of_name(guin_ParseState* pState, char* name)
{
	if (!pState || !name) {
		if (name) guin_mfree(name);
		return NULL;
	}

	if (pState->namespacing.depth > MAX_NAMESPACE_DEPTH) {
		if (name) guin_mfree(name);
		return NULL;
	}

	guin_NamespaceParseNode* x = guin_add_NamespaceParseNode_in_Namespace_chown_of_name(pState->namespacing.current, name);

	if (x) {
		++pState->namespacing.depth;
		pState->namespacing.current = x;
		return x;
	}

	return NULL;
}

void 
guin_pop_Namespace(guin_ParseState* pState)
{
	if (!pState || !pState->namespacing.current->prev) return;
	--pState->namespacing.depth;
	pState->namespacing.current = pState->namespacing.current->prev;
}


guin_String*
guin_get_current_Namespace_as_String_ptr(guin_ParseState* pState)
{
	if (!pState) return NULL;

	guin_String* s = guin_init_String_ptr();
	if (!s) return NULL;

	guin_NamespaceParseNode* current = pState->namespacing.current;
	if (!current) {
		guin_clearstring_ptr(&s);
		return NULL;
	}

	const char* namespace[MAX_NAMESPACE_DEPTH];
	size_t i = MAX_NAMESPACE_DEPTH;

	while (current->prev) {
		namespace[--i] = current->name;
		current = current->prev;
	}

	for (size_t j = i; j < MAX_NAMESPACE_DEPTH; ++j) {
		if (!guin_stringconcat_charptr(s, namespace[j])) {
			guin_clearstring_ptr(&s);
			return NULL;
		}
		if (j+1 < MAX_NAMESPACE_DEPTH) {
			if (!guin_stringaddchar(s, ':')) {
				guin_clearstring_ptr(&s);
				return NULL;
			}
		}
	}

	return s;
}



#endif
