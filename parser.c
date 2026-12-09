// <parser.c>::

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tokens.h>
#include <lexer.h>
#include <symtab.h>
#include <keywords.h>
#include <parser.h>

// Expression type and symbol reference
typedef struct {
	enum ValueType type;
	int place;
} EXPR;

// Parser state
int lookahead;
int syn_errors, sem_errors;
static int loopcount = 1;
static int level, scope_start;
static int current_function = -1;
static int stack_depth;

static EXPR expr(void);
static void stmt(void);
static void stmtlist(void);
static void block(int label, int slots);

// Error diagnostics
static void syntax(const char *message)
{
	if (lookahead == EOF && syn_errors) return; // Avoid repeated EOF diagnostics
	fprintf(stderr, "line %d: %s\n", line, message);
	syn_errors++;
}

static void semantic(const char *format, ...)
{
	va_list args;
	fprintf(stderr, "line %d: ", line);
	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
	fputc('\n', stderr);
	sem_errors++;
}

// Token advancement
static void advance(void)
{
	do {
		lookahead = gettoken(source);
	} while (lookahead == BADTOKEN); // The lexer already reported these errors
}

// Statement boundaries and recovery tokens
static int starts_stmt(void)
{
	return lookahead == ID || lookahead == BEGIN || lookahead == IF ||
	       lookahead == WHILE || lookahead == REPEAT;
}

static int stmt_end(void)
{
	return lookahead == END || lookahead == UNTIL || lookahead == ELSE ||
	       lookahead == '.' || lookahead == EOF;
}

static int sync_token(void)
{
	return stmt_end() || starts_stmt() || lookahead == ';' || lookahead == ',' ||
	       lookahead == ')' || lookahead == ':' || lookahead == THEN ||
	       lookahead == DO || lookahead == VAR || lookahead == PROCEDURE ||
	       lookahead == FUNCTION;
}

static const char *token_name(int token)
{
	static char punctuation[4];

	if (token >= BEGIN && token <= END) return keywordlist[token - BEGIN];
	if (token == ID) return "identifier";
	if (token == EOF) return "end of file";
	if (token >= 32 && token < 127) {
		snprintf(punctuation, sizeof punctuation, "'%c'", token);
		return punctuation;
	}
	return "token";
}

// Token matching and synchronization
void match(int required)
{
	if (lookahead != required) {
		char message[80];
		snprintf(message, sizeof message, "expected %s", token_name(required));
		syntax(message);
		while (lookahead != required && !sync_token()) advance(); // Skip to a safe grammar boundary
	}
	if (lookahead == required) advance();
}

// Scoped declaration and duplicate checks
static int declare(enum ObjectType category)
{
	int index = symtab_lookup(lexeme);
	if ((index >= scope_start) || (index >= 0 && index == current_function)) { // Reject duplicates but allow outer names to be shadowed
		semantic("redeclaration of '%s'", lexeme);
		return -1;
	}

	index = symtab_append(lexeme);
	if (index < 0) {
		semantic("symbol table is full");
		return -1;
	}
	symtab[index].category = category;
	symtab[index].level = level;
	return index;
}

// Visible identifier lookup
static int lookup(void)
{
	int index = symtab_lookup(lexeme);
	if (index < 0) semantic("undeclared identifier '%s'", lexeme);
	return index;
}

// Identifier lists
static void idlist(enum ObjectType category)
{
	do {
		if (lookahead == ID && category != HEADER_NAME) declare(category);
		match(ID);
		if (lookahead != ',') break;
		match(',');
	} while (1);
}

// Type token mapping
static enum ValueType type(void)
{
	enum ValueType result;

	switch (lookahead) {
	case INTEGER: result = INT32; break;
	case REAL: result = FLT32; break;
	case DOUBLE: result = FLT64; break;
	case BOOLEAN: result = BOOL; break;
	default:
		syntax("expected a type");
		if (!sync_token()) advance();
		return INVALID;
	}

	match(lookahead);
	return result;
}

