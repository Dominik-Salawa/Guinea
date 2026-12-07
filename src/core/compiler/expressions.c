#include "ast.h"
#include "parser.h"
#include "expressions.h"


// it will move the parser forward by at least one, usually ending
// on a field access (:) when it cant chain further
// ONLY call it when on the identifier
guin_String*
guin_expression_get_Namespace_string(guin_ParseState* pState)
{
	guin_String* ns = guin_init_String_ptr();
	if (!ns) { 
		return NULL; 
	}

	guin_NamespaceParseNode* n = pState->namespacing.start;
	guin_LexTokenEnum tk_for_namespace = guin_TK_COLON;
	char ch_for_namespace = ':';

	if (guin_pState_current.type == guin_TK_Identifier && guin_pState_ahead.type == tk_for_namespace) {
		guin_NamespaceParseNode* tmp = guin_find_Namespace_in_Namespace(n, (const char**)&guin_pState_current.string.content, 1);
		if (!tmp) {
			return ns;
		}
		n = tmp;

		if (!guin_stringconcat_char_w_len(ns, guin_pState_current.string.content, guin_pState_current.string.length)) {
			guin_clearstring_ptr(&ns);
			return NULL;
		}

		if (guin_pState_ahead.type != tk_for_namespace) {
			return ns;
		}

		guin_advance_parser(pState);

		if (!guin_stringconcat_char_w_len(ns, &ch_for_namespace, 1)) {
			guin_clearstring_ptr(&ns);
			return NULL;
		}
	} else {
		return ns;
	}

	while (true) {
		if (guin_pState_ahead.type == guin_TK_Identifier && guin_pState_super_ahead.type == tk_for_namespace) {
			guin_NamespaceParseNode* tmp = guin_find_Namespace_in_Namespace(n, (const char**)&guin_pState_ahead.string.content, 1);
			if (!tmp) {
				return ns;
			}
			n = tmp;

			if (!guin_stringconcat_char_w_len(ns, guin_pState_ahead.string.content, guin_pState_ahead.string.length)) {
				guin_clearstring_ptr(&ns);
				return NULL;
			}

			guin_advance_parser(pState);

			if (guin_pState_ahead.type != tk_for_namespace) {
				return ns;
			}

			guin_advance_parser(pState);

			if (!guin_stringconcat_char_w_len(ns, &ch_for_namespace, 1)) {
				guin_clearstring_ptr(&ns);
				return NULL;
			}
		} else {
			return ns;
		}
	}
}



guin_ExpressionNodeAST*
guin_eval_expression_value_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	bool is_namespace = false;
	guin_ExpressionNodeAST* x = guin_init_ExpressionNodeAST_ptr();
	switch (guin_pState_current.type) 
	{
		case guin_TK_nil:
			x->type = guin_EXPRNODE_NIL;
			break;

		case guin_TK_Int_val:
			x->type = guin_EXPRNODE_INT;
			x->data.integer = guin_pState_current.integer;
			break;

		case guin_TK_Number_val:
			x->type = guin_EXPRNODE_NUMBER;
			x->data.number = guin_pState_current.number;
			break;

		case guin_TK_Bool_val:
			x->type = guin_EXPRNODE_BOOL;
			x->data.bl = guin_pState_current.bl;
			break;

		case guin_TK_String_val:
			x->type = guin_EXPRNODE_STRING;
			x->data.string = guin_copystring_as_ptr(&guin_pState_current.string);
			if (!x->data.string) {
				guin_destroy_ExpressionNodeAST_ptr(&x);
				return NULL;
			}
			break;

		case guin_TK_Identifier: {
			if (in_global_scope) {
				pState->errmsg = "Global expressions can only have immediate values!";
				x->fail = true;
				break;
			}

			guin_NamespaceParseNode* namespace = guin_find_Namespace(pState, (const char**)&guin_pState_current.string.content, 1);

			guin_String* identifier = NULL;
			if (namespace && guin_pState_ahead.type == guin_TK_COLON) {
				identifier = guin_expression_get_Namespace_string(pState);
				if (!identifier || !guin_advance_parser(pState)) {
					guin_clearstring_ptr(&identifier);
					guin_destroy_ExpressionNodeAST_ptr(&x);
					return NULL;
				}
			} else {
				identifier = guin_init_String_ptr();
				if (!identifier) {
					guin_destroy_ExpressionNodeAST_ptr(&x);
					return NULL;
				}
			}

			if (pState->current.type != guin_TK_Identifier) {
				pState->errmsg = "Expected an identifier!";
				x->fail = true;
				guin_clearstring_ptr(&identifier);
				break;
			}

			if (!guin_stringconcat(identifier, &pState->current.string)) {
				guin_clearstring_ptr(&identifier);
				x->fail = true;
				pState->errmsg = "Expected an identifier!";
				return NULL;
			}

			guin_VariableInfoAST* info = guin_get_var_info(pState, identifier->content);
			if (!info) {
				x->fail = true;
				pState->errmsg = "Identifier does not exist!";
				guin_clearstring_ptr(&identifier);
				break;
			}

			if (info->slot == 0) {
				x->type = guin_EXPRNODE_GLOBAL_IDENTIFIER;
				x->data.identifier = identifier;
			} else {
				guin_clearstring_ptr(&identifier);
				x->type = guin_EXPRNODE_LOCAL_IDENTIFIER;
				x->data.slot_num = info->slot;
			}

			break;
		}

		case guin_TK_PARENTHESIS_L:
			if (!guin_advance_parser(pState)) {
				return NULL;
			}

			guin_ExpressionAST* expr = guin_eval_expression_parser(pState, in_global_scope);
			if (!expr) return NULL;

			if (expr->empty) {
				guin_destroy_ExpressionAST_ptr(&expr);
				pState->errmsg = "Parenthesis left empty!";
				x->fail = true;
				return x;
			}
			if (expr->fail) {
				guin_destroy_ExpressionAST_ptr(&expr);
				if (!pState->errmsg) pState->errmsg = "Failed to fetch Parenthesis!";
				x->fail = true;
				return x;
			}
			if (expr->incomplete) {
				guin_destroy_ExpressionAST_ptr(&expr);
				if (!pState->errmsg) pState->errmsg = "Parenthesis left incomplete!";
				x->fail = true;
				return x;
			}

			guin_destroy_ExpressionNodeAST_ptr(&x);
			x = expr->top;
			expr->top = NULL;
			guin_destroy_ExpressionAST_ptr(&expr);
			
			if (!guin_advance_parser(pState)) {
				guin_destroy_ExpressionNodeAST_ptr(&x);
				return NULL;
			}

			x->is_parenthesis = true;

			if (pState->current.type != guin_TK_PARENTHESIS_R) {
				pState->errmsg = "Parenthesis was left incomplete!";
				x->fail = true;
			}

			return x;

		case guin_TK_UNKNOWN:
			x->fail = true;
			pState->errmsg = "Unknown token!";
			return x;

		default:
			x->empty = true;
			break;
	}

	return x;
}

