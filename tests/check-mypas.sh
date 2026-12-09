#!/bin/sh
set -eu

# Isolated test directory
compiler=$(cd "$(dirname "$0")/.." && pwd)/mypas
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT
cd "$test_dir"

# Valid program with nested routines and mixed types
cat > valid.pas <<'PAS'
program check(input, output);
var resultado: integer;
    fraction: real;
    total: double;
    ok: boolean;

procedure update(var value: integer);
var step: integer;

    function twice(n: integer): integer;
    begin
        twice := n * 2 + step
    end;

    procedure add;
    begin
        value := value + twice(3)
    end;

begin
    step := 4;
    add
end;

begin
    resultado := 17 div 5 + 17 mod 5;
    update(resultado);
    fraction := 3 / 2;
    total := fraction + 2;
    ok := total = 3.5;
    while resultado < 17 do resultado := resultado + 1;
    repeat resultado := resultado - 1 until resultado = 16;
    if ok then resultado := resultado + 4 else resultado := -1
end.
PAS

# Assemble and link with the test driver
"$compiler" valid.pas
"${CC:-cc}" -x assembler -c a.out -o valid.o
# Rename main for the C driver
objcopy --redefine-sym main=pascal_main valid.o
cat > check.c <<'C'
extern int pascal_main(void);
extern int mypas_global_resultado;

int main(void)
{
    return pascal_main() != 0 || mypas_global_resultado != 20;
}
C
"${CC:-cc}" check.c valid.o -o check
# Verify the final program result
./check

# Independent syntax and semantic errors
cat > invalid.pas <<'PAS'
program invalid(input, output);
var value: integer;
begin
    value := 1 + ;
    missing := 2;
    value := false;
    if value > 0 value := 1
end.
PAS

# Preserve existing output on failure
printf 'previous output\n' > preserved.s
if "$compiler" invalid.pas preserved.s 2> diagnostics; then exit 1; fi
grep -Fqx 'previous output' preserved.s
grep -Fqx '2 syntax error(s), 2 semantic error(s)' diagnostics
# Reject invalid output
if "$compiler" invalid.pas missing.s 2> diagnostics; then exit 1; fi
test ! -e missing.s
# Mandatory input argument
if "$compiler" > stdout 2> diagnostics; then exit 1; fi
grep -q '^Usage:' diagnostics
test ! -s stdout

printf '%s\n' 'MyPas execution and diagnostic checks passed.'