// Formal parameters and passing modes
static void parmlist(int routine)
{
	if (lookahead == '(') {
		match('(');
		if (lookahead != ')') {
			for (;;) {
				enum ObjectType category = PARAMETER;
				if (lookahead == VAR) {
					match(VAR);
					category = REFERENCE;
				}

				int first = symtab_nextentry;
				idlist(category);
				match(':');
				enum ValueType declared_type = type();
				for (int i = first; i < symtab_nextentry; i++) symtab[i].type = declared_type;
				if (lookahead != ';') break;
				match(';');
			}
		}
		match(')');
	}

	// Parameter signature
	int count = symtab_nextentry - scope_start; // Only parameters belong to the new scope so far
	if (routine >= 0 && count > 0) {
		PARAMETER_TYPE *parameters = malloc((size_t)count * sizeof *parameters);
		if (!parameters) {
			semantic("cannot allocate parameter list");
		} else {
			symtab[routine].parameters = parameters;
			symtab[routine].parameter_count = count;
			for (int i = 0; i < count; i++) {
				SYMTAB *parameter = &symtab[scope_start + i];
				parameters[i] = (PARAMETER_TYPE){parameter->type, parameter->category == REFERENCE};
			}
		}
	}

	// Arguments precede the static link on the stack.
	for (int i = 0; i < count; i++) {
		symtab[scope_start + i].offset = 24 + 8 * (count - 1 - i); // Reverse push order after the static link
	}
}

// Subprogram declaration and lexical scope
static void subprogram(void)
{
	int is_function = lookahead == FUNCTION;
	match(lookahead);

	int label = loopcount++;
	int routine = lookahead == ID ? declare(is_function ? FUNCTION_NAME : PROCEDURE_NAME) : -1;
	if (routine >= 0) symtab[routine].label = label;
	match(ID);

	// Enter the nested scope
	int enclosing_start = scope_start;
	int enclosing_function = current_function;
	scope_start = symtab_nextentry; // Mark the first symbol of this scope
	current_function = is_function ? routine : -1;
	level++;

	parmlist(routine);
	if (is_function) {
		match(':');
		enum ValueType result = type();
		if (routine >= 0) {
			symtab[routine].type = result;
			symtab[routine].offset = -8; // Reserve the function result slot
		}
	}
	match(';');
	block(label, is_function);
	match(';');

	// Restore the enclosing scope
	symtab_release(scope_start);
	level--;
	scope_start = enclosing_start;
	current_function = enclosing_function;
}

// Block declarations and code generation
static void block(int label, int slots)
{
	if (lookahead == VAR) {
		match(VAR);
		do {
			int first = symtab_nextentry;
			idlist(VARIABLE);
			match(':');
			enum ValueType declared_type = type();
			for (int i = first; i < symtab_nextentry; i++) {
				symtab[i].type = declared_type;
				// Local slots or global storage
				if (level) {
					symtab[i].offset = -8 * ++slots; // Allocate an eight-byte local slot
				} else {
					int size = declared_type == FLT64 ? 8 : 4;
					fprintf(output, "\t.bss\n\t.balign %d\n\t.globl mypas_global_%s\n"
					        "mypas_global_%s:\n\t.zero %d\n",
					        size, symtab[i].name, symtab[i].name, size);
				}
			}
			match(';');
		} while (lookahead == ID);
	}

	while (lookahead == PROCEDURE || lookahead == FUNCTION) subprogram();

	// Aligned stack frame and prologue
	int frame_size = (slots * 8 + 15) / 16 * 16; // Round up to a 16-byte boundary
	fputs("\t.text\n", output);
	if (label) fprintf(output, ".P%d:\n", label);
	else fputs("\t.globl main\nmain:\n", output);

	fputs("\tpushq %rbp\n\tmovq %rsp, %rbp\n", output);
	if (frame_size) fprintf(output, "\tsubq $%d, %%rsp\n", frame_size);
	for (int i = 1; i <= slots; i++) fprintf(output, "\tmovq $0, %d(%%rbp)\n", -8 * i);

	match(BEGIN);
	stmtlist();
	match(END);

	// Function result and epilogue
	if (current_function >= 0) {
		const char *load = symtab[current_function].type == FLT64 ? "movq -8(%rbp), %rax"
		                                                         : "movl -8(%rbp), %eax";
		fprintf(output, "\t%s\n", load);
	} else {
		fputs("\txorl %eax, %eax\n", output);
	}
	fputs("\tleave\n\tret\n", output);
}

