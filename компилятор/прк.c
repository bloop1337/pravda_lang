#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include <sys/stat.h>

#define UTF8_IMPL
#include "ютф8.h"

#define AST_NODE_NEW(tag, line, colm, ...)                                     \
	ast_node_new(                                                              \
		(Ast_Node){tag, {.tag = (struct tag){__VA_ARGS__}}, (line), (colm)}    \
	)

#define MAX(x, y) (((x) > (y)) ? (x) : (y))

#define DA_REALLOC(arr, new_capc)                                              \
	do {                                                                       \
		void *temp = realloc((arr)->data, sizeof(*(arr)->data) * new_capc);    \
		if (!temp)                                                             \
			error_exit("Ошибка реаллокации.", 1);                              \
		(arr)->data = temp;                                                    \
		(arr)->capc = new_capc;                                                \
	} while (0)

#define DA_PUSH_BACK(arr, elem)                                                \
	do {                                                                       \
		if ((arr)->size == (arr)->capc)                                        \
			DA_REALLOC((arr), MAX(8, (arr)->capc * 2));                        \
		(arr)->size += 1;                                                      \
		(arr)->data[(arr)->size - 1] = (elem);                                 \
	} while (0)

#define DA_FREE(arr)                                                           \
	do {                                                                       \
		free((arr)->data);                                                     \
	} while (0)

/* enums */
typedef enum {
	TOKEN_KEYWORD_FN,	  /* фн       */
	TOKEN_KEYWORD_RETURN, /* верни    */
	TOKEN_KEYWORD_IF,	  /* если     */
	TOKEN_KEYWORD_WHILE,  /* пока     */
	TOKEN_KEYWORD_END,	  /* конец    */
	TOKEN_KEYWORD_LET,	  /* пусть    */
	TOKEN_KEYWORD_AND,	  /* и        */
	TOKEN_KEYWORD_OR,	  /* или      */
	TOKEN_KEYWORD_THEN,	  /* то       */
	TOKEN_KEYWORD_ELIF,	  /* ежели    */
	TOKEN_KEYWORD_ELSE,	  /* иначе    */
	TOKEN_IDENTIFIER,	  /* названия */
	TOKEN_INT,			  /* 2012313  */
	TOKEN_BOOL_TRUE,	  /* названия */
	TOKEN_BOOL_FALSE,	  /* названия */
	TOKEN_LEFT_BRACKET,	  /* (        */
	TOKEN_RIGHT_BRACKET,  /* )        */
	TOKEN_SEMICOLON,	  /* ;        */
	TOKEN_STRING,		  /* "*"      */
	TOKEN_COMMA,		  /* ","      */
	TOKEN_ASSING,		  /* =        */
	TOKEN_COLON,		  /* :        */
	TOKEN_PLUS,			  /* +        */
	TOKEN_MINUS,		  /* -        */
	TOKEN_ASTERISK,		  /* *        */
	TOKEN_EQ,			  /* ==       */
	TOKEN_GREATER,		  /* >        */
	TOKEN_LESS,			  /* <        */
	TOKEN_GREATER_OR_EQ,  /* >=       */
	TOKEN_LESS_OR_EQ,	  /* <=       */
	TOKEN_SLASH,		  /* /        */
	TOKEN_PERCENT,		  /* %        */
	TOKEN_EOF			  /* End      */
} Token_Type;

typedef enum {
	BLOCK_END_KEYWORD_END = (1 << 0),
	BLOCK_END_KEYWORD_ELIF = (1 << 1),
	BLOCK_END_KEYWORD_ELSE = (1 << 2),
} Block_End_Keyword;

/*structs*/
typedef struct {
	Token_Type type;
	owned_utf8_string content;

	size_t line;
	size_t colm;
} Code_Token;

typedef struct {
	Code_Token *toks;
	size_t size;
	size_t capc;
} Token_Stack;

typedef struct {
	Code_Token *current;
} Token_Stack_Iter;

typedef struct {
	utf8_string str;
	unsigned tabs;
} Code_Line;

typedef struct {
	const char *path;
	utf8_string code;

	size_t line;
	size_t colm;
} Err_Info;

typedef enum {
	TYPE_UINT_8,
	TYPE_UINT_16,
	TYPE_UINT_32,
	TYPE_INT_8,
	TYPE_INT_16,
	TYPE_INT_32,
	TYPE_STRING,
	TYPE_BOOLEAN,
	TYPE_VOID,
	TYPE_AUTO,
	TYPE_CUSTOM,
} Var_Type;

typedef struct Ast_Node Ast_Node;

/*
 * очень полезная статья, про AST на си, если интересно,
 * рекомендую к прочтению:
 * https://keleshev.com/abstract-syntax-tree-an-example-in-c/
 */
struct Ast_Node {
	enum {
		AST_BLOCK,
		AST_NUMBER,
		AST_BOOLEAN,
		AST_STRING,
		AST_BINOP,
		AST_TYPE,
		AST_VAR_DEF,
		AST_RETURN,
		AST_FUN_CALL,
		AST_VAR_REF,
		AST_VAR_REAS,
		AST_FUN,
		AST_FUN_VAR,
		AST_WHILE,
		AST_CONDITION,
	} kind;
	union {

		struct AST_BLOCK {
			Ast_Node **block;
			size_t size;
			size_t capc;
		} AST_BLOCK;

		struct AST_TYPE {
			Var_Type type;
			owned_utf8_string id; // NULL внутри если примитив
		} AST_TYPE;

		struct AST_NUMBER {
			int value;
		} AST_NUMBER;

		struct AST_STRING {
			owned_utf8_string value;
		} AST_STRING;

		struct AST_BINOP {
			enum {
				OP_ADD,
				OP_SUB,
				OP_MULT,
				OP_DIV,
				OP_AND,
				OP_OR,
				OP_EQ,
				OP_GREATER,
				OP_LESS,
				OP_GR_OR_EQ,
				OP_LESS_OR_EQ,
				OP_MOD,
			} op_type;
			Ast_Node *lhs;
			Ast_Node *rhs;
		} AST_BINOP;

		struct AST_VAR_DEF {
			owned_utf8_string id;

			Ast_Node *type;
			Ast_Node *value;
		} AST_VAR_DEF;

		struct AST_RETURN {
			Ast_Node *expr; // может быть NULL
		} AST_RETURN;

		struct AST_FUN_CALL {
			owned_utf8_string id;
			Ast_Node *args_block;
		} AST_FUN_CALL;

		struct AST_VAR_REF {
			owned_utf8_string id;
		} AST_VAR_REF;

		struct AST_FUN_VAR {
			owned_utf8_string id;
			Ast_Node *type;
		} AST_FUN_VAR;

		struct AST_FUN {
			owned_utf8_string id;

			Ast_Node *type;
			Ast_Node *args;
			Ast_Node *body;
		} AST_FUN;

		struct AST_VAR_REAS {
			owned_utf8_string id;

			Ast_Node *value;
		} AST_VAR_REAS;

		struct AST_BOOLEAN {
			bool value;
		} AST_BOOLEAN;

		struct AST_WHILE {
			Ast_Node *cond;
			Ast_Node *body;
		} AST_WHILE;

		struct AST_CONDITION {
			enum {
				COND_IF,
				COND_ELIF,
				COND_ELSE,
			} kind;

			Ast_Node *cond;

			Ast_Node *body;
			Ast_Node *elifs;
			Ast_Node *else_;
		} AST_CONDITION;
	} as;

	size_t line;
	size_t colm;
};

typedef struct Scope Scope;

