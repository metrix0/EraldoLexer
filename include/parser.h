#pragma once

#include <stdio.h>

// Shared compiler state
extern FILE *source, *output;
extern int lookahead;
extern int syn_errors, sem_errors;
extern int line;
extern char lexeme[];

// Parser and lexer entry points
extern void program(void);
extern void match(int required);
extern int gettoken(FILE *);
