#include <stdio.h>
#include <ctype.h>
#include <tokens.h>
#include <keywords.h>
#include <lexer.h>
#include <parser.h>

// Current line and token text
int line = 1;
char lexeme[MAXSTRLEN+1];

// Whitespace and comment handling
static int skipspaces(FILE *tape)
{
	int c;
	for (;;) {
		c = getc(tape);
		if (isspace(c)) {
			if (c == '\n') line++;
			continue;
		}

		int brace = c == '{';
		if (c == '(') {
			int next = getc(tape);
			if (next != '*') { // A plain '(' is not a comment
				if (next != EOF) ungetc(next, tape);
				return c;
			}
		} else if (!brace) {
			return c;
		}

		int start = line, previous = 0;
		while ((c = getc(tape)) != EOF) {
			if (c == '\n') line++;
			if (brace ? c == '}' : previous == '*' && c == ')') break; // Match the opening comment style
			previous = c;
		}
		if (c == EOF) {
			fprintf(stderr, "line %d: unterminated comment\n", start);
			syn_errors++;
			return EOF;
		}
	}
}

// Assignment operator
static int isASGN(FILE *tape)
{
	int c = getc(tape);
	if (c == '=') return ASGN;
	if (c != EOF) ungetc(c, tape);
	return ':';
}

// Compound relational operators
static int isRELOP(FILE *tape, int first)
{
	int c = getc(tape);
	if (c == '=') return first == '<' ? LEQ : GEQ;
	if (first == '<' && c == '>') return NEQ;
	if (c != EOF) ungetc(c, tape);
	return first;
}

// Bounded numeric lexeme
static void numchar(int c, int *i)
{
	if (*i <= MAXSTRLEN) {
		if (*i < MAXSTRLEN) lexeme[*i] = c; // Prevent buffer overflow
		(*i)++;
	}
}

// Keep the original spelling for conversion in the parser.
static int isNUM(FILE *tape, int c)
{
	int i = 0, token = UINT;

	while (isdigit(c)) {
		numchar(c, &i);
		c = getc(tape);
	}
	// Decimal point or punctuation
	if (c == '.') {
		int next = getc(tape);
		if ((!i && !isdigit(next)) || next == '.') { // Keep a standalone dot or range delimiter
			if (next != EOF) ungetc(next, tape);
			if (!i) return '.';
			goto end;
		}
		token = FLT;
		numchar(c, &i);
		c = next;
		while (isdigit(c)) {
			numchar(c, &i);
			c = getc(tape);
		}
	}
	// Scientific notation
	if (c == 'e' || c == 'E') {
		token = FLT;
		numchar(c, &i);
		c = getc(tape);
		if (c == '+' || c == '-') {
			numchar(c, &i);
			c = getc(tape);
		}
		if (!isdigit(c)) { // An exponent must contain digits
			fprintf(stderr, "line %d: incomplete exponent\n", line);
			syn_errors++;
			token = BADTOKEN;
		}
		while (isdigit(c)) {
			numchar(c, &i);
			c = getc(tape);
		}
	}

end:
	if (c != EOF) ungetc(c, tape);
	if (i > MAXSTRLEN) { // Reject overlong tokens without truncation
		fprintf(stderr, "line %d: number too long\n", line);
		syn_errors++;
		return BADTOKEN;
	}
	lexeme[i] = 0;
	return token;
}

// Case-insensitive identifiers and keywords
static int isID(FILE *tape, int c)
{
	int i = 0;
	do {
		if (i < MAXSTRLEN) lexeme[i] = tolower(c); // Pascal names ignore case
		if (i <= MAXSTRLEN) i++;
		c = getc(tape);
	} while (isalnum(c) || c == '_');

	if (c != EOF) ungetc(c, tape);
	if (i > MAXSTRLEN) { // Reject overlong tokens without truncation
		fprintf(stderr, "line %d: identifier too long\n", line);
		syn_errors++;
		return BADTOKEN;
	}
	lexeme[i] = 0;
	int token = iskeyword(lexeme);
	return token ? token : ID; // Non-keywords are identifiers
}

// Token dispatch
int gettoken(FILE *source)
{
	int c = skipspaces(source);
	lexeme[0] = 0;
	if (isalpha(c)) return isID(source, c);
	if (isdigit(c) || c == '.') return isNUM(source, c);
	if (c == ':') return isASGN(source);
	if (c == '<' || c == '>') return isRELOP(source, c);
	return c;
}