typedef struct {
	owned_utf8_string name;
	Var_Type type;
} Scope_Variable;

struct Scope {
	Scope *parent;

	Scope_Variable *data;
	size_t size;
	size_t capc;
};

/*functions decl*/
static char *read_file(const char *name);
static int is_file(const char *path);

static Code_Token create_token(Token_Type type, int line, int colm);

static void stack_init(Token_Stack *stack, size_t capacity);
static void stack_push(Token_Stack *stack, Code_Token token);
static void stack_free(Token_Stack *stack);

static Token_Stack_Iter stack_iter(Token_Stack *stack);
static int stack_iter_has_next(Token_Stack_Iter *iter);
static void stack_iter_next(Token_Stack_Iter *iter);
static Code_Token *stack_iter_peek(Token_Stack_Iter *iter);
static void stack_iter_check(
	Token_Stack_Iter *iter, Token_Type type, const char *path, utf8_string code
);
static void stack_iter_accept(
	Token_Stack_Iter *iter, Token_Type type, const char *path, utf8_string code
);

static unsigned int is_keyword(const char *s);
static int is_ident_char(utf8_char ch);
static void
lexer_proc(Token_Stack *tokens, utf8_string code, const char *fpath);

static void error_exit(const char *what, int error_code);
static void error_code(const char *what, Err_Info info);
static void error_code_fmt(const char *what, Err_Info info, ...);

static void print_token(Code_Token *token);

static int is_operator(Token_Type type);
static Ast_Node *
new_node_from_operator(Ast_Node *lhs, Ast_Node *rhs, Code_Token *tok);

static Ast_Node *ast_node_new(Ast_Node node);
static void ast_node_block(Ast_Node *root, size_t capacity);
static void ast_node_block_push_back(Ast_Node *root, Ast_Node *node);

static void ast_node_print(Ast_Node *node, int level);

static Ast_Node *
parser_proc(Token_Stack *tokens, const char *path, utf8_string code);