// Program entry point
void program(void)
{
	advance();
	match(PROGRAM);
	match(ID);
	match('(');
	idlist(HEADER_NAME);
	match(')');
	match(';');
	block(0, 0);

	// The final dot ends the source program.
	if (lookahead != '.') match('.'); // Ignore text after the final dot
	fputs("\t.section .note.GNU-stack,\"\",@progbits\n", output);
	symtab_release(0);
}

// Numeric types and assignment compatibility
static int numeric(enum ValueType value_type)
{
	return value_type == INT32 || value_type == FLT32 || value_type == FLT64;
}

static int assignable(enum ValueType to, enum ValueType from)
{
	return to == from || (to == FLT32 && from == INT32) ||
	       (to == FLT64 && (from == INT32 || from == FLT32));
}

// Numeric widening conversions
static void convert(enum ValueType from, enum ValueType to)
{
	if (from == INT32 && to == FLT32) {
		fputs("\tcvtsi2ssl %eax, %xmm0\n\tmovd %xmm0, %eax\n", output);
	} else if (from == INT32 && to == FLT64) {
		fputs("\tcvtsi2sdl %eax, %xmm0\n\tmovq %xmm0, %rax\n", output);
	} else if (from == FLT32 && to == FLT64) {
		fputs("\tmovd %eax, %xmm0\n\tcvtss2sd %xmm0, %xmm0\n\tmovq %xmm0, %rax\n", output);
	}
}

// Each static link at 16(%rbp) points to the lexical parent.
static void frame_address(int target_level)
{
	fputs("\tmovq %rbp, %r10\n", output);
	for (int i = level; i > target_level; i--) fputs("\tmovq 16(%r10), %r10\n", output); // Follow static links to the declaring frame
}

// Variable address and reference dereference
static void address(const SYMTAB *symbol)
{
	if (symbol->level == 0 && symbol->category == VARIABLE) {
		fprintf(output, "\tleaq mypas_global_%s(%%rip), %%r10\n", symbol->name);
	} else if (symbol->category == FUNCTION_NAME) {
		fprintf(output, "\tleaq %d(%%rbp), %%r10\n", symbol->offset);
	} else {
		frame_address(symbol->level);
		const char *instruction = symbol->category == REFERENCE ? "movq" : "leaq"; // Load a reference pointer or compute an address
		fprintf(output, "\t%s %d(%%r10), %%r10\n", instruction, symbol->offset);
	}
}

// Load a value into the accumulator
static void load_value(const SYMTAB *symbol)
{
	address(symbol);
	fputs(symbol->type == FLT64 ? "\tmovq (%r10), %rax\n" : "\tmovl (%r10), %eax\n", output);
}

// Checked assignment to memory
static void store_value(const SYMTAB *symbol, enum ValueType value_type)
{
	if (symbol->type == INVALID || value_type == INVALID) return; // Avoid cascading type errors
	if (!assignable(symbol->type, value_type)) {
		semantic("incompatible assignment to '%s'", symbol->name);
		return;
	}

	convert(value_type, symbol->type);
	address(symbol);
	fputs(symbol->type == FLT64 ? "\tmovq %rax, (%r10)\n" : "\tmovl %eax, (%r10)\n", output);
}

// Save an intermediate result
static void push_value(void)
{
	fputs("\tpushq %rax\n", output);
	stack_depth++;
}

// Argument validation and subprogram calls
static void arglist(const SYMTAB *routine)
{
	int saved_depth = stack_depth;
	// Keep the stack aligned before the call.
	if (routine && (stack_depth + routine->parameter_count + 1) % 2) { // Count arguments and the hidden static link
		fputs("\tsubq $8, %rsp\n", output);
		stack_depth++;
	}

	int count = 0;
	if (lookahead == '(') {
		match('(');
		if (lookahead != ')') {
			do {
				EXPR argument = expr();
				if (routine && count < routine->parameter_count) {
					PARAMETER_TYPE parameter = routine->parameters[count];
					if (argument.type != INVALID && parameter.type != INVALID) {
						// VAR arguments require compatible storage
						if (parameter.by_reference) {
							if (argument.place < 0 || argument.type != parameter.type) { // VAR needs an addressable value of the exact type
								semantic("argument %d of '%s' needs a variable of the declared type",
								         count + 1, routine->name);
							} else {
								address(&symtab[argument.place]);
								fputs("\tmovq %r10, %rax\n", output);
							}
						} else if (!assignable(parameter.type, argument.type)) {
							semantic("incompatible argument %d of '%s'", count + 1, routine->name);
						} else {
							convert(argument.type, parameter.type);
						}
					}
				}
				push_value();
				count++;
				if (lookahead != ',') break;
				match(',');
			} while (1);
		}
		match(')');
	}

	if (routine) {
		if (count != routine->parameter_count) {
			semantic("'%s' expects %d argument(s), got %d",
			         routine->name, routine->parameter_count, count);
		} else {
			// Pass the callee's lexical parent
			frame_address(routine->level); // Find the callee's lexical parent
			fprintf(output, "\tpushq %%r10\n\tcall .P%d\n", routine->label);
			stack_depth++;
		}
	}
	// Caller stack cleanup
	if (stack_depth > saved_depth) {
		fprintf(output, "\taddq $%d, %%rsp\n", (stack_depth - saved_depth) * 8);
	}
	stack_depth = saved_depth; // Restore the caller's temporary stack depth
}

