// <symtab.c>::
#include <stdlib.h>
#include <string.h>
#include <symtab.h>

SYMTAB symtab[SYMTABSIZE];
int symtab_nextentry = 0;

int symtab_lookup(const char *varname)
{
    for (int i = symtab_nextentry - 1; i >= 0; i--) {
        if (strcmp(symtab[i].name, varname) == 0) {
            return i;
        }
    }
    return -1;
}

int symtab_append(const char *varname)
{
    if (symtab_nextentry == SYMTABSIZE) {
        return -1;
    }
    int index = symtab_nextentry++;
    symtab[index] = (SYMTAB){0};
    strcpy(symtab[index].name, varname);
    return index;
}

void symtab_release(int first)
{
    while (symtab_nextentry > first) {
        free(symtab[--symtab_nextentry].parameters);
    }
}