static Ast_Node *
parser_parse_let(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *
parser_parse_ret(Token_Stack_Iter *iter, const char *path, utf8_string code);

static Ast_Node *parser_parse_reassing(
	Token_Stack_Iter *iter, const char *path, utf8_string code
);
static Ast_Node *
parser_parse_id(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *
parser_parse_val(Token_Stack_Iter *iter, const char *path, utf8_string code);

static Ast_Node *
parser_parse_type(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *parser_parse_expr(
	int min_bp, Token_Stack_Iter *iter, const char *path, utf8_string code
);
static Ast_Node *
parser_parse_str(Token_Stack_Iter *iter, const char *path, utf8_string code);

static Ast_Node *
parser_parse_args(Token_Stack_Iter *iter, const char *path, utf8_string code);

static Ast_Node *
parser_parse_while(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *
parser_parse_if(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *
parser_parse_fcall(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *
parser_parse_func(Token_Stack_Iter *iter, const char *path, utf8_string code);
static Ast_Node *
parser_parse_fargs(Token_Stack_Iter *iter, const char *path, utf8_string code);

static int is_end_of_block(Token_Type type, Block_End_Keyword keywords);
static Ast_Node *parser_parse_block(
	Token_Stack_Iter *iter, const char *path, utf8_string code,
	Block_End_Keyword end_keywords
);

static void parser_parse_else(
	Ast_Node **else_, Token_Stack_Iter *iter, const char *path, utf8_string code
);
static void parser_parse_elifs(
	Ast_Node *elifs, Token_Stack_Iter *iter, const char *path, utf8_string code
);

static void ast_node_free(Ast_Node *node);

static int l_binding_power(Token_Type type);
static int r_binding_power(Token_Type type);

static void scope_print(Scope *scope, int level);

static Scope *analyze(Ast_Node *root, const char *path, utf8_string code);

/*constants*/
static char *keywords[] = {
	"фн", "верни", "если", "пока",	"конец", "пусть",
	"и",  "или",   "то",   "ежели", "иначе",
};

static const char *Cond_Names[] = {
	[COND_IF] = "если",
	[COND_ELIF] = "ежели",
	[COND_ELSE] = "иначе",
};

static const char *Type_Names[] = {
	[TYPE_UINT_8] = "нат8",	  [TYPE_UINT_16] = "нат16",
	[TYPE_UINT_32] = "нат32", [TYPE_INT_8] = "цел8",
	[TYPE_INT_16] = "цел16",  [TYPE_INT_32] = "цел32",
	[TYPE_STRING] = "строка", [TYPE_BOOLEAN] = "лог",
	[TYPE_VOID] = "ничего",	  [TYPE_CUSTOM] = "пользовательский",
	[TYPE_AUTO] = "авто",
};

static const char *Operator_Names[] = {
	[OP_ADD] = "сложение",
	[OP_SUB] = "вычитание",
	[OP_MULT] = "умножение",
	[OP_DIV] = "деление",
	[OP_AND] = "и",
	[OP_OR] = "или",
	[OP_EQ] = "эквивалент",
	[OP_GREATER] = "больше",
	[OP_LESS] = "меньше",
	[OP_LESS_OR_EQ] = "меньше или равно",
	[OP_GR_OR_EQ] = "больше или равно",
	[OP_MOD] = "остаток",
};

static const char *Token_Names[] = {
	[TOKEN_KEYWORD_FN] = "ключевое слово: 'фн'",
	[TOKEN_KEYWORD_RETURN] = "ключевое слово: 'верни'",
	[TOKEN_KEYWORD_IF] = "ключевое слово: 'если'",
	[TOKEN_KEYWORD_WHILE] = "ключевое слово: 'пока'",
	[TOKEN_KEYWORD_END] = "ключевое слово: 'конец'",
	[TOKEN_KEYWORD_LET] = "ключевое слово: 'пусть'",
	[TOKEN_KEYWORD_AND] = "ключевое слово: 'и'",
	[TOKEN_KEYWORD_OR] = "ключевое слово: 'или'",
	[TOKEN_KEYWORD_THEN] = "ключевое слово: 'то'",
	[TOKEN_KEYWORD_ELIF] = "ключевое слово: 'ежели'",
	[TOKEN_KEYWORD_ELSE] = "ключевое слово: 'иначе'",
	[TOKEN_IDENTIFIER] = "идентификатор",
	[TOKEN_INT] = "число",
	[TOKEN_BOOL_TRUE] = "лог: истина",
	[TOKEN_BOOL_FALSE] = "лог: ложь",
	[TOKEN_LEFT_BRACKET] = "(",
	[TOKEN_RIGHT_BRACKET] = ")",
	[TOKEN_SEMICOLON] = ";",
	[TOKEN_STRING] = "строковый литерал",
	[TOKEN_ASSING] = "=",
	[TOKEN_EQ] = "==",
	[TOKEN_GREATER] = ">",
	[TOKEN_LESS] = "<",
	[TOKEN_GREATER_OR_EQ] = ">=",
	[TOKEN_LESS_OR_EQ] = "<=",
	[TOKEN_COLON] = ":",
	[TOKEN_COMMA] = ",",
	[TOKEN_ASTERISK] = "*",
	[TOKEN_SLASH] = "/",
	[TOKEN_PLUS] = "+",
	[TOKEN_MINUS] = "-",
	[TOKEN_EOF] = "конец_файла",
};

/*functions impl*/
static void
stack_init(Token_Stack *stack, size_t capacity)
{
	Code_Token *temp = malloc(capacity * sizeof(Code_Token));
	if (!temp)
		return; /* ошибка алокации( */

	stack->toks = temp;
	stack->size = 0;
	stack->capc = capacity;
}

static void
stack_push(Token_Stack *stack, Code_Token token)
{
	if (stack->capc <= stack->size) {
		Code_Token *temp =
			realloc(stack->toks, (int)(stack->capc * 2) * sizeof(Code_Token));
		if (!temp)
			return; /* ошибка реалокации */
		stack->toks = temp;
		stack->capc = stack->capc * 2;
	}
	stack->size += 1;
	stack->toks[stack->size - 1] = token;
}

static void
stack_free(Token_Stack *stack)
{
	free(stack->toks);
	stack->capc = 0;
	stack->size = 0;
}

static Token_Stack_Iter
stack_iter(Token_Stack *stack)
{
	return (Token_Stack_Iter){.current = stack->toks};
}

static int
stack_iter_has_next(Token_Stack_Iter *iter)
{
	return !(iter->current->type == TOKEN_EOF);
}

static void
stack_iter_next(Token_Stack_Iter *iter)
{
	if (stack_iter_has_next(iter))
		iter->current++;
}

static Code_Token *
stack_iter_peek(Token_Stack_Iter *iter)
{
	Code_Token *cur = iter->current;
	stack_iter_next(iter);
	Code_Token *next = iter->current;
	iter->current = cur;
	return next;
}

static void
stack_iter_check(
	Token_Stack_Iter *iter, Token_Type type, const char *path, utf8_string code
)
{
	if (iter->current->type == type)
		return;

	error_code_fmt(
		"Неожиданный токен: '%s'! Возможен токен: '%s'",
		(Err_Info){path, code, iter->current->line, iter->current->colm},
		Token_Names[iter->current->type], Token_Names[type]
	);
}

static void
stack_iter_accept(
	Token_Stack_Iter *iter, Token_Type type, const char *path, utf8_string code
)
{
	if (iter->current->type == type) {
		stack_iter_next(iter);
		return;
	}

	error_code_fmt(
		"Неожиданный токен: '%s'! Возможен токен: '%s'",
		(Err_Info){path, code, iter->current->line, iter->current->colm},
		Token_Names[iter->current->type], Token_Names[type]
	);
}

/* Возвращает номер Token_Type если это ключевое слово. Иначе -1 */
static unsigned int
is_keyword(const char *s)
{
	size_t n = sizeof(keywords) / sizeof(keywords[0]);
	for (size_t i = 0; i < n; ++i) {
		if (strcmp(keywords[i], s) == 0) {
			return i;
		}
	}
	return -1;
}

static int
is_ident_char(utf8_char ch)
{
	return (unicode_code_point(ch) >= 0x0410 &&	 /* А-Я */
			unicode_code_point(ch) <= 0x044F) || /* а-я */
		   unicode_code_point(ch) == 0x0401 ||	 /* Ё   */
		   unicode_code_point(ch) == 0x0451 ||	 /* ё   */
		   unicode_code_point(ch) == 0x005F;	 /* _   */
}

static Code_Token
create_token(Token_Type type, int line, int colm)
{
	return (Code_Token){
		.content = empty_owned_string(),
		.type = type,
		.line = line,
		.colm = colm
	};
}

static Code_Line
code_line(utf8_string code, int line)
{
	utf8_char_iter iter = make_utf8_char_iter(code);
	utf8_char ch;
	int current_line = 1;
	size_t start_index = 0;
	int tabs = 0;

	while (current_line < line) {
		ch = next_utf8_char(&iter);
		if (ch.byte_len == 0)
			return (Code_Line){make_utf8_string(""), tabs};
		if (unicode_code_point(ch) == 0x000A)
			current_line++;
		start_index += ch.byte_len;
	}

	size_t end_index = start_index;
	while ((ch = next_utf8_char(&iter)).byte_len > 0) {
		if (unicode_code_point(ch) == 0x000A)
			break;
		if (unicode_code_point(ch) == 0x0009) {
			tabs++;
			start_index++;
		}
		end_index += ch.byte_len;
	}
	return (Code_Line){
		slice_utf8_string(code, start_index, end_index - start_index), tabs
	};
}

static void
error_exit(const char *what, int exit_code)
{
	fprintf(
		stderr, "\x1B[%imошибка:\x1B[%im \x1B[%im%s\x1B[%im\n", 31, 0, 1, what,
		0
	);
	exit(exit_code);
}

static void
error_code(const char *what, Err_Info info)
{
	fprintf(
		stderr,
		"\x1B[%im%s:%zu:%zu \x1B[%imошибка:\x1B[%im "
		"\x1B[%im%s\x1B[%im\n|\n",
		1, info.path, info.line, info.colm, 31, 0, 1, what, 0
	);

	Code_Line problem_code = code_line(info.code, info.line);

	fprintf(
		stderr, "| %*zu: %.*s\n", 6, info.line, (int)problem_code.str.byte_len,
		problem_code.str.str
	);
	fprintf(stderr, "| %*s\n", 6 + (int)info.colm + 2 - problem_code.tabs, "^");

	exit(1);
}

static void
error_code_fmt(const char *what, Err_Info info, ...)
{
	char *fmt;
	va_list list;

	va_start(list, info);
	if (0 > vasprintf(&fmt, what, list))
		fmt = NULL;
	va_end(list);

	if (fmt) {
		error_code(fmt, info);
		free(fmt); /* лишнее? */
	} else {
		error_code(what, info);
	}
}

/*
 * TODO: ужасный лексер, нужно переделать
 */
static void
lexer_proc(Token_Stack *stack, utf8_string code, const char *fpath)
{
	stack_init(stack, 10);

	int line = 1;
	int character = 1;

	utf8_char_iter iter = make_utf8_char_iter(code);
	utf8_char ch;
	while ((ch = next_utf8_char(&iter)).byte_len > 0) {
		switch (unicode_code_point(ch)) {
		case '(': /* ( */
			stack_push(
				stack, create_token(TOKEN_LEFT_BRACKET, line, character)
			);
			break;
		case ')': /* ) */
			stack_push(
				stack, create_token(TOKEN_RIGHT_BRACKET, line, character)
			);
			break;
		case ';': /* ; */
			stack_push(stack, create_token(TOKEN_SEMICOLON, line, character));
			break;
		case ':': /* : */
			stack_push(stack, create_token(TOKEN_COLON, line, character));
			break;
		case ',': /* , */
			stack_push(stack, create_token(TOKEN_COMMA, line, character));
			break;
		case '+': /* + */
			stack_push(stack, create_token(TOKEN_PLUS, line, character));
			break;
		case '-': /* - */
			stack_push(stack, create_token(TOKEN_MINUS, line, character));
			break;
		case '*': /* * */
			stack_push(stack, create_token(TOKEN_ASTERISK, line, character));
			break;
		case '%': /* % */
			stack_push(stack, create_token(TOKEN_PERCENT, line, character));
			break;
		case '/': { /* or comment */
			if (unicode_code_point(peek_utf8_char(&iter)) == '/') {
				while (unicode_code_point(ch) != '\n' && ch.byte_len > 0) {
					ch = next_utf8_char(&iter);
					character += 1;
				}
				line += 1;
				character = 0;
				break;
			}
			stack_push(stack, create_token(TOKEN_SLASH, line, character));
			break;
		}
		case '=': /* = */
			if (unicode_code_point(peek_utf8_char(&iter)) == '=') {
				ch = next_utf8_char(&iter); // in 2 =
				character++;
				stack_push(stack, create_token(TOKEN_EQ, line, character));
				break;
			}
			stack_push(stack, create_token(TOKEN_ASSING, line, character));
			break;
		case '>': /* > or >= */
			if (unicode_code_point(peek_utf8_char(&iter)) == '=') {
				ch = next_utf8_char(&iter); // in 2 =
				character++;
				stack_push(
					stack, create_token(TOKEN_GREATER_OR_EQ, line, character)
				);
				break;
			}
			stack_push(stack, create_token(TOKEN_GREATER, line, character));
			break;
		case '<': /* < or <= */
			if (unicode_code_point(peek_utf8_char(&iter)) == '=') {
				ch = next_utf8_char(&iter); // in 2 =
				character++;
				stack_push(
					stack, create_token(TOKEN_LESS_OR_EQ, line, character)
				);
				break;
			}
			stack_push(stack, create_token(TOKEN_LESS, line, character));
			break;
		case '"': /* string */
		{
			utf8_char next = peek_utf8_char(&iter);
			if (unicode_code_point(next) == '"') {
				stack_push(
					stack, create_token(
							   TOKEN_STRING, line,
							   character
						   )
				);							// EMPTY STR
				ch = next_utf8_char(&iter); // TAKE "
				character++;
				break;
			}

			owned_utf8_string str = owned_string_with_capacity(20);
			while (((next = peek_utf8_char(&iter)).byte_len > 0) &&
				   unicode_code_point(next) != '"') {
				ch = next_utf8_char(&iter);
				character++;
				owned_string_push_back(&str, ch);
			}
			stack_push(
				stack, (Code_Token){
						   .content = str,
						   .type = TOKEN_STRING,
						   .line = line,
						   .colm = character
					   }
			);
			ch = next_utf8_char(&iter); // TAKE "
			character++;
			break;
		}
		case '\n': /* new line */
			line += 1;
			character = 0;
		case 0x000B: /* vertical tabulation */
		case 0x0009: /* tabulation          */
		case 0x000D: /* return              */
		case 0x0020: /* space               */
			break;
		default:
			if (is_ident_char(ch)) {
				owned_utf8_string str = owned_string_with_capacity(20);
				utf8_char next;

				owned_string_push_back(&str, ch);
				while ((next = peek_utf8_char(&iter)).byte_len > 0 &&
					   (is_ident_char(next) ||
						isdigit(unicode_code_point(next)))) {
					ch = next_utf8_char(&iter);
					owned_string_push_back(&str, ch);
					character++;
				}
				const int keyword_type = is_keyword(str.str);
				if (keyword_type < 0) {
					if (strcmp(str.str, "истина") == 0) {
						stack_push(
							stack,
							create_token(TOKEN_BOOL_TRUE, line, character)
						);
						free_owned_utf8_string(&str);
						break;
					}
					if (strcmp(str.str, "ложь") == 0) {
						stack_push(
							stack,
							create_token(TOKEN_BOOL_FALSE, line, character)
						);
						free_owned_utf8_string(&str);
						break;
					}
					/* воспринимаем как идентификатор */
					stack_push(
						stack, (Code_Token){
								   .content = str,
								   .type = TOKEN_IDENTIFIER,
								   .line = line,
								   .colm = character
							   }
					);
				} else {
					/* воспринимаем как ключ. слово*/
					stack_push(
						stack, (Code_Token){
								   .content = str,
								   .type = (Token_Type)keyword_type,
								   .line = line,
								   .colm = character
							   }
					);
				}

				break;
			}
			if (isdigit(unicode_code_point(ch))) {
				owned_utf8_string str = owned_string_with_capacity(6);
				utf8_char next;

				owned_string_push_back(&str, ch);
				while ((next = peek_utf8_char(&iter)).byte_len > 0 &&
					   isdigit(unicode_code_point(next))) {
					ch = next_utf8_char(&iter);
					owned_string_push_back(&str, ch);
					character++;
				}

				stack_push(
					stack, (Code_Token){
							   .content = str,
							   .type = TOKEN_INT,
							   .line = line,
							   .colm = character
						   }
				);
				break;
			}
			error_code(
				"Неизвестный символ", (Err_Info){fpath, code, line, character}
			);
			break;
		}
		character += 1;
	}

	stack_push(stack, create_token(TOKEN_EOF, line, character));
}

static int
is_file(const char *path)
{
	struct stat s;
	return (stat(path, &s) == 0) && (s.st_mode & S_IFREG);
}

static char *
read_file(const char *name)
{
	if (!is_file(name))
		return NULL;

	size_t size;
	FILE *f = fopen(name, "rb");
	if (!f)
		return NULL;

	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fseek(f, 0, SEEK_SET);

	char *buff = malloc(size + 1);
	fread(buff, 1, size, f);
	fclose(f);
	buff[size] = '\0';
	return buff;
}

static void
print_help_and_exit()
{
	printf("прк - Правда Компилятор.\n");
	printf("Компилятор для языка программирования 'правда'\n");
	printf("Использование: прк <файл>\n\n");
	printf(
		"Это свободное программное обеспечение, вы можете смотреть, "
		"изменять код.\n"
	);
	exit(1);
}

static void
print_token(Code_Token *token)
{
	printf(
		"Токен{тип = '%s', содержание = '%s'};\n", Token_Names[token->type],
		token->content.str
	);
}

static void
ast_node_print(Ast_Node *node, int level)
{
	if (node == NULL)
		return;

	switch (node->kind) {
	case AST_BLOCK: {
		struct AST_BLOCK data = node->as.AST_BLOCK;
		printf("%*sблок:\n", level * 4, " ");
		for (size_t i = 0; i < data.size; ++i)
			ast_node_print(data.block[i], level + 1);
		break;
	}
	case AST_NUMBER: {
		struct AST_NUMBER data = node->as.AST_NUMBER;
		printf("%*sчисло(%i)\n", level * 4, " ", data.value);
		break;
	}
	case AST_BOOLEAN: {
		struct AST_BOOLEAN data = node->as.AST_BOOLEAN;
		printf("%*sлогическое(%i)\n", level * 4, " ", data.value);
		break;
	}
	case AST_BINOP: {
		struct AST_BINOP data = node->as.AST_BINOP;
		printf("%*s%s: \n", level * 4, " ", Operator_Names[data.op_type]);
		ast_node_print(data.lhs, level + 1);
		ast_node_print(data.rhs, level + 1);
		break;
	}
	case AST_VAR_DEF: {
		struct AST_VAR_DEF data = node->as.AST_VAR_DEF;
		struct AST_TYPE type = data.type->as.AST_TYPE;
		if (type.type != TYPE_CUSTOM) {
			printf(
				"%*sпеременная(%s): %s\n", level * 4, " ",
				Type_Names[type.type], data.id.str
			);
		} else {
			printf(
				"%*sпеременная(%s(%s)): %s\n", level * 4, " ",
				Type_Names[type.type], type.id.str, data.id.str
			);
		}
		printf("%*sзначение: \n", (level + 1) * 4, " ");
		if (data.value == NULL) {
			printf("%*sнуль\n", (level + 2) * 4, " ");
		} else {
			ast_node_print(data.value, level + 2);
		}
		break;
	}
	case AST_RETURN: {
		struct AST_RETURN data = node->as.AST_RETURN;
		printf("%*sвозврат:\n", level * 4, " ");
		if (data.expr != NULL)
			ast_node_print(data.expr, level + 1);
		break;
	}
	case AST_STRING: {
		struct AST_STRING data = node->as.AST_STRING;
		if (data.value.str != NULL) {
			printf(
				"%*sстрковый литерал: '%s'\n", level * 4, " ", data.value.str
			);
		} else {
			printf("%*sнуль\n", level * 4, " ");
		}
		break;
	}
	case AST_TYPE: {
		struct AST_TYPE data = node->as.AST_TYPE;
		if (data.type == TYPE_CUSTOM) {
			printf("%*sпользовтельский(%s)\n", level * 4, " ", data.id.str);
		} else {
			printf("%*s%s\n", level * 4, " ", Type_Names[data.type]);
		}
		break;
	}
	case AST_FUN_CALL: {
		struct AST_FUN_CALL data = node->as.AST_FUN_CALL;
		printf("%*sвызов фн: '%s'\n", level * 4, " ", data.id.str);
		printf("%*sаргументы:\n", level * 4, " ");
		if (data.args_block->as.AST_BLOCK.size == 0) {
			printf("%*sнуль\n", (level + 1) * 4, " ");
		} else {
			ast_node_print(data.args_block, level + 1);
		}
		break;
	}
	case AST_VAR_REF: {
		struct AST_VAR_REF data = node->as.AST_VAR_REF;
		printf("%*sссылка на переменную: '%s'\n", level * 4, " ", data.id.str);
		break;
	}
	case AST_FUN: {
		struct AST_FUN data = node->as.AST_FUN;
		struct AST_BLOCK args = data.args->as.AST_BLOCK;
		printf("%*s функция: %s(", level * 4, " ", data.id.str);

		for (size_t i = 0; i < args.size; ++i) {
			struct AST_FUN_VAR var = args.block[i]->as.AST_FUN_VAR;
			printf(
				"%s: %s, ", var.id.str, Type_Names[var.type->as.AST_TYPE.type]
			);
		}
		printf("): %s\n", Type_Names[data.type->as.AST_TYPE.type]);
		printf("%*sтело:\n", (1 + level) * 4, " ");

		ast_node_print(data.body, level + 2);
		break;
	}
	case AST_VAR_REAS: {
		struct AST_VAR_REAS data = node->as.AST_VAR_REAS;
		printf("%*sприсваивание %s\n", level * 4, " ", data.id.str);
		printf("%*sзначение:\n", (1 + level) * 4, " ");

		ast_node_print(data.value, level + 1);
		break;
	}

	case AST_WHILE: {
		struct AST_WHILE data = node->as.AST_WHILE;

		printf("%*sпока:\n", level * 4, " ");
		ast_node_print(data.cond, level + 1);
		printf("%*sвыполняй:\n", (1 + level) * 4, " ");
		ast_node_print(data.body, level + 2);
		break;
	}

	case AST_CONDITION: {
		struct AST_CONDITION data = node->as.AST_CONDITION;
		printf(
			"%*sусловный блок(%s):\n", level * 4, " ", Cond_Names[data.kind]
		);
		printf("%*sусловие:\n", (1 + level) * 4, " ");
		ast_node_print(data.cond, level + 2);
		printf("%*sтело:\n", (1 + level) * 4, " ");
		ast_node_print(data.body, level + 2);

		if (data.elifs != NULL)
			ast_node_print(data.elifs, level + 1);
		if (data.else_!= NULL)
			ast_node_print(data.else_, level + 1);
		break;
	}
	case AST_FUN_VAR: // обработанно в AST_FUN
		break;
	}
}

static Ast_Node *
ast_node_new(Ast_Node node)
{
	Ast_Node *ptr = malloc(sizeof(Ast_Node));
	if (ptr)
		*ptr = node;
	return ptr;
}

static void
ast_node_block(Ast_Node *block, size_t capacity)
{
	Ast_Node **tmp = malloc(sizeof(Ast_Node) * capacity);
	if (!tmp)
		return;

	block->kind = AST_BLOCK;
	block->as.AST_BLOCK.block = tmp;
	block->as.AST_BLOCK.size = 0;
	block->as.AST_BLOCK.capc = capacity;
}

static void
ast_node_block_push_back(Ast_Node *block, Ast_Node *node)
{
	if (block->as.AST_BLOCK.capc <= block->as.AST_BLOCK.size) {
		Ast_Node **tmp = realloc(
			block->as.AST_BLOCK.block,
			block->as.AST_BLOCK.capc * sizeof(Ast_Node) * 2
		);
		if (!tmp)
			return;
		block->as.AST_BLOCK.block = tmp;
		block->as.AST_BLOCK.capc *= 2;
	}
	block->as.AST_BLOCK.size += 1;
	block->as.AST_BLOCK.block[block->as.AST_BLOCK.size - 1] = node;
}

static Ast_Node *
parser_proc(Token_Stack *tokens, const char *path, utf8_string code)
{
	Token_Stack_Iter iter = stack_iter(tokens);
	return parser_parse_block(&iter, path, code, 0);
}

static int
is_operator(Token_Type type)
{
	return type == TOKEN_PLUS || type == TOKEN_MINUS ||
		   type == TOKEN_ASTERISK || type == TOKEN_SLASH ||
		   type == TOKEN_KEYWORD_AND || type == TOKEN_KEYWORD_OR ||
		   type == TOKEN_EQ || type == TOKEN_GREATER ||
		   type == TOKEN_GREATER_OR_EQ || type == TOKEN_LESS ||
		   type == TOKEN_LESS_OR_EQ || type == TOKEN_PERCENT;
}

static Ast_Node *
new_node_from_operator(Ast_Node *lhs, Ast_Node *rhs, Code_Token *tok)
{
	switch (tok->type) {
	case TOKEN_PLUS:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_ADD, lhs, rhs);
	case TOKEN_MINUS:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_SUB, lhs, rhs);
	case TOKEN_ASTERISK:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_MULT, lhs, rhs);
	case TOKEN_SLASH:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_DIV, lhs, rhs);
	case TOKEN_KEYWORD_AND:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_AND, lhs, rhs);
	case TOKEN_KEYWORD_OR:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_OR, lhs, rhs);
	case TOKEN_EQ:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_EQ, lhs, rhs);
	case TOKEN_GREATER:
		return AST_NODE_NEW(
			AST_BINOP, tok->line, tok->colm, OP_GREATER, lhs, rhs
		);
	case TOKEN_LESS:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_LESS, lhs, rhs);
	case TOKEN_LESS_OR_EQ:
		return AST_NODE_NEW(
			AST_BINOP, tok->line, tok->colm, OP_LESS_OR_EQ, lhs, rhs
		);
	case TOKEN_GREATER_OR_EQ:
		return AST_NODE_NEW(
			AST_BINOP, tok->line, tok->colm, OP_GR_OR_EQ, lhs, rhs
		);
	case TOKEN_PERCENT:
		return AST_NODE_NEW(AST_BINOP, tok->line, tok->colm, OP_MOD, lhs, rhs);

	default:
		error_exit("new_node_from_operator: Не известный тип токена!", 1);
		return NULL; // никогда не произойдет
		break;
	}
}