// Statement list and separator recovery
static void stmtlist(void)
{
	while (!stmt_end()) {
		stmt();
		if (lookahead == ';') {
			match(';');
		} else if (!stmt_end()) {
			syntax("expected ';' between statements");
			while (lookahead != ';' && !stmt_end() && !starts_stmt()) advance();
			if (lookahead == ';') match(';');
		}
	}
}

// Boolean condition and branch flags
static void condition(void)
{
	enum ValueType condition_type = expr().type;
	if (condition_type != BOOL && condition_type != INVALID) { // Numeric values are not conditions
		semantic("condition must be boolean");
	}
	fputs("\ttestl %eax, %eax\n", output);
}

// Statement translation
static void stmt(void)
{
	int lbl1, lbl2;

	switch (lookahead) {
	// Assignment or procedure call
	case ID: {
		int index = lookup();
		const SYMTAB *symbol = index < 0 ? NULL : &symtab[index];
		match(ID);
		if (lookahead == ASGN) {
			match(ASGN);
			enum ValueType value_type = expr().type;
			if (symbol) {
				if (symbol->category == VARIABLE || symbol->category == PARAMETER ||
				    symbol->category == REFERENCE || index == current_function) {
					store_value(symbol, value_type);
				} else {
					semantic("'%s' is not an assignment target", symbol->name);
				}
			}
		} else {
			if (symbol && symbol->category != PROCEDURE_NAME) {
				semantic("'%s' is not a procedure", symbol->name);
				symbol = NULL;
			}
			arglist(symbol);
		}
		break;
	}
	case BEGIN:
		match(BEGIN);
		stmtlist();
		match(END);
		break;
	// Conditional branches
	case IF:
		match(IF);
		condition();
		lbl1 = lbl2 = loopcount++;
		fprintf(output, "\tjz .L%d\n", lbl1);
		match(THEN);
		stmt();
		if (lookahead == ELSE) {
			lbl2 = loopcount++;
			fprintf(output, "\tjmp .L%d\n.L%d:\n", lbl2, lbl1);
			match(ELSE);
			stmt();
		}
		fprintf(output, ".L%d:\n", lbl2);
		break;
	// Post-test loop
	case REPEAT:
		lbl1 = loopcount++;
		fprintf(output, ".L%d:\n", lbl1);
		match(REPEAT);
		stmtlist();
		match(UNTIL);
		condition();
		fprintf(output, "\tjz .L%d\n", lbl1);
		break;
	// Pre-test loop
	case WHILE:
		lbl1 = loopcount++;
		lbl2 = loopcount++;
		fprintf(output, ".L%d:\n", lbl1);
		match(WHILE);
		condition();
		fprintf(output, "\tjz .L%d\n", lbl2);
		match(DO);
		stmt();
		fprintf(output, "\tjmp .L%d\n.L%d:\n", lbl1, lbl2);
		break;
	default:
		if (lookahead != ';' && !stmt_end()) {
			syntax("expected a statement");
			advance();
		}
	}
}

// Relational and multiplicative operators
static int isrelop(void)
{
	switch (lookahead) {
	case '<': case LEQ: case NEQ: case '>': case GEQ: case '=':
		return lookahead;
	default:
		return 0;
	}
}

