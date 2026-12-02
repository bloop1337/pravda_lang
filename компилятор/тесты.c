#include <assert.h>

#define UTF8_IMPL
#include "ютф8.h"

#define main _
	#include "прк.c"
#undef main

#define TEST(func) do {         \
	func();                     \
	printf("%s выполнен.\n", #func); \
} while (0);

#define ARR_SZ(arr) (sizeof(arr) / sizeof(arr[0]))

void 
push_back_ustr(owned_utf8_string *s, utf8_string ustr) 
{
	utf8_char ch;
	utf8_char_iter iter = make_utf8_char_iter(ustr);
	while ((ch = next_utf8_char(&iter)).byte_len > 0) {
		owned_string_push_back(s, ch);	
	}
}


void
dump_binop(struct AST_BINOP *data, owned_utf8_string *s) 
{
	char lhs_c[20];
	char rhs_c[20];
    
	switch (data->op_type) {
		case OP_ADD:
			push_back_ustr(s, make_utf8_string("( + "));
			break;
		case OP_SUB:
			push_back_ustr(s, make_utf8_string("( - "));
			break;
		case OP_MULT:
			push_back_ustr(s, make_utf8_string("( * "));
			break;
		case OP_DIV:
			push_back_ustr(s, make_utf8_string("( / "));
			break;
		case OP_AND:
			push_back_ustr(s, make_utf8_string("( and "));
			break;
		case OP_OR:
			push_back_ustr(s, make_utf8_string("( or "));
			break;
		case OP_EQ:
			push_back_ustr(s, make_utf8_string("( == "));
			break;
		case OP_GREATER:	
			push_back_ustr(s, make_utf8_string("( > "));
			break;
		case OP_LESS:
			push_back_ustr(s, make_utf8_string("( < "));
			break;
		case OP_GR_OR_EQ:
			push_back_ustr(s, make_utf8_string("( >= "));
			break;
		case OP_LESS_OR_EQ:
			push_back_ustr(s, make_utf8_string("( <= "));
			break;

		default:
			fprintf(stderr, "ТЕСТЫ: Невозможно задампить оператор");
			break;
	}
	switch (data->lhs->kind) {
			case AST_NUMBER:
				sprintf(lhs_c, "%d", data->lhs->as.AST_NUMBER.value);
				utf8_string lhs = make_utf8_string(lhs_c);	
				push_back_ustr(s, lhs);
				owned_string_push_back(s, (utf8_char){" ", 1});
				break;
			case AST_BINOP:
				dump_binop(&data->lhs->as.AST_BINOP, s);
				break;
			default:
				fprintf(stderr, "ТЕСТЫ: НЕПРАВИЛЬНО ВЫРАЖЕНИЕ.");
				break;
		}
		switch (data->rhs->kind) {
			case AST_NUMBER:
				sprintf(rhs_c, "%d", data->rhs->as.AST_NUMBER.value);
				utf8_string rhs = make_utf8_string(rhs_c);	
				push_back_ustr(s, rhs);
				owned_string_push_back(s, (utf8_char){" ", 1});
				push_back_ustr(s, make_utf8_string(")"));
				break;
			case AST_BINOP:
				dump_binop(&data->rhs->as.AST_BINOP, s);
				break;
			default:
				fprintf(stderr, "ТЕСТЫ: НЕПРАВИЛЬНО ВЫРАЖЕНИЕ.");
				break;
		}


}

owned_utf8_string
parser_dump_expr(Ast_Node* root) 
{
	struct AST_BLOCK data = root->as.AST_BLOCK;
	owned_utf8_string res = owned_string_with_capacity(64);	

	for (size_t i = 0; i < data.size; ++i) {

		switch (data.block[i]->kind) {
			case AST_BINOP:
				struct AST_BINOP bdata = data.block[i]->as.AST_BINOP;
				dump_binop(&bdata, &res);
				break;
			default:
				fprintf(stderr, "ТЕСТЫ: дамп выражения не возможен.");
				break;
		}

	}

	return res;
}


void
compare_tokens(Token_Stack *stack, Token_Type *expected) 
{
	size_t i = 0;

	while (expected[i] != TOKEN_EOF) {
		assert(stack->toks[i].type == expected[i] && 
			"Тип токена не совпадает с ожидаемым"
		);
		i+=1;
	}
}

void
compare_stack_size(Token_Stack *stack, size_t expected) 
{
	assert(stack->size == expected &&
		"Полученное кол-во токенов не совадает с ожидаемым кол-вом"
	);
}