static int
l_binding_power(Token_Type type)
{
	int res = 100;
	switch (type) {
	case TOKEN_KEYWORD_OR:
		res -= 8;
		break;
	case TOKEN_KEYWORD_AND:
		res -= 7;
		break;
	case TOKEN_EQ:			  /* FALL THROUGH */
	case TOKEN_LESS_OR_EQ:	  /* FALL THROUGH */
	case TOKEN_GREATER_OR_EQ: /* FALL THROUGH */
	case TOKEN_GREATER:		  /* FALL THROUGH */
	case TOKEN_LESS:
		res -= 6;
		break;
	case TOKEN_PLUS: /* FALL THROUGH */
	case TOKEN_MINUS:
		res -= 2;
		break;
	case TOKEN_ASTERISK: /* FALL THROUGH */
	case TOKEN_SLASH:
	case TOKEN_PERCENT:
		res -= 1;
		break;
	default:
		fprintf(stderr, "Оператор не распознан: %s\n", Token_Names[type]);
		break;
	}
	return res;
}

static int
r_binding_power(Token_Type type)
{
	int res = 100;
	switch (type) {
	case TOKEN_KEYWORD_OR:
		res -= 8;
		break;
	case TOKEN_KEYWORD_AND:
		res -= 7;
		break;
	case TOKEN_EQ:			  /* FALL THROUGH */
	case TOKEN_LESS_OR_EQ:	  /* FALL THROUGH */
	case TOKEN_GREATER_OR_EQ: /* FALL THROUGH */
	case TOKEN_GREATER:		  /* FALL THROUGH */
	case TOKEN_LESS:
		res -= 6;
		break;
	case TOKEN_PLUS: /* FALL THROUGH */
	case TOKEN_MINUS:
		res -= 4;
		break;
	case TOKEN_ASTERISK: /* FALL THROUGH */
	case TOKEN_SLASH:
	case TOKEN_PERCENT:
		res -= 2; // highest priority
		break;
	default:
		fprintf(stderr, "Оператор не распознан: %s\n", Token_Names[type]);
		break;
	}
	return res;
}