static int isotimes(void)
{
	return lookahead == '*' || lookahead == '/' || lookahead == DIV ||
	       lookahead == MOD || lookahead == AND;
}

// Comparison flags to boolean result
static void compare(int operation, int floating)
{
	const char *instruction;

	switch (operation) {
	case '<': instruction = floating ? "setb" : "setl"; break;
	case LEQ: instruction = floating ? "setbe" : "setle"; break;
	case '>': instruction = floating ? "seta" : "setg"; break;
	case GEQ: instruction = floating ? "setae" : "setge"; break;
	case '=': instruction = "sete"; break;
	default:  instruction = "setne"; break;
	}

	fprintf(output, "\t%s %%al\n", instruction);
	// Unordered floating comparisons only satisfy <>.
	if (floating && operation == NEQ) {
		fputs("\tsetp %dl\n\torb %dl, %al\n", output);
	} else if (floating && (operation == '<' || operation == LEQ || operation == '=')) {
		fputs("\tsetnp %dl\n\tandb %dl, %al\n", output);
	}
	fputs("\tmovzbl %al, %eax\n", output);
}

// Integer arithmetic
static void integer_operation(int operation)
{
	switch (operation) {
	case '+': fputs("\taddl %ecx, %eax\n", output); break;
	case '-': fputs("\tsubl %eax, %ecx\n\tmovl %ecx, %eax\n", output); break;
	case '*': fputs("\timull %ecx, %eax\n", output); break;
	case AND: fputs("\tandl %ecx, %eax\n", output); break;
	default:
		fputs("\tmovl %eax, %r8d\n\tmovl %ecx, %eax\n\tcltd\n\tidivl %r8d\n", output);
		if (operation == MOD) fputs("\tmovl %edx, %eax\n", output);
	}
}

// SSE floating-point operations
static void float_operation(enum ValueType value_type, int operation, int relation)
{
	const char *move = value_type == FLT64 ? "movq" : "movd";
	const char *left = value_type == FLT64 ? "%rcx" : "%ecx";
	const char *right = value_type == FLT64 ? "%rax" : "%eax";
	const char *suffix = value_type == FLT64 ? "sd" : "ss";
	fprintf(output, "\t%s %s, %%xmm0\n\t%s %s, %%xmm1\n", move, left, move, right);

	if (relation) {
		fprintf(output, "\tucomi%s %%xmm1, %%xmm0\n", suffix);
		compare(operation, 1);
	} else {
		const char *instruction;
		switch (operation) {
		case '+': instruction = "add"; break;
		case '-': instruction = "sub"; break;
		case '*': instruction = "mul"; break;
		default: instruction = "div"; break;
		}
		fprintf(output, "\t%s%s %%xmm1, %%xmm0\n\t%s %%xmm0, %s\n",
		        instruction, suffix, move, right);
	}
}

// Operand checking, promotion and code generation
static EXPR operation(EXPR left, EXPR right, int operator, int relation)
{
	fputs("\tpopq %rcx\n", output);
	stack_depth--;
	if (left.type == INVALID || right.type == INVALID) return (EXPR){INVALID, -1}; // Do not report another error for invalid operands

	enum ValueType value_type;
	if (operator == AND && left.type == BOOL && right.type == BOOL) {
		value_type = BOOL;
	} else if (relation && left.type == BOOL && right.type == BOOL &&
	           (operator == '=' || operator == NEQ)) {
		value_type = BOOL;
	} else if (numeric(left.type) && numeric(right.type) && operator != AND &&
	           ((operator != DIV && operator != MOD) ||
	            (left.type == INT32 && right.type == INT32))) {
		if (left.type == FLT64 || right.type == FLT64) value_type = FLT64;
		else if (left.type == FLT32 || right.type == FLT32 || operator == '/') value_type = FLT32; // Slash always produces a real result for integers
		else value_type = INT32;
	} else {
		semantic("incompatible operands");
		return (EXPR){INVALID, -1};
	}

	if (value_type == FLT32 || value_type == FLT64) {
		convert(right.type, value_type);
		fputs("\tmovq %rax, %rdx\n\tmovq %rcx, %rax\n", output);
		convert(left.type, value_type);
		fputs("\tmovq %rax, %rcx\n\tmovq %rdx, %rax\n", output);
		float_operation(value_type, operator, relation);
	} else if (relation) {
		fputs("\tcmpl %eax, %ecx\n", output);
		compare(operator, 0);
	} else {
		integer_operation(operator);
	}
	return (EXPR){relation ? BOOL : value_type, -1};
}

