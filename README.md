# MyPas

Group 9 · João Vitor Redondano de Almeida, Leonardo Milanez da Cunha Prado, Felipe Costa Saboia

MyPas compiles a Pascal subset to GNU assembly for x86-64 Linux.

```sh
make
./mypas input.pas output.s
gcc output.s -o program
./program
```

If the output argument is omitted, MyPas writes assembly to `a.out`. Assemble
it with `gcc -x assembler a.out -o program`. Compilation errors go to stderr,
return a nonzero status, and preserve any existing output.

The compiler supports `INTEGER`, `REAL`, `DOUBLE`, `BOOLEAN`, and nested
subprograms. Arguments are pushed left to right. Each frame stores a static
link to its lexical parent at `16(%rbp)`, followed by the arguments at positive
offsets. `VAR` arguments carry addresses. Locals and the function result use
negative offsets, and functions return the result bits in `%rax`. Arrays and
built-in Pascal I/O are outside the supported subset.

Run `sh tests/check-mypas.sh` after building. It checks a program whose final
`resultado` is 20 and rejects a program with two syntax and two semantic
errors. The five valid course tests leave `resultado` at 65, 20, 6, 41, and
117. The five invalid course tests report errors and exit with status 1.