/* Pratt (pratt) parsing */
static Ast_Node *
parser_parse_expr(
	int min_bp, Token_Stack_Iter *iter, const char *path, utf8_string code
)
{

	Ast_Node *lhs = NULL;

	switch (iter->current->type) {
	case TOKEN_IDENTIFIER:
		lhs = parser_parse_id(iter, path, code);
		break;
	case TOKEN_INT:
		lhs = AST_NODE_NEW(
			AST_NUMBER, iter->current->line, iter->current->colm,
			atoi(iter->current->content.str)
		);
		break;
	case TOKEN_LEFT_BRACKET:
		stack_iter_next(iter);
		lhs = parser_parse_expr(0, iter, path, code);
		stack_iter_next(iter);
		stack_iter_check(iter, TOKEN_RIGHT_BRACKET, path, code);
		break;
	case TOKEN_BOOL_FALSE: /* FALL THROUGH*/
	case TOKEN_BOOL_TRUE:
		lhs = AST_NODE_NEW(
			AST_BOOLEAN, iter->current->line, iter->current->colm,
			iter->current->type == TOKEN_BOOL_TRUE ? true : false
		);
		break;
	default:
		error_code(
			"Неправильное выражение.",
			(Err_Info){path, code, iter->current->line, iter->current->colm}
		);
		break;
	}

	while (1) {
		Code_Token *tok = stack_iter_peek(iter);
		if (tok->type == TOKEN_EOF || tok->type == TOKEN_SEMICOLON)
			break;
		if (!is_operator(tok->type))
			break;

		//      1                          2
		int lbp = l_binding_power(tok->type), rbp = r_binding_power(tok->type);
		if (lbp < min_bp) {
			break;
		}
		stack_iter_next(iter); // operator
		stack_iter_next(iter); // const

		Ast_Node *rhs = parser_parse_expr(rbp, iter, path, code);

		lhs = new_node_from_operator(lhs, rhs, tok);
	}

	return lhs;
}