void test_lexer_case_0() {
	Token_Stack stack = {0};
	lexer_proc(&stack, make_utf8_string("42 + 67 - 69 * 1337 / 0;"), "тест0");
	Token_Type expected[] = {
		TOKEN_INT,
		TOKEN_PLUS,
		TOKEN_INT,
		TOKEN_MINUS,
		TOKEN_INT,
		TOKEN_ASTERISK,
		TOKEN_INT,
		TOKEN_SLASH,
		TOKEN_INT,
		TOKEN_SEMICOLON,
		TOKEN_EOF,
	};
	compare_stack_size(&stack, ARR_SZ(expected));
	compare_tokens(&stack, expected);

	stack_free(&stack);
}

void test_lexer_case_1() {
	Token_Stack stack = {0};
	lexer_proc(&stack, make_utf8_string("пусть а: цел = 10;"), "тест1");
	Token_Type expected[] = {
 		TOKEN_KEYWORD_LET,
		TOKEN_IDENTIFIER,
		TOKEN_COLON,
		TOKEN_IDENTIFIER,
		TOKEN_ASSING,
		TOKEN_INT,
		TOKEN_SEMICOLON,
		TOKEN_EOF,
	};
	compare_stack_size(&stack, ARR_SZ(expected));
	compare_tokens(&stack, expected);

	stack_free(&stack);
}

void test_lexer_case_2() {
	Token_Stack stack = {0};
	lexer_proc(&stack, make_utf8_string("пусть пусть: цел8 = 4020;"), "тест2");
	Token_Type expected[] = {
 		TOKEN_KEYWORD_LET,
 		TOKEN_KEYWORD_LET,
		TOKEN_COLON,
		TOKEN_IDENTIFIER,
		TOKEN_ASSING,
		TOKEN_INT,
		TOKEN_SEMICOLON,
		TOKEN_EOF,
	};
	compare_stack_size(&stack, ARR_SZ(expected));
	compare_tokens(&stack, expected);

	stack_free(&stack);
}

void test_lexer_case_3() {
	Token_Stack stack = {0};
	lexer_proc(&stack, make_utf8_string("фн пусть если верни пока конец"), "тест3");
	Token_Type expected[] = {
 		TOKEN_KEYWORD_FN,
 		TOKEN_KEYWORD_LET,
 		TOKEN_KEYWORD_IF,
 		TOKEN_KEYWORD_RETURN,
 		TOKEN_KEYWORD_WHILE,
 		TOKEN_KEYWORD_END,
 		TOKEN_EOF,
	};
	assert(stack.size == sizeof(expected) / sizeof(expected[0]));

	for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
		assert(stack.toks[i].type == expected[i]);
	}
	stack_free(&stack);
}

void test_parser_case_0() {
	Token_Stack stack = {0};
	utf8_string code = make_utf8_string("1;");
	lexer_proc(&stack, code, "тест0");
	Token_Type expected[] = {
		TOKEN_INT,
		TOKEN_SEMICOLON,
		TOKEN_EOF
	};
	compare_stack_size(&stack, ARR_SZ(expected));
	compare_tokens(&stack, expected);

	struct Ast_Node *root = parser_proc(&stack, "тест", code);
	
	struct AST_BLOCK data = root->as.AST_BLOCK;
	assert(data.block[0]->kind == AST_NUMBER && "Тест провален, ожидался тип ЧИСЛО");
	assert(data.size == 1 && "Тест провален, ожидался размер равный 1");

	ast_node_free(root);
}

void test_parser_case_1() {
	Token_Stack stack = {0};
	utf8_string code = make_utf8_string("1 + 4 * 5 - 1;");
	lexer_proc(&stack, code, "тест1");
	Token_Type expected[] = { TOKEN_INT, TOKEN_PLUS, TOKEN_INT, TOKEN_SEMICOLON, TOKEN_EOF };
	
	struct Ast_Node *root = parser_proc(&stack, "тест1", code);
	owned_utf8_string expr = parser_dump_expr(root);
	printf("%s\n", expr.str);
	compare_tokens(&stack, expected);
	compare_stack_size(&stack, ARR_SZ(expected));

	
	struct AST_BLOCK data = root->as.AST_BLOCK;

	assert(data.block[0]->kind == AST_BINOP);
	const int lhs = data.block[0]->as.AST_BINOP.lhs->as.AST_NUMBER.value;
	const int rhs = data.block[0]->as.AST_BINOP.rhs->as.AST_NUMBER.value;
	const int op = data.block[0]->as.AST_BINOP.op_type;


	assert(lhs == 1);
	assert(rhs == 4);
	assert(op == OP_ADD);

	ast_node_free(root);
}

int 
main()
{	
	TEST(test_lexer_case_0);
	TEST(test_lexer_case_1);
	TEST(test_lexer_case_2);
	TEST(test_lexer_case_3);
	TEST(test_parser_case_0);
	TEST(test_parser_case_1);


	return 0;
}