guin_ExpressionNodeAST*
guin_eval_expression_section_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	guin_ExpressionNodeAST* value = guin_eval_expression_value_parser(pState, in_global_scope);
	if (!value) return NULL;
	if (value->empty) return value;
	if (value->fail)  return value;

	if (guin_is_op(guin_pState_ahead.type)) {
		guin_advance_parser(pState);

		guin_ExpressionNodeAST* x = guin_init_ExpressionNodeAST_ptr();
		x->type = guin_LexTokenEnum_to_ValidExpressionNodeType_Operation(guin_pState_current.type);
		x->left = value;

		return x;
	} 
	else return value;
}

guin_ExpressionAST*
guin_eval_expression_parser(guin_ParseState* pState, const bool in_global_scope)
{
	if (!pState) return NULL;

	/*
	
	get first section,

	if its NULL then return NULL
	if its empty, then return an ExpressionAST* with it having NULL as the ->top
	if its a single value then return it finished
	
	if it is an AST tree, keep trying to build the tree until the final value in a single value
	return the tree

	*/

	guin_ExpressionAST* tree = guin_init_ExpressionAST_ptr();
	if (!tree) return NULL;

	guin_ExpressionNodeAST* root = guin_eval_expression_section_parser(pState, in_global_scope);
	if (!root) {
		guin_destroy_ExpressionAST_ptr(&tree);
		return NULL;
	}

	if (root->fail) {
		// errorpoint
		guin_destroy_ExpressionNodeAST_ptr(&root);

		tree->fail = true;
		return tree;
	}
	else if (root->empty) {
		// errorpoint
		guin_destroy_ExpressionNodeAST_ptr(&root);

		tree->fail = true;
		return tree;
	}
	else if (guin_get_pathway_count_of_ExpressionNodeAST(root->type) < 2) {
		tree->top = root;
		return tree;
	} 
	//else fix the tree!!

	// DO NOT TRY TO WIPE current_place, ITS POINTING TO
	// A BRANCH OF root
	guin_ExpressionNodeAST* current_place = root;

	do {
		guin_advance_parser(pState);
		guin_ExpressionNodeAST* chain = guin_eval_expression_section_parser(pState, in_global_scope);
		if (!chain) {
			guin_destroy_ExpressionNodeAST_ptr(&root);
			return NULL;
		}
		if (chain->empty) {
			guin_destroy_ExpressionNodeAST_ptr(&chain);
			// errorpoint
			guin_destroy_ExpressionNodeAST_ptr(&root);
			tree->incomplete = true;
			break;
		}
		if (chain->fail) {
			guin_destroy_ExpressionNodeAST_ptr(&chain);
			// errorpoint
			guin_destroy_ExpressionNodeAST_ptr(&root);
			tree->fail = true;
			break;
		}

		int x = guin_get_Precedence_level(current_place->type);
		int y = guin_get_Precedence_level(chain->type);

		if (y == 0 || chain->is_parenthesis) {
			current_place->right = chain;
			chain->prev = current_place;
			break;
		}
		// for x = a = 5 or x ^ 2 ^ 3, we want to make it so its a right to left so it gets evaluated first
		else if (x >= y && !(current_place->type == guin_EXPRNODE_ASSIGN && chain->type == guin_EXPRNODE_ASSIGN) 
						&& !(current_place->type == guin_EXPRNODE_POW && chain->type == guin_EXPRNODE_POW)) {
			current_place->right = chain->left;

			guin_ExpressionNodeAST* to_be_ahead = current_place;
			while (to_be_ahead->prev && y < guin_get_Precedence_level(to_be_ahead->prev->type))
				to_be_ahead = to_be_ahead->prev;

			
			chain->left = to_be_ahead;
			chain->prev = to_be_ahead->prev;
			to_be_ahead->prev = chain;

			current_place = chain;
			if (current_place->prev == NULL) 
				root = current_place;
			else if (current_place->prev->left == to_be_ahead)
				current_place->prev->left = current_place;
			else // has to be (current_place->prev->right == to_be_ahead)
				current_place->prev->right = current_place;
		}
		else { // x < y || (current_place->type == guin_EXPRNODE_ASSIGN && chain->type == guin_EXPRNODE_ASSIGN)
			current_place->right = chain;
			chain->prev = current_place;
			current_place = chain;
		}
	} while (true);

	tree->top = root;

	return tree;
}