static Ast_Node *
parser_parse_str(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_check(iter, TOKEN_STRING, path, code);
	return AST_NODE_NEW(
		AST_STRING, iter->current->line, iter->current->colm,
		iter->current->content
	);
}

static Ast_Node *
parser_parse_ret(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	Ast_Node *result = NULL;
	stack_iter_check(iter, TOKEN_KEYWORD_RETURN, path, code);

	if (stack_iter_peek(iter)->type != TOKEN_SEMICOLON) {
		stack_iter_accept(iter, TOKEN_KEYWORD_RETURN, path, code);
		result = parser_parse_expr(0, iter, path, code);
	}

	return AST_NODE_NEW(
		AST_RETURN, iter->current->line, iter->current->colm, result
	);
}

static Ast_Node *
parser_parse_type(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);
	owned_utf8_string type = iter->current->content;

	if (strcmp(type.str, "цел") == 0 || strcmp(type.str, "цел32") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_INT_32,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "цел8") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_INT_8,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "цел16") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_INT_16,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "нат") == 0 || strcmp(type.str, "нат32") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_UINT_32,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "нат16") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_UINT_16,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "нат8") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_UINT_8,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "лог") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_BOOLEAN,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "строка") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_STRING,
			empty_owned_string()
		);
	} else if (strcmp(type.str, "ничего") == 0) {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_VOID,
			empty_owned_string()
		);
	} else {
		return AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_CUSTOM,
			type
		);
	}
}

// СДЕЛАТЬ: авто-вывод типов
static Ast_Node *
parser_parse_let(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	Ast_Node *type = NULL;
	Ast_Node *value = NULL;
	owned_utf8_string id = empty_owned_string();

	stack_iter_accept(iter, TOKEN_KEYWORD_LET, path, code);
	stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);

	id = iter->current->content;

	stack_iter_next(iter);
	stack_iter_accept(iter, TOKEN_COLON, path, code);

	if (iter->current->type == TOKEN_IDENTIFIER) {
		type = parser_parse_type(iter, path, code);
		stack_iter_next(iter);
	} else {
		type = AST_NODE_NEW(
			AST_TYPE, iter->current->line, iter->current->colm, TYPE_AUTO,
			empty_owned_string()
		);
	}

	stack_iter_accept(iter, TOKEN_ASSING, path, code);

	value = parser_parse_val(iter, path, code);
	return AST_NODE_NEW(
		AST_VAR_DEF, iter->current->line, iter->current->colm, id, type, value
	);
}

static Ast_Node *
parser_parse_reassing(
	Token_Stack_Iter *iter, const char *path, utf8_string code
)
{
	stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);
	owned_utf8_string id = iter->current->content;

	stack_iter_accept(iter, TOKEN_IDENTIFIER, path, code);
	stack_iter_accept(iter, TOKEN_ASSING, path, code);

	Ast_Node *value = parser_parse_expr(0, iter, path, code);
	return AST_NODE_NEW(
		AST_VAR_REAS, iter->current->line, iter->current->colm, id, value
	);
}

static Ast_Node *
parser_parse_id(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);

	Token_Type next_type = stack_iter_peek(iter)->type;
	if (next_type == TOKEN_LEFT_BRACKET) {
		return parser_parse_fcall(iter, path, code);
	} else if (next_type == TOKEN_ASSING) {
		return parser_parse_reassing(iter, path, code);
	} else {
		return AST_NODE_NEW(
			AST_VAR_REF, iter->current->line, iter->current->colm,
			iter->current->content
		);
	}
}

static Ast_Node *
parser_parse_val(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	switch (iter->current->type) {
	case TOKEN_STRING:
		return AST_NODE_NEW(
			AST_STRING, iter->current->line, iter->current->colm,
			iter->current->content
		);
	case TOKEN_INT: /* FALL THROUGH */
	case TOKEN_IDENTIFIER:
		return parser_parse_expr(0, iter, path, code);
	default:
		error_code_fmt(
			"Невозможно вывести тип из: '%s'",
			(Err_Info){path, code, iter->current->line, iter->current->colm},
			Token_Names[iter->current->type]
		);
		return NULL;
	}
}

