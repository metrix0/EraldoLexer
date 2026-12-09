// <symtab.c>::
#include <stdlib.h>
#include <string.h>
#include <symtab.h>

// Active symbol entries
SYMTAB symtab[SYMTABSIZE];
int symtab_nextentry = 0;

// Search from the innermost scope
int symtab_lookup(const char *varname)
{
    for (int i = symtab_nextentry - 1; i >= 0; i--) { // Nearest visible declaration wins
        if (strcmp(symtab[i].name, varname) == 0) {
            return i;
        }
    }
    return -1;
}

// Bounded symbol insertion
int symtab_append(const char *varname)
{
    if (symtab_nextentry == SYMTABSIZE) { // Prevent table overflow
        return -1;
    }
    int index = symtab_nextentry++;
    symtab[index] = (SYMTAB){0}; // Clear metadata from reused slots
    strcpy(symtab[index].name, varname);
    return index;
}

// Remove symbols when leaving a scope
void symtab_release(int first)
{
    while (symtab_nextentry > first) {
        free(symtab[--symtab_nextentry].parameters); // Release the signature and remove the symbol
    }
}