// Signed integer range checking
static EXPR integer_literal(int negative)
{
	errno = 0;
	unsigned long long magnitude = strtoull(lexeme, NULL, 10);
	enum ValueType result = INT32;
	if (errno == ERANGE || magnitude > (unsigned long long)INT32_MAX + negative) { // Allow the extra negative INT32 magnitude
		semantic("INTEGER literal out of range");
		result = INVALID;
	} else {
		long long value = (long long)magnitude;
		fprintf(output, "\tmovl $%lld, %%eax\n", negative ? -value : value);
	}
	match(UINT);
	return (EXPR){result, -1};
}

// REAL literal encoding
static EXPR real_literal(void)
{
	errno = 0;
	float value = strtof(lexeme, NULL);
	enum ValueType result = FLT32;
	if (!isfinite(value) || (errno == ERANGE && value == 0)) {
		semantic("REAL literal out of range");
		result = INVALID;
	} else {
		uint32_t bits;
		memcpy(&bits, &value, sizeof bits); // Copy the IEEE-754 bits without numeric conversion
		fprintf(output, "\tmovl $0x%08x, %%eax\n", bits);
	}
	match(FLT);
	return (EXPR){result, -1};
}

// Literals, identifiers, signs and parentheses
static EXPR factor(void)
{
	switch (lookahead) {
	case '+':
	case '-': {
		int negative = lookahead == '-';
		match(lookahead);
		if (negative && lookahead == UINT) return integer_literal(1); // Handle INT32_MIN before checking the range
		enum ValueType operand = factor().type;
		if (operand != INVALID && !numeric(operand)) {
			semantic("unary sign requires a number");
			return (EXPR){INVALID, -1};
		}
		if (negative) {
			if (operand == INT32) fputs("\tnegl %eax\n", output);
			else if (operand == FLT32) fputs("\txorl $0x80000000, %eax\n", output);
			else if (operand == FLT64) fputs("\tbtcq $63, %rax\n", output);
		}
		return (EXPR){operand, -1};
	}
	case ID: {
		int index = lookup();
		const SYMTAB *symbol = index < 0 ? NULL : &symtab[index];
		match(ID);
		if (symbol && symbol->category == FUNCTION_NAME) {
			arglist(symbol);
			return (EXPR){symbol->type, -1};
		}
		if (lookahead == '(' || (symbol && symbol->category == PROCEDURE_NAME)) {
			if (symbol) semantic("'%s' is not a function", symbol->name);
			arglist(NULL);
			return (EXPR){INVALID, -1};
		}
		if (symbol) {
			load_value(symbol);
			return (EXPR){symbol->type, index}; // Keep the symbol index for VAR arguments
		}
		return (EXPR){INVALID, -1};
	}
	case UINT:
		return integer_literal(0);
	case FLT:
		return real_literal();
	case TRUE:
	case FALSE:
		fprintf(output, "\tmovl $%d, %%eax\n", lookahead == TRUE);
		match(lookahead);
		return (EXPR){BOOL, -1};
	case '(': {
		match('(');
		enum ValueType result = expr().type;
		match(')');
		return (EXPR){result, -1};
	}
	default:
		syntax("expected an expression");
		if (!sync_token()) advance();
		return (EXPR){INVALID, -1};
	}
}

// Multiplicative precedence
static EXPR term(void)
{
	EXPR result = factor();
	while (isotimes()) {
		int operator = lookahead;
		match(operator);
		push_value();
		EXPR right = factor();
		result = operation(result, right, operator, 0);
	}
	return result;
}

// Additive precedence
static EXPR smpexpr(void)
{
	EXPR result = term();
	while (lookahead == '+' || lookahead == '-') {
		int operator = lookahead;
		match(operator);
		push_value();
		EXPR right = term();
		result = operation(result, right, operator, 0);
	}
	return result;
}

// Relational precedence
static EXPR expr(void)
{
	EXPR result = smpexpr();
	int relation = isrelop();
	if (relation) {
		match(relation);
		push_value();
		EXPR right = smpexpr();
		result = operation(result, right, relation, 1);
	}
	return result;
}