static Ast_Node *
parser_parse_args(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_check(iter, TOKEN_LEFT_BRACKET, path, code);
	Ast_Node *res =
		AST_NODE_NEW(AST_BLOCK, iter->current->line, iter->current->colm, 0);
	ast_node_block(res, 1);

	stack_iter_next(iter);

	while (iter->current->type != TOKEN_RIGHT_BRACKET) {
		ast_node_block_push_back(res, parser_parse_val(iter, path, code));
		stack_iter_next(iter);

		if (iter->current->type != TOKEN_RIGHT_BRACKET)
			stack_iter_accept(iter, TOKEN_COMMA, path, code);
	}

	return res;
}

static Ast_Node *
parser_parse_fcall(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);
	owned_utf8_string id = iter->current->content;
	stack_iter_next(iter);

	stack_iter_check(iter, TOKEN_LEFT_BRACKET, path, code);
	Ast_Node *args = parser_parse_args(iter, path, code);
	//	stack_iter_accept(iter, TOKEN_RIGHT_BRACKET, path, code);

	return AST_NODE_NEW(
		AST_FUN_CALL, iter->current->line, iter->current->colm, id, args
	);
}

static Ast_Node *
parser_parse_fargs(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_accept(iter, TOKEN_LEFT_BRACKET, path, code);

	Ast_Node *args =
		AST_NODE_NEW(AST_BLOCK, iter->current->line, iter->current->colm, 0);
	ast_node_block(args, 1);

	while (iter->current->type != TOKEN_RIGHT_BRACKET) {
		stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);
		owned_utf8_string id = iter->current->content;

		stack_iter_next(iter);
		stack_iter_accept(iter, TOKEN_COLON, path, code);

		Ast_Node *type = parser_parse_type(iter, path, code);

		ast_node_block_push_back(
			args,
			AST_NODE_NEW(
				AST_FUN_VAR, iter->current->line, iter->current->colm, id, type
			)
		);
		stack_iter_next(iter);

		if (iter->current->type != TOKEN_RIGHT_BRACKET)
			stack_iter_accept(iter, TOKEN_COMMA, path, code);
	}
	return args;
}

static int
is_end_of_block(Token_Type type, Block_End_Keyword keywords)
{
	switch (type) {
	case TOKEN_KEYWORD_END:
		return keywords & BLOCK_END_KEYWORD_END;

	case TOKEN_KEYWORD_ELIF:
		return keywords & BLOCK_END_KEYWORD_ELIF;

	case TOKEN_KEYWORD_ELSE:
		return keywords & BLOCK_END_KEYWORD_ELSE;

	case TOKEN_EOF:
		return 1;

	default:
		return 0;
	}
}

static Ast_Node *
parser_parse_block(
	Token_Stack_Iter *iter, const char *path, utf8_string code,
	Block_End_Keyword end_keywords
)
{
	Ast_Node *block =
		AST_NODE_NEW(AST_BLOCK, iter->current->line, iter->current->colm, 0);
	ast_node_block(block, 1);

	while (!is_end_of_block(iter->current->type, end_keywords)) {

		switch (iter->current->type) {
		case TOKEN_KEYWORD_LET: {
			ast_node_block_push_back(block, parser_parse_let(iter, path, code));
			stack_iter_next(iter);
			stack_iter_accept(iter, TOKEN_SEMICOLON, path, code);
			break;
		}
		case TOKEN_KEYWORD_RETURN: {
			ast_node_block_push_back(block, parser_parse_ret(iter, path, code));
			stack_iter_next(iter);
			stack_iter_accept(iter, TOKEN_SEMICOLON, path, code);
			break;
		}
		case TOKEN_IDENTIFIER: {
			ast_node_block_push_back(block, parser_parse_id(iter, path, code));
			stack_iter_next(iter);
			stack_iter_accept(iter, TOKEN_SEMICOLON, path, code);
			break;
		}
		case TOKEN_KEYWORD_WHILE: {
			ast_node_block_push_back(
				block, parser_parse_while(iter, path, code)
			);
			stack_iter_accept(iter, TOKEN_KEYWORD_END, path, code);
			break;
		}

		case TOKEN_KEYWORD_FN: {
			ast_node_block_push_back(
				block, parser_parse_func(iter, path, code)
			);
			stack_iter_accept(iter, TOKEN_KEYWORD_END, path, code);
			break;
		}

		case TOKEN_KEYWORD_THEN: {
			stack_iter_next(iter);
			ast_node_block_push_back(
				block,
				parser_parse_block(iter, path, code, BLOCK_END_KEYWORD_END)
			);
			stack_iter_accept(iter, TOKEN_KEYWORD_END, path, code);
			break;
		}

		case TOKEN_KEYWORD_IF:
			ast_node_block_push_back(block, parser_parse_if(iter, path, code));
			stack_iter_accept(iter, TOKEN_KEYWORD_END, path, code);
			break;

		default: {
			error_code_fmt(
				"Неизвестный токен в блоке кода: %s",
				(Err_Info){
					path, code, iter->current->line, iter->current->colm
				},
				Token_Names[iter->current->type]
			);
			break;
		}
		}
	}
	return block;
}

static void
parser_parse_elifs(
	Ast_Node *elifs, Token_Stack_Iter *iter, const char *path, utf8_string code
)
{
	stack_iter_accept(iter, TOKEN_KEYWORD_ELIF, path, code);
	Ast_Node *cond = parser_parse_expr(0, iter, path, code);
	stack_iter_next(iter);
	stack_iter_accept(iter, TOKEN_KEYWORD_THEN, path, code);
	Ast_Node *body = parser_parse_block(
		iter, path, code,
		BLOCK_END_KEYWORD_END | BLOCK_END_KEYWORD_ELIF | BLOCK_END_KEYWORD_ELSE
	);

	ast_node_block_push_back(
		elifs, AST_NODE_NEW(
				   AST_CONDITION, iter->current->line, iter->current->colm,
				   COND_ELIF, cond, body, NULL, NULL
			   )
	);

	switch (iter->current->type) {
	case TOKEN_KEYWORD_ELSE: /* FALL THROUGH */
	case TOKEN_KEYWORD_END:
		break;

	case TOKEN_KEYWORD_ELIF:
		parser_parse_elifs(elifs, iter, path, code);
		break;

	default:
		error_code_fmt(
			"Ожидалось завершение цепочки выражений 'ежели'"
			" С помощью 'конец' или 'иначе', а полученно: '%s'",
			(Err_Info){path, code, iter->current->line, iter->current->colm},
			Token_Names[iter->current->type]
		);
	}
}

static void
parser_parse_else(
	Ast_Node **else_, Token_Stack_Iter *iter, const char *path, utf8_string code
)
{
	stack_iter_accept(iter, TOKEN_KEYWORD_ELSE, path, code);
	Ast_Node *elbody =
		parser_parse_block(iter, path, code, BLOCK_END_KEYWORD_END);
	*else_ = AST_NODE_NEW(
		AST_CONDITION, iter->current->line, iter->current->colm, COND_ELSE,
		NULL, elbody, NULL, NULL
	);
}

