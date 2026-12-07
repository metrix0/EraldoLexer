// <symtab.h>::

#pragma once

#include <lexer.h>

#define SYMTABSIZE 1024

enum ValueType { INVALID, INT32, FLT32, FLT64, BOOL };
enum ObjectType { HEADER_NAME, VARIABLE, PARAMETER, REFERENCE, PROCEDURE_NAME, FUNCTION_NAME };

typedef struct {
    enum ValueType type;
    int by_reference;
} PARAMETER_TYPE;

typedef struct _symtab_ {
    char name[MAXSTRLEN+1];
    enum ValueType type;
    enum ObjectType category;
    int level;
    int offset;
    int label;
    int parameter_count;
    PARAMETER_TYPE *parameters;
} SYMTAB;

extern SYMTAB symtab[];
extern int symtab_nextentry;
extern int symtab_lookup(const char *varname);
extern int symtab_append(const char *varname);
extern void symtab_release(int first);