static Ast_Node *
parser_parse_if(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_accept(iter, TOKEN_KEYWORD_IF, path, code);
	Ast_Node *cond = parser_parse_expr(0, iter, path, code);
	stack_iter_next(iter);

	stack_iter_accept(iter, TOKEN_KEYWORD_THEN, path, code);
	Ast_Node *body = parser_parse_block(
		iter, path, code,
		BLOCK_END_KEYWORD_END | BLOCK_END_KEYWORD_ELIF | BLOCK_END_KEYWORD_ELSE
	);

	Ast_Node *else_ = NULL;
	Ast_Node *elifs =
		AST_NODE_NEW(AST_BLOCK, iter->current->line, iter->current->colm, 0);
	ast_node_block(elifs, 1);

	switch (iter->current->type) {
	case TOKEN_KEYWORD_ELIF:
		parser_parse_elifs(elifs, iter, path, code);
		if (iter->current->type == TOKEN_KEYWORD_ELSE)
			parser_parse_else(&else_, iter, path, code);
		break;

	case TOKEN_KEYWORD_ELSE:
		parser_parse_else(&else_, iter, path, code);
		break;

	default:
		stack_iter_check(iter, TOKEN_KEYWORD_END, path, code);
		break;
	}

	return AST_NODE_NEW(
		AST_CONDITION, iter->current->line, iter->current->colm, COND_IF, cond,
		body, elifs, else_
	);
}

static Ast_Node *
parser_parse_while(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_accept(iter, TOKEN_KEYWORD_WHILE, path, code);
	Ast_Node *cond = parser_parse_expr(0, iter, path, code);
	stack_iter_next(iter);

	stack_iter_accept(iter, TOKEN_KEYWORD_THEN, path, code);
	Ast_Node *body =
		parser_parse_block(iter, path, code, BLOCK_END_KEYWORD_END);

	return AST_NODE_NEW(
		AST_WHILE, iter->current->line, iter->current->colm, cond, body
	);
}

static Ast_Node *
parser_parse_func(Token_Stack_Iter *iter, const char *path, utf8_string code)
{
	stack_iter_accept(iter, TOKEN_KEYWORD_FN, path, code);
	stack_iter_check(iter, TOKEN_IDENTIFIER, path, code);

	owned_utf8_string id = iter->current->content;
	stack_iter_next(iter);
	Ast_Node *args = parser_parse_fargs(iter, path, code);
	stack_iter_accept(iter, TOKEN_RIGHT_BRACKET, path, code);
	stack_iter_accept(iter, TOKEN_COLON, path, code);

	Ast_Node *type = parser_parse_type(iter, path, code);
	stack_iter_accept(iter, TOKEN_IDENTIFIER, path, code);

	Ast_Node *body =
		parser_parse_block(iter, path, code, BLOCK_END_KEYWORD_END);

	return AST_NODE_NEW(
		AST_FUN, iter->current->line, iter->current->colm, id, type, args, body
	);
}

static void
ast_node_free(Ast_Node *node)
{
	if (node == NULL)
		return;

	switch (node->kind) {
	case AST_BLOCK: {
		struct AST_BLOCK data = node->as.AST_BLOCK;
		for (size_t i = 0; i < data.size; ++i)
			ast_node_free(data.block[i]);
		free(data.block);
		data.block = NULL;
		data.size = 0;
		data.capc = 0;
		break;
	}
	case AST_BINOP: {
		struct AST_BINOP data = node->as.AST_BINOP;
		ast_node_free(data.lhs);
		ast_node_free(data.rhs);
		break;
	}
	case AST_VAR_DEF: {
		struct AST_VAR_DEF data = node->as.AST_VAR_DEF;
		free_owned_utf8_string(&data.id);
		ast_node_free(data.type);
		ast_node_free(data.value);
		break;
	}
	case AST_RETURN: {
		struct AST_RETURN data = node->as.AST_RETURN;
		ast_node_free(data.expr);
		break;
	}
	case AST_STRING: {
		struct AST_STRING data = node->as.AST_STRING;
		free_owned_utf8_string(&data.value);
		break;
	}
	case AST_TYPE: {
		struct AST_TYPE data = node->as.AST_TYPE;
		free_owned_utf8_string(&data.id);
		break;
	}
	case AST_FUN_CALL: {
		struct AST_FUN_CALL data = node->as.AST_FUN_CALL;
		free_owned_utf8_string(&data.id);
		ast_node_free(data.args_block);
		break;
	}
	case AST_VAR_REF: {
		struct AST_VAR_REF data = node->as.AST_VAR_REF;
		free_owned_utf8_string(&data.id);
		break;
	}
	case AST_FUN: {
		struct AST_FUN data = node->as.AST_FUN;
		free_owned_utf8_string(&data.id);
		ast_node_free(data.type);
		ast_node_free(data.args);
		ast_node_free(data.body);
		break;
	}
	case AST_FUN_VAR: {
		struct AST_FUN_VAR data = node->as.AST_FUN_VAR;
		free_owned_utf8_string(&data.id);
		ast_node_free(data.type);
		break;
	}
	case AST_VAR_REAS: {
		struct AST_VAR_REAS data = node->as.AST_VAR_REAS;
		free_owned_utf8_string(&data.id);
		ast_node_free(data.value);
		break;
	}
	case AST_WHILE: {
		struct AST_WHILE data = node->as.AST_WHILE;
		ast_node_free(data.cond);
		ast_node_free(data.body);
		break;
	}

	case AST_CONDITION: {
		struct AST_CONDITION data = node->as.AST_CONDITION;
		ast_node_free(data.cond);
		ast_node_free(data.body);
		ast_node_free(data.elifs);
		ast_node_free(data.else_);
		break;
	}

	case AST_NUMBER: /* FALL THROUGH */
	case AST_BOOLEAN:
		break;
	};
	free(node);
	node = NULL;
}

static void
scope_print(Scope *scope, int level)
{
	for (size_t i = 0; i < scope->size; ++i) {
		printf(
			"%*s%s: %s\n", level * 4, " ", scope->data[i].name.str,
			Type_Names[scope->data[i].type]
		);
	}
}

static Scope *
analyze(Ast_Node *root, const char *path, utf8_string code)
{
	Scope *parent = malloc(sizeof(Scope));
	parent->size = 0;
	parent->capc = 0;
	parent->data = NULL;
	parent->parent = NULL;

	struct AST_BLOCK block = root->as.AST_BLOCK;
	for (size_t i = 0; i < block.size; ++i) {
		switch (block.block[i]->kind) {
		case AST_VAR_DEF: {
			struct AST_VAR_DEF data = block.block[i]->as.AST_VAR_DEF;
			struct AST_TYPE type = data.type->as.AST_TYPE;
			Scope_Variable var = (Scope_Variable){data.id, type.type};
			DA_PUSH_BACK(parent, var);
			break;
		};
		default: {
			break;
		};
		}
	}
	return parent;
}

int
main(int argc, char **argv)
{
	if (argc < 2)
		print_help_and_exit();

	for (int i = 1; i < argc; ++i) {
		owned_utf8_string code = make_utf8_string_lossy(read_file(argv[i]));
		if (code.str == NULL)
			error_exit(
				"Неудалось открыть файл , возможно, "
				"его не существует или это директория.",
				1
			);

		printf("Код:\n%s\n", code.str);

		Token_Stack stack = {0};
		lexer_proc(&stack, as_utf8_string(&code), argv[i]);

		//		for (size_t i = 0; i < stack.size; ++i) {
		//			print_token(&stack.toks[i]);
		//		}
		printf("\n");

		Ast_Node *ast = parser_proc(&stack, argv[i], as_utf8_string(&code));
		printf("программа:\n");
		ast_node_print(ast, 0);

		Scope *scope = analyze(ast, argv[i], as_utf8_string(&code));

		printf("\nпеременные:\n");
		scope_print(scope, 0);

		DA_FREE(scope);
		free(scope);
		free_owned_utf8_string(&code);
		ast_node_free(ast);
		stack_free(&stack);
	}
	return EXIT_SUCCESS;
}
