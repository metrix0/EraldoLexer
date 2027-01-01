# MyPas — Especificação Formal, Arquitetura e Implementação de um Compilador de um Subconjunto de Pascal para x86-64

## Quick start in English

MyPas is a team-built compiler that translates a typed subset of Pascal to x86-64 assembly. Build it on Linux x86-64 with GNU Make and GCC. The checked-in example produces an assembly file so you can inspect the generated code.

~~~sh
make
./mypas test-pas.pas test-pas.s
sh tests/check-mypas.sh
~~~

See the [sample Pascal input](test-pas.pas), the [compiler entry point](main.c), and the [validation suite](tests/check-mypas.sh). The team members and the compiler design are documented below.

**Projeto:** MyPas

**Grupo 9:** João Vitor Redondano de Almeida, Leonardo Milanez da Cunha Prado e Felipe Costa Saboia

**Linguagem de implementação:** C

**Linguagem fonte:** subconjunto de Pascal

**Linguagem alvo:** Assembly x86-64, sintaxe AT&T

**Plataforma de referência:** Linux x86-64 com ferramentas GNU

---

## Sumário

1. [Resumo Executivo e Arquitetura do Sistema](#1-resumo-executivo-e-arquitetura-do-sistema)
2. [Especificação Formal da Linguagem MyPas](#2-especificação-formal-da-linguagem-mypas)
   - [Análise Léxica](#21-análise-léxica)
   - [Gramática Livre de Contexto](#22-gramática-livre-de-contexto)
   - [Precedência e Associatividade](#23-precedência-e-associatividade)
   - [Análise Sintática e Recuperação de Erros](#24-análise-sintática-e-recuperação-de-erros)
3. [Análise Semântica, Sistema de Tipos e Gerenciamento de Escopo](#3-análise-semântica-sistema-de-tipos-e-gerenciamento-de-escopo)
   - [Tabela de Símbolos](#31-tabela-de-símbolos-e-escopo-lexical)
   - [Sistema de Tipos](#32-sistema-de-tipos-e-coerção-implícita)
   - [Convenção de Chamada e Registro de Ativação](#33-convenção-de-chamada-e-layout-do-registro-de-ativação)
4. [Geração de Código Alvo](#4-geração-de-código-alvo-assembly-x86-64)
5. [Compilação, Execução e Validação Automatizada](#5-guia-de-compilação-execução-e-validação-automatizada)
   - [Requisitos](#51-requisitos-de-ambiente)
   - [Interface de Linha de Comando](#52-interface-de-linha-de-comando)
   - [Suíte de Testes](#53-validação-automatizada)
   - [Estudo de Caso](#54-estudo-de-caso)
6. [Diagnóstico de Erros](#6-diagnóstico-de-erros-e-limitações-conhecidas)
7. [Estrutura de Arquivos](#7-estrutura-de-arquivos)

---

# 1. Resumo Executivo e Arquitetura do Sistema

## 1.1. Abstract

MyPas é um compilador desenvolvido em linguagem C que implementa um subconjunto tipado da linguagem Pascal e traduz programas-fonte para código Assembly x86-64, utilizando a sintaxe AT&T adotada pelas ferramentas GNU.

A implementação é organizada em um front-end composto por um analisador léxico (*scanner*) e um analisador sintático descendente recursivo, com processamento semântico e geração de código integrados à análise sintática. O compilador reconhece declarações de variáveis globais e locais, procedimentos, funções, parâmetros formais, passagem de argumentos por valor ou referência, estruturas condicionais e iterativas, expressões aritméticas e relacionais e operações booleanas limitadas.

O sistema de tipos é estático e contempla quatro tipos fundamentais: `INTEGER`, `REAL`, `DOUBLE` e `BOOLEAN`, representados internamente por valores de 32 ou 64 bits. A implementação contempla promoção numérica implícita em atribuições e expressões aritméticas, além de verificações de compatibilidade de tipos durante a compilação.

O gerenciamento de subprogramas utiliza escopo léxico estático e elos estáticos (*static links*) para permitir o acesso a variáveis declaradas em ambientes léxicos externos. A geração de código segue uma organização de registros de ativação compatível com a convenção de chamada utilizada no ambiente System V AMD64, com passagem de argumentos pela pilha e alinhamento de 16 bytes antes de chamadas.

A saída do compilador é um arquivo Assembly. A escrita é realizada inicialmente em um arquivo temporário criado no diretório do destino, sendo o resultado publicado por meio de `rename()` somente quando a compilação termina sem erros sintáticos, semânticos ou falhas de entrada e saída. Esse mecanismo preserva um arquivo de saída anterior quando a nova compilação falha.

## 1.2. Objetivos e escopo

O objetivo do MyPas é demonstrar a implementação integrada das principais etapas de um compilador:

- Reconhecimento de categorias léxicas e palavras reservadas.
- Análise sintática por descida recursiva.
- Construção e consulta de uma tabela de símbolos.
- Verificação de tipos e compatibilidade de operações.
- Gerenciamento de escopos léxicos aninhados.
- Geração de código Assembly x86-64.
- Diagnóstico e recuperação de determinados erros de compilação.
- Publicação controlada do arquivo de saída.

A implementação não pretende oferecer compatibilidade integral com o padrão ISO Pascal. O conjunto de construções aceitas é determinado pela gramática efetivamente implementada em `parser.c`.

## 1.3. Arquitetura geral

O MyPas utiliza uma arquitetura na qual a análise sintática, a análise semântica e a geração de código estão integradas. Não existe uma representação intermediária independente, como uma árvore sintática abstrata (*Abstract Syntax Tree* — AST), utilizada entre o parser e o gerador de código.

As ações de geração são executadas durante o reconhecimento das construções sintáticas. Dessa forma, a implementação caracteriza-se como um compilador com geração de código dirigida pela sintaxe.

```mermaid
flowchart TD
    A["Programa-fonte Pascal (.pas)"] --> B["Scanner — lexer.c"]
    B --> C["Tokens e lexemas"]
    C --> D["Parser — parser.c"]
    D <--> E["Tabela de símbolos — symtab.c"]
    D --> F["Verificação semântica"]
    F --> G["Geração de código dirigida pela sintaxe"]
    G --> H["Arquivo temporário .mypas-XXXXXX"]
    H --> I{"Compilação sem erros?"}
    I -->|Sim| J["rename() para o destino"]
    I -->|Não| K["Remoção do arquivo temporário"]
    J --> L["Assembly x86-64 — sintaxe AT&T"]
```

### Componentes principais

| Componente           | Responsabilidade                                                                  |
| -------------------- | --------------------------------------------------------------------------------- |
| `main.c`             | Interface CLI, abertura dos arquivos, criação do temporário e publicação da saída |
| `lexer.c`            | Reconhecimento de tokens, comentários, identificadores e literais                 |
| `keywords.c`         | Consulta à lista de palavras reservadas                                           |
| `parser.c`           | Análise sintática, verificações semânticas e geração de Assembly                  |
| `symtab.c`           | Inserção, busca e liberação de símbolos                                           |
| `include/tokens.h`   | Definição dos tokens léxicos                                                      |
| `include/keywords.h` | Definição dos tokens de palavras reservadas                                       |
| `include/lexer.h`    | Interface do analisador léxico                                                    |
| `include/parser.h`   | Interface do analisador sintático                                                 |
| `include/symtab.h`   | Estruturas e interface da tabela de símbolos                                      |

O diretório `myBC/` é uma parte separada do repositório e não integra o pipeline do compilador MyPas descrito neste documento.

---

# 2. Especificação Formal da Linguagem MyPas

## 2.1. Análise Léxica

A análise léxica é implementada em `lexer.c`, com suporte à classificação de palavras reservadas em `keywords.c`.

O scanner lê o arquivo-fonte caractere por caractere e produz tokens consumidos pelo parser. O lexema associado ao token é armazenado no vetor global `lexeme`, definido com capacidade máxima de 256 caracteres úteis.

A classificação dos identificadores é insensível a maiúsculas e minúsculas: os caracteres são normalizados com `tolower()` antes da consulta à tabela de palavras reservadas.

### 2.1.1. Categorias léxicas

Os tokens são definidos em `include/tokens.h` e `include/keywords.h`.

Os tokens básicos começam no valor numérico 1024:

| Token      | Valor inicial | Descrição                                         |
| ---------- | ------------: | ------------------------------------------------- |
| `ID`       |          1024 | Identificador                                     |
| `UINT`     |          1025 | Literal inteiro sem sinal na representação léxica |
| `FLT`      |          1026 | Literal de ponto flutuante                        |
| `LEQ`      |          1027 | Operador `<=`                                     |
| `NEQ`      |          1028 | Operador `<>`                                     |
| `GEQ`      |          1029 | Operador `>=`                                     |
| `ASGN`     |          1030 | Operador de atribuição `:=`                       |
| `BADTOKEN` |          1031 | Token inválido                                    |

Os caracteres individuais utilizados como operadores ou delimitadores são retornados diretamente pelo scanner, utilizando seus códigos de caractere.

As palavras reservadas ocupam o intervalo iniciado em 2048:

| Token       | Lexema      |
| ----------- | ----------- |
| `BEGIN`     | `begin`     |
| `IF`        | `if`        |
| `THEN`      | `then`      |
| `ELSE`      | `else`      |
| `WHILE`     | `while`     |
| `DO`        | `do`        |
| `REPEAT`    | `repeat`    |
| `UNTIL`     | `until`     |
| `NOT`       | `not`       |
| `OR`        | `or`        |
| `DIV`       | `div`       |
| `MOD`       | `mod`       |
| `AND`       | `and`       |
| `TRUE`      | `true`      |
| `FALSE`     | `false`     |
| `PROGRAM`   | `program`   |
| `PROCEDURE` | `procedure` |
| `FUNCTION`  | `function`  |
| `VAR`       | `var`       |
| `INTEGER`   | `integer`   |
| `REAL`      | `real`      |
| `DOUBLE`    | `double`    |
| `BOOLEAN`   | `boolean`   |
| `END`       | `end`       |

**Observação:** o reconhecimento léxico de uma palavra reservada não implica que ela seja aceita pela gramática. Em particular, `NOT` e `OR` são reconhecidos pelo scanner, mas não possuem produções correspondentes na cadeia de expressões implementada em `parser.c`.

### 2.1.2. Identificadores

A forma geral dos identificadores é:

```ebnf
identifier = letter, { letter | digit | "_" } ;
letter     = "A" | ... | "Z" | "a" | ... | "z" ;
digit      = "0" | ... | "9" ;
```

A implementação exige que o primeiro caractere seja alfabético. Dígitos e sublinhados são permitidos nas posições seguintes.

Os identificadores são convertidos para letras minúsculas antes de serem classificados e armazenados. Assim, `Resultado`, `RESULTADO` e `resultado` são tratados como o mesmo identificador.

O limite definido por `MAXSTRLEN` é de 256 caracteres. Identificadores que excedem esse limite geram o diagnóstico:

```text
line <N>: identifier too long
```

### 2.1.3. Literais numéricos

O scanner distingue dois grupos principais de literais:

- `UINT`: sequência de dígitos decimais.
- `FLT`: literal de ponto flutuante, com ou sem parte fracionária e com possibilidade de expoente.

A notação científica admite os caracteres `e` ou `E`, acompanhados opcionalmente por sinal.

Uma descrição aproximada das formas reconhecidas é:

```ebnf
integer_literal = digit, { digit } ;

real_literal =
      digit, { digit }, ".", digit, { digit }, [ exponent ]
    | digit, { digit }, ".", [ exponent ]
    | ".", digit, { digit }, [ exponent ]
    | digit, { digit }, exponent ;

exponent = ("e" | "E"), [ "+" | "-" ], digit, { digit } ;
```

A expressão acima descreve as formas gerais, não substituindo o algoritmo efetivo de reconhecimento implementado em `isNUM()`.

Exemplos de formas reconhecidas:

```pascal
10
0123
3.14
123.
.5
1.25e3
2E-4
```

O scanner também diferencia o ponto decimal do ponto utilizado como terminador do programa. A implementação possui tratamento específico para a sequência `..`, evitando que ela seja consumida como parte de um literal numérico.

Quando o expoente é iniciado, mas não contém os dígitos exigidos, o scanner registra:

```text
line <N>: incomplete exponent
```

O tamanho máximo do lexema numérico também é limitado por `MAXSTRLEN`.

**Importante:** embora o scanner aceite literais de ponto flutuante, o parser converte esses literais com `strtof()` e os representa como valores `REAL` de 32 bits. O tipo `DOUBLE` é suportado por operações e conversões, mas não há um token ou uma rotina independente para literais de ponto flutuante de 64 bits.

### 2.1.4. Operadores compostos e delimitadores

O scanner reconhece os seguintes operadores compostos:

| Lexema | Token  | Significado    |
| ------ | ------ | -------------- |
| `:=`   | `ASGN` | Atribuição     |
| `<=`   | `LEQ`  | Menor ou igual |
| `>=`   | `GEQ`  | Maior ou igual |
| `<>`   | `NEQ`  | Diferente      |

Os seguintes caracteres são retornados individualmente quando encontrados:

```text
+ - * / = < > ( ) ; , : .
```

A utilização efetiva de cada operador depende das produções sintáticas e das rotinas semânticas correspondentes.

### 2.1.5. Comentários e espaços em branco

O scanner ignora espaços em branco e quebras de linha. O contador global `line` é incrementado a cada caractere `\n` encontrado.

São aceitos dois formatos de comentário:

**Comentários delimitados por chaves:**

```pascal
{ Comentário de uma linha }
```

**Comentários delimitados por parênteses e asterisco:**

```pascal
(*
   Comentário
   de múltiplas linhas
*)
```

Ambos os formatos são ignorados pelo scanner e não produzem tokens.

Quando o final do arquivo é alcançado antes do delimitador de fechamento, é produzido um diagnóstico de comentário não terminado:

```text
line <N>: unterminated comment
```

O número de linha utilizado é aquele em que o comentário foi iniciado.

---

## 2.2. Gramática Livre de Contexto

O analisador sintático está implementado em `parser.c`. Sua estrutura é baseada em funções recursivas que correspondem aos principais não terminais da gramática.

A seguir, apresenta-se uma descrição EBNF das construções reconhecidas pelo código. As produções representam a sintaxe implementada, e não a totalidade da linguagem Pascal.

### 2.2.1. Convenções da EBNF

| Notação   | Significado                           |
| --------- | ------------------------------------- |
| `A = B ;` | Definição de uma produção             |
| `A \| B`  | Alternativa                           |
| `[ A ]`   | Elemento opcional                     |
| `{ A }`   | Repetição de zero ou mais ocorrências |
| `"texto"` | Terminal literal                      |

### 2.2.2. Produções da linguagem

```ebnf
program =
    "program", identifier, "(",
    identifier_list, ")", ";",
    block, "." ;

block =
    [ variable_section ],
    { subprogram },
    compound_statement ;

variable_section =
    "var", variable_declaration,
    { variable_declaration } ;

variable_declaration =
    identifier_list, ":", type, ";" ;

subprogram =
      procedure_declaration
    | function_declaration ;

procedure_declaration =
    "procedure", identifier,
    parameter_list, ";",
    block, ";" ;

function_declaration =
    "function", identifier,
    parameter_list, ":",
    type, ";",
    block, ";" ;

parameter_list =
    [ "(", parameter_group,
      { ";", parameter_group }, ")" ] ;

parameter_group =
    [ "var" ],
    identifier_list, ":", type ;

identifier_list =
    identifier, { ",", identifier } ;

type =
      "integer"
    | "real"
    | "double"
    | "boolean" ;

compound_statement =
    "begin", statement_list, "end" ;

statement_list =
    [ statement, { ";", statement } ] ;

statement =
      assignment
    | procedure_call
    | compound_statement
    | conditional_statement
    | while_statement
    | repeat_statement ;

assignment =
    identifier, ":=", expression ;

procedure_call =
    identifier, argument_list ;

argument_list =
    [ "(", expression, { ",", expression }, ")" ] ;

conditional_statement =
    "if", expression, "then", statement,
    [ "else", statement ] ;

while_statement =
    "while", expression, "do", statement ;

repeat_statement =
    "repeat", statement_list, "until", expression ;

expression =
    simple_expression, [ relational_operator, simple_expression ] ;

simple_expression =
    term, { ("+" | "-"), term } ;

term =
    factor, { ("*" | "/" | "div" | "mod" | "and"), factor } ;

factor =
      [ "+" | "-" ], numeric_or_identifier_factor
    | "true"
    | "false"
    | "(", expression, ")" ;

numeric_or_identifier_factor =
      integer_literal
    | real_literal
    | identifier, [ argument_list ] ;

relational_operator =
      "="
    | "<>"
    | "<"
    | "<="
    | ">"
    | ">=" ;
```

A produção de `factor` acima é uma representação simplificada. Na implementação, os sinais unários são processados recursivamente, permitindo que a rotina `factor()` aplique sinais a outros fatores.

Da mesma forma, a aceitação de identificadores em expressões depende da classificação semântica do símbolo: variáveis e parâmetros podem ser carregados como valores; funções podem ser invocadas; procedimentos não são expressões válidas.

### 2.2.3. Considerações sobre a gramática

Algumas características importantes decorrem diretamente das funções do parser:

1. Um programa começa obrigatoriamente com `program`, seguido pelo identificador do programa e por uma lista de identificadores entre parênteses.
2. A seção de variáveis é opcional.
3. Declarações de procedimentos e funções podem aparecer antes do bloco composto do escopo correspondente.
4. Os parâmetros formais podem ser agrupados por tipo e separados por ponto e vírgula.
5. A palavra `var` antes de um grupo de parâmetros indica passagem por referência.
6. O bloco executável é delimitado por `begin` e `end`.
7. A lista de comandos pode ser vazia.
8. Uma expressão admite no máximo um operador relacional no nível superior.
9. As operações `and`, `div` e `mod` compartilham o nível sintático de multiplicação e divisão.
10. Não existe produção para `or` ou para a negação lógica `not`.

---

## 2.3. Precedência e Associatividade

A hierarquia de expressões é implementada por três níveis principais de análise:

```text
expr()
  └── smpexpr()
        └── term()
              └── factor()
```

O nível `expr()` trata operadores relacionais. `smpexpr()` trata adição e subtração. `term()` trata multiplicação, divisão, divisão inteira, módulo e conjunção lógica. Finalmente, `factor()` reconhece literais, identificadores, chamadas de funções, expressões entre parênteses e sinais unários.

### 2.3.1. Tabela de precedência

| Precedência | Operadores                      | Associatividade           | Implementação |
| ----------: | ------------------------------- | ------------------------- | ------------- |
|       Maior | `+` e `-` unários               | Prefixa                   | `factor()`    |
|           2 | `*`, `/`, `div`, `mod`, `and`   | Esquerda                  | `term()`      |
|           3 | `+`, `-` binários               | Esquerda                  | `smpexpr()`   |
|       Menor | `=`, `<>`, `<`, `<=`, `>`, `>=` | Uma relação por expressão | `expr()`      |

A associatividade à esquerda dos operadores binários decorre do uso de laços `while` nas rotinas `term()` e `smpexpr()`. A cada operador reconhecido, o resultado parcial é atualizado antes da leitura da próxima operação do mesmo nível.

Por exemplo:

```pascal
a - b - c
```

é interpretado como:

```text
(a - b) - c
```

As expressões relacionais são diferentes: `expr()` verifica um único operador relacional e, em seguida, encerra a análise relacional daquela expressão. Portanto, encadeamentos como `a < b < c` não são suportados como uma única expressão.

### 2.3.2. Resolução do Dangling Else

A construção condicional é implementada recursivamente:

```c
case IF:
    match(IF);
    condition();
    ...
    match(THEN);
    stmt();
    if (lookahead == ELSE) {
        ...
        match(ELSE);
        stmt();
    }
```

O comando associado ao `then` é analisado integralmente antes de o parser verificar a presença de `else`.

Como consequência, quando há condicionais aninhadas, o `else` é associado ao `if` mais próximo que ainda não possui uma alternativa. Essa propriedade resolve o problema clássico do *Dangling Else* por meio da estrutura da análise descendente recursiva.

### 2.3.3. Fatoração da produção de comandos iniciados por identificador

Comandos iniciados por identificador podem representar atribuições ou chamadas de procedimentos:

```pascal
x := 10;
```

ou:

```pascal
atualizar(x);
```

O parser resolve essa distinção após consumir o identificador e observar o próximo token:

```text
ID
 |
 +-- ASGN --> atribuição
 |
 +----------> chamada de procedimento
```

Trata-se de uma decisão baseada em um token de lookahead após o identificador. Não é necessário realizar retrocesso (*backtracking*).

---

## 2.4. Análise Sintática e Recuperação de Erros

O parser utiliza uma estratégia de descida recursiva com lookahead de um token. Cada rotina é responsável por reconhecer uma construção sintática específica.

A função `match()` verifica se o token atual corresponde ao terminal esperado. Quando há divergência, o parser registra um erro sintático e procura um token de sincronização antes de continuar.

### 2.4.1. Mecanismo de sincronização

A função `sync_token()` define um conjunto de tokens que podem servir como pontos de sincronização:

- Fim de comando: `END`, `UNTIL`, `ELSE`, `.` e `EOF`.
- Início de comando: identificador, `BEGIN`, `IF`, `WHILE` e `REPEAT`.
- Separadores: `;`, `,`, `)`.
- Elementos estruturais: `:`, `THEN`, `DO`, `VAR`, `PROCEDURE` e `FUNCTION`.

A função `stmt_end()` identifica especificamente os tokens que encerram uma lista de comandos.

O mecanismo é uma forma de recuperação local em modo pânico (*panic-mode recovery*): ao detectar uma incompatibilidade, o parser descarta tokens até encontrar um elemento que permita retomar a análise.

O objetivo é evitar que um erro sintático interrompa imediatamente toda a compilação, possibilitando a identificação de erros adicionais no mesmo arquivo.

**Limitação:** o mecanismo é uma estratégia simples de sincronização. Não constitui, por si só, uma garantia de recuperação perfeita para qualquer entrada inválida nem uma implementação completa de um sistema formal de conjuntos de sincronização para todos os contextos da gramática.

---

# 3. Análise Semântica, Sistema de Tipos e Gerenciamento de Escopo

## 3.1. Tabela de Símbolos e Escopo Léxico

A tabela de símbolos é implementada em `symtab.c` e declarada em `include/symtab.h`.

A estrutura central é `SYMTAB`, que armazena informações sobre identificadores reconhecidos durante a compilação.

### 3.1.1. Estrutura de dados

```c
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
```

Os campos possuem as seguintes finalidades:

| Campo             | Finalidade                                         |
| ----------------- | -------------------------------------------------- |
| `name`            | Nome normalizado do identificador                  |
| `type`            | Tipo associado ao símbolo                          |
| `category`        | Categoria semântica do identificador               |
| `level`           | Nível de escopo léxico                             |
| `offset`          | Deslocamento utilizado no acesso à memória         |
| `label`           | Identificador de rótulo do subprograma             |
| `parameter_count` | Quantidade de parâmetros formais                   |
| `parameters`      | Vetor com tipos e modos de passagem dos parâmetros |

A capacidade máxima é definida por:

```c
#define SYMTABSIZE 1024
```

### 3.1.2. Categorias de símbolos

A implementação utiliza o seguinte conjunto de categorias:

| Categoria        | Significado                                      |
| ---------------- | ------------------------------------------------ |
| `HEADER_NAME`    | Identificador declarado no cabeçalho do programa |
| `VARIABLE`       | Variável                                         |
| `PARAMETER`      | Parâmetro formal passado por valor               |
| `REFERENCE`      | Parâmetro formal passado por referência          |
| `PROCEDURE_NAME` | Nome de procedimento                             |
| `FUNCTION_NAME`  | Nome de função                                   |

### 3.1.3. Busca e sombreamento

A função `symtab_lookup()` percorre a tabela em ordem reversa, começando pelo último símbolo inserido.

```c
for (int i = symtab_nextentry - 1; i >= 0; i--) {
    if (strcmp(symtab[i].name, varname) == 0) {
        return i;
    }
}
```

Esse comportamento favorece a resolução do identificador mais recentemente declarado e permite o sombreamento (*shadowing*) de identificadores de escopos externos por identificadores de escopos internos, respeitadas as verificações de redeclaração.

O nível léxico é armazenado no campo `level`. A variável global `level`, em `parser.c`, acompanha a profundidade dos subprogramas.

### 3.1.4. Liberação de escopos

A função:

```c
symtab_release(int first)
```

remove logicamente os símbolos inseridos a partir de uma determinada posição, decrementando `symtab_nextentry`. Os vetores de parâmetros associados aos símbolos liberados também são desalocados com `free()`.

O procedimento é utilizado ao encerrar subprogramas e ao concluir o processamento do programa.

Essa estratégia permite reutilizar a tabela de símbolos durante a análise de diferentes escopos, sem exigir uma estrutura independente para cada bloco.

---

## 3.2. Sistema de Tipos e Coerção Implícita

O sistema de tipos é estático. Cada variável, parâmetro ou função recebe um tipo durante a análise das declarações.

Os tipos são representados internamente pelo enumerador:

```c
enum ValueType {
    INVALID,
    INT32,
    FLT32,
    FLT64,
    BOOL
};
```

### 3.2.1. Mapeamento dos tipos

| Tipo na linguagem | Representação interna | Largura | Representação em memória              |
| ----------------- | --------------------- | ------: | ------------------------------------- |
| `INTEGER`         | `INT32`               | 32 bits | Inteiro com sinal                     |
| `REAL`            | `FLT32`               | 32 bits | Ponto flutuante IEEE-754 binary32     |
| `DOUBLE`          | `FLT64`               | 64 bits | Ponto flutuante IEEE-754 binary64     |
| `BOOLEAN`         | `BOOL`                | 32 bits | Valor lógico representado por inteiro |

A implementação utiliza registradores de uso geral para transportar os bits dos valores. As operações de ponto flutuante são realizadas por instruções SSE/SSE2 e pelos registradores XMM.

### 3.2.2. Compatibilidade de atribuição

A função `assignable()` determina se um valor de determinado tipo pode ser atribuído a uma variável de outro tipo.

As regras implementadas são:

| Tipo de origem | `INTEGER` | `REAL` | `DOUBLE` | `BOOLEAN` |
| -------------- | --------: | -----: | -------: | --------: |
| `INTEGER`      |       Sim |    Sim |      Sim |       Não |
| `REAL`         |       Não |    Sim |      Sim |       Não |
| `DOUBLE`       |       Não |    Não |      Sim |       Não |
| `BOOLEAN`      |       Não |    Não |      Não |       Sim |

A matriz evidencia que as conversões numéricas implícitas são realizadas em direção a tipos de maior precisão:

```text
INTEGER ───────> REAL ───────> DOUBLE
    └────────────────────────> DOUBLE
```

Não há conversões implícitas no sentido inverso.

### 3.2.3. Instruções de conversão

As conversões são implementadas pela função `convert()`.

| Conversão            | Instrução principal | Finalidade                                                   |
| -------------------- | ------------------- | ------------------------------------------------------------ |
| `INTEGER` → `REAL`   | `cvtsi2ssl`         | Conversão de inteiro com sinal para ponto flutuante binary32 |
| `INTEGER` → `DOUBLE` | `cvtsi2sdl`         | Conversão de inteiro com sinal para ponto flutuante binary64 |
| `REAL` → `DOUBLE`    | `cvtss2sd`          | Conversão de binary32 para binary64                          |

O resultado das conversões é transportado por registradores XMM e, posteriormente, transferido para registradores de uso geral quando necessário.

### 3.2.4. Tipagem de expressões

As operações aritméticas determinam o tipo resultante a partir dos tipos dos operandos.

| Operação                     | Regra implementada                      |
| ---------------------------- | --------------------------------------- |
| `INTEGER` com `INTEGER`      | Resultado `INTEGER`, exceto divisão `/` |
| `INTEGER` com `REAL`         | Resultado `REAL`                        |
| `INTEGER` com `DOUBLE`       | Resultado `DOUBLE`                      |
| `REAL` com `REAL`            | Resultado `REAL`                        |
| `REAL` com `DOUBLE`          | Resultado `DOUBLE`                      |
| `DOUBLE` com `DOUBLE`        | Resultado `DOUBLE`                      |
| `/` entre operandos inteiros | Resultado `REAL`                        |
| `DIV` e `MOD`                | Exigem operandos `INTEGER`              |
| `AND`                        | Exige operandos `BOOLEAN`               |

Os operadores relacionais produzem valores do tipo `BOOLEAN`.

A comparação entre valores booleanos é aceita apenas para igualdade e diferença. As comparações numéricas admitem os operadores relacionais implementados pelo parser.

### 3.2.5. Comparações de ponto flutuante e IEEE-754

A implementação utiliza `ucomiss` para comparações de precisão simples e `ucomisd` para comparações de precisão dupla.

Essas instruções atualizam os indicadores de condição da CPU, permitindo a geração do resultado booleano por meio de instruções `setcc`.

Um caso importante é a comparação de valores não ordenados, que ocorre, por exemplo, quando há um operando `NaN`.

O código possui tratamento específico:

- `setp` identifica a condição de comparação não ordenada.
- `setnp` identifica a condição ordenada.

Para o operador de diferença (`<>`), o resultado considera também a condição não ordenada. Para `<`, `<=` e `=`, o código exige uma comparação ordenada.

Esse tratamento evita interpretar uma comparação envolvendo `NaN` como uma comparação numérica comum.

---

## 3.3. Convenção de Chamada e Layout do Registro de Ativação

O gerenciamento de subprogramas é baseado em registros de ativação (*activation records*), também conhecidos como *stack frames*.

A implementação utiliza a pilha para armazenar:

- Endereço de retorno.
- Base do registro de ativação anterior.
- Elo estático.
- Parâmetros formais.
- Variáveis locais.
- Resultado de funções.

O código gerado utiliza a pilha de execução e registradores de propósito geral da arquitetura x86-64.

### 3.3.1. Organização do stack frame

A estrutura abaixo representa os deslocamentos utilizados pelo compilador em relação a `%rbp`.

```text
                 Endereços maiores
                       |
                       v
        +--------------------------------+
        | Parâmetro formal 1             |  24 + 8*(N-1) (%rbp)
        +--------------------------------+
        | Parâmetro formal 2             |  ...
        +--------------------------------+
        | ...                            |
        +--------------------------------+
        | Parâmetro formal N             |  24 (%rbp)
        +--------------------------------+
        | Elo estático (Static Link)      |  16 (%rbp)
        +--------------------------------+
        | Endereço de retorno             |   8 (%rbp)
        +--------------------------------+
        | %rbp salvo                      |   0 (%rbp)
        +--------------------------------+  <-- %rbp
        | Resultado da função             |  -8 (%rbp)
        +--------------------------------+
        | Variável local 1                | -16 (%rbp)
        +--------------------------------+
        | Variável local 2                | -24 (%rbp)
        +--------------------------------+
        | ...                             |
        +--------------------------------+
        | Variável local K                | -8*(K+1) (%rbp)
        +--------------------------------+
        | Espaço de alinhamento           |
        +--------------------------------+
                       |
                       v
                 Endereços menores
```

O slot de resultado só é reservado para funções. Em procedimentos e no bloco principal, o espaço inicial de variáveis locais não inclui esse slot.

### 3.3.2. Parâmetros formais

Os parâmetros são posicionados em deslocamentos positivos em relação a `%rbp`.

Para um parâmetro de índice `i`, em uma lista com `N` parâmetros:

[
offset(i) = 24 + 8(N-1-i)
]

O índice começa em zero.

Essa organização decorre da ordem de empilhamento dos argumentos: os argumentos são avaliados e empilhados na ordem em que aparecem na chamada. O elo estático é empilhado posteriormente.

### 3.3.3. Elo estático

O elo estático é armazenado em:

```asm
16(%rbp)
```

Ele aponta para o registro de ativação do escopo léxico imediatamente externo.

A função `frame_address()` percorre os elos estáticos até encontrar o ambiente correspondente ao nível léxico do símbolo solicitado.

```asm
movq %rbp, %r10
movq 16(%r10), %r10
```

O registrador `%r10` é utilizado como registrador auxiliar para obter o endereço do ambiente léxico desejado.

Esse mecanismo permite que subprogramas acessem variáveis declaradas em escopos externos, respeitando a organização léxica das declarações.

### 3.3.4. Passagem por valor e por referência

O compilador diferencia os parâmetros formais de acordo com a presença da palavra reservada `var`.

**Passagem por valor:**

```pascal
procedure calcular(x: integer);
```

O valor do argumento é avaliado e colocado na pilha. O parâmetro formal é acessado diretamente pelo seu deslocamento no registro de ativação.

**Passagem por referência:**

```pascal
procedure atualizar(var x: integer);
```

O argumento deve corresponder a uma variável compatível com o tipo declarado. O endereço dessa variável é colocado na pilha.

No acesso ao parâmetro, o código utiliza o endereço armazenado em vez de tratar o conteúdo do slot como o próprio valor.

A verificação de argumentos por referência exige que o argumento corresponda a uma posição de variável válida e que seu tipo seja igual ao tipo declarado para o parâmetro.

### 3.3.5. Alinhamento da pilha

O código calcula o tamanho do frame local com alinhamento para 16 bytes:

[
frame_size =
\left\lceil \frac{8 \cdot slots}{16} \right\rceil \cdot 16
]

O alinhamento também é considerado durante a preparação das chamadas, por meio de um ajuste de 8 bytes quando necessário.

A variável `stack_depth` acompanha a quantidade de palavras empilhadas durante a geração de código, permitindo que o compilador restaure a posição da pilha após a chamada.

---

# 4. Geração de Código Alvo (Assembly x86-64)

A geração de código é realizada diretamente pelas rotinas de `parser.c`. As instruções produzidas seguem a sintaxe AT&T, na qual a ordem usual dos operandos é origem seguida de destino.

O código gerado utiliza instruções x86-64, diretivas do assembler GNU e convenções de organização de segmentos compatíveis com o ambiente de referência.

## 4.1. Variáveis globais e locais

### 4.1.1. Variáveis globais

Variáveis declaradas no nível global são colocadas na seção `.bss`.

Para cada variável, o compilador produz um símbolo com o prefixo `mypas_global_`.

Exemplo:

```pascal
var contador: integer;
```

Geração correspondente:

```asm
.bss
.balign 4
.globl mypas_global_contador
mypas_global_contador:
    .zero 4
```

O alinhamento e o espaço reservado dependem do tipo:

| Tipo      | Espaço reservado |
| --------- | ---------------: |
| `INTEGER` |          4 bytes |
| `REAL`    |          4 bytes |
| `BOOLEAN` |          4 bytes |
| `DOUBLE`  |          8 bytes |

A seção `.bss` é apropriada para dados inicializados com zero.

### 4.1.2. Variáveis locais

Variáveis locais são armazenadas no registro de ativação do subprograma, em deslocamentos negativos de `%rbp`.

O primeiro slot de uma função é reservado para o resultado. As variáveis locais seguintes são alocadas em múltiplos negativos de oito bytes.

A geração de código inicializa os slots locais com zero:

```asm
movq $0, -8(%rbp)
movq $0, -16(%rbp)
```

A instrução concreta é emitida para cada slot reservado, independentemente da largura lógica do tipo armazenado.

## 4.2. Prólogo e epílogo de subprogramas

Cada bloco gera uma entrada de execução com prólogo e epílogo.

Exemplo simplificado:

```asm
pushq %rbp
movq %rsp, %rbp
subq $16, %rsp

# Inicialização dos slots locais

# Corpo do subprograma

leave
ret
```

As principais instruções são:

| Instrução         | Finalidade                           |
| ----------------- | ------------------------------------ |
| `pushq %rbp`      | Salva a base do frame anterior       |
| `movq %rsp, %rbp` | Estabelece a base do novo frame      |
| `subq`            | Reserva espaço para variáveis locais |
| `movq $0`         | Inicializa os slots locais           |
| `leave`           | Restaura a pilha e o frame anterior  |
| `ret`             | Retorna ao endereço de chamada       |

No bloco principal, o compilador exporta o símbolo `main`. Nos subprogramas, utiliza rótulos internos `.P<n>`.

Ao final do código gerado, é incluída a diretiva:

```asm
.section .note.GNU-stack,"",@progbits
```

Essa diretiva informa ao linker GNU que o objeto não necessita de uma pilha executável.

## 4.3. Estruturas de controle

O compilador gera rótulos locais para representar os desvios de fluxo. Os rótulos `.L<n>` são utilizados em estruturas de controle, enquanto `.P<n>` identifica subprogramas.

### 4.3.1. Condicional `if-then-else`

Código-fonte:

```pascal
if a > b then
    a := b
else
    b := a
```

Estrutura simplificada do Assembly:

```asm
# Avaliação da condição
testl %eax, %eax
jz .L1

# Comando do THEN
...

jmp .L2
.L1:

# Comando do ELSE
...

.L2:
```

O salto condicional `jz` transfere a execução para o ramo alternativo quando a condição resulta em zero.

### 4.3.2. Laço `while-do`

Código-fonte:

```pascal
while contador < limite do
    contador := contador + 1
```

Estrutura simplificada:

```asm
.L1:
    # Avaliação da condição
    ...
    testl %eax, %eax
    jz .L2

    # Corpo do laço
    ...

    jmp .L1
.L2:
```

O rótulo inicial representa o ponto de reavaliação da condição. O salto `jz` encerra o laço quando a expressão é falsa.

### 4.3.3. Laço `repeat-until`

Código-fonte:

```pascal
repeat
    contador := contador + 1
until contador >= limite
```

Estrutura simplificada:

```asm
.L1:
    # Corpo do laço
    ...

    # Avaliação da condição
    ...
    testl %eax, %eax
    jz .L1
```

A condição é avaliada depois da execução do corpo. O salto de retorno ocorre quando a expressão de `until` ainda é falsa.

## 4.4. Operações aritméticas inteiras

As operações inteiras utilizam registradores de uso geral de 32 bits.

| Operação           | Instrução Assembly               |
| ------------------ | -------------------------------- |
| Adição             | `addl`                           |
| Subtração          | `subl`                           |
| Multiplicação      | `imull`                          |
| Divisão inteira    | `idivl`                          |
| Resto da divisão   | `idivl`, com resultado em `%edx` |
| Conjunção booleana | `andl`                           |

Para a divisão inteira com sinal, o compilador utiliza `cltd` antes de `idivl`, estendendo o sinal de `%eax` para `%edx:%eax`.

Exemplo:

```asm
movl %eax, %r8d
movl %ecx, %eax
cltd
idivl %r8d
```

Na operação `MOD`, o conteúdo de `%edx` é transferido para `%eax`, pois esse registrador contém o resto da divisão.

## 4.5. Operações de ponto flutuante

As operações de ponto flutuante são implementadas com instruções SSE/SSE2.

Os registradores XMM utilizados são:

- `%xmm0`: primeiro operando ou resultado intermediário.
- `%xmm1`: segundo operando.

O sufixo da instrução identifica a precisão:

| Sufixo | Precisão                    |
| ------ | --------------------------- |
| `ss`   | Escalar de precisão simples |
| `sd`   | Escalar de precisão dupla   |

As operações são traduzidas conforme a tabela:

| Operação      | REAL      | DOUBLE    |
| ------------- | --------- | --------- |
| Adição        | `addss`   | `addsd`   |
| Subtração     | `subss`   | `subsd`   |
| Multiplicação | `mulss`   | `mulsd`   |
| Divisão       | `divss`   | `divsd`   |
| Comparação    | `ucomiss` | `ucomisd` |

## 4.6. Literais de ponto flutuante

Os literais `REAL` são convertidos durante a compilação com `strtof()`.

O valor binário é copiado para um inteiro de 32 bits com `memcpy()` e emitido como uma constante hexadecimal:

```asm
movl $0x40490fdb, %eax
```

A representação hexadecimal corresponde aos bits do valor IEEE-754 binary32.

Essa estratégia permite que o código gerado carregue diretamente a representação binária do literal, sem depender de uma conversão textual em tempo de execução.

## 4.7. Operações unárias

A negação aritmética é implementada de acordo com o tipo do operando:

| Tipo      | Instrução                |
| --------- | ------------------------ |
| `INTEGER` | `negl %eax`              |
| `REAL`    | `xorl $0x80000000, %eax` |
| `DOUBLE`  | `btcq $63, %rax`         |

Para os tipos de ponto flutuante, a negação é realizada pela inversão do bit de sinal da representação binária.

---

# 5. Guia de Compilação, Execução e Validação Automatizada

## 5.1. Requisitos de Ambiente

O projeto foi estruturado para ambientes POSIX com arquitetura x86-64 e ferramentas GNU.

### Requisitos principais

| Ferramenta ou requisito              | Finalidade                                    |
| ------------------------------------ | --------------------------------------------- |
| Compilador C                         | Compilar o código-fonte do MyPas              |
| `make`                               | Automatizar a compilação                      |
| Biblioteca POSIX                     | Disponibilizar operações de arquivo e sistema |
| GNU assembler (`as`)                 | Montar o Assembly gerado                      |
| GNU Compiler Collection (`cc`/`gcc`) | Compilar, montar e realizar a linkagem        |
| `objcopy`                            | Renomear o símbolo `main` nos testes          |
| Arquitetura x86-64                   | Executar o código gerado                      |

O arquivo `main.c` define:

```c
#define _POSIX_C_SOURCE 200809L
```

A implementação utiliza funções como `mkstemp()`, `fdopen()`, `fstat()`, `lstat()`, `rename()` e `unlink()`, disponíveis no ambiente POSIX.

O `Makefile` utiliza `CC` e `CFLAGS` e inclui os headers do diretório `include/`.

## 5.2. Interface de Linha de Comando

A interface do compilador possui a seguinte sintaxe:

```bash
./mypas input [output]
```

O primeiro argumento é obrigatório e corresponde ao programa-fonte. O segundo argumento é opcional e determina o arquivo de saída.

Exemplos:

```bash
./mypas programa.pas
```

Nesse caso, o Assembly será gravado no arquivo `a.out`.

Para especificar o destino:

```bash
./mypas programa.pas programa.s
```

A saída gerada é código Assembly, mesmo quando o nome padrão `a.out` é utilizado.

### 5.2.1. Compilação do projeto

Na raiz do repositório:

```bash
make
```

O comando gera o executável:

```text
mypas
```

Para remover os arquivos objeto:

```bash
make clean
```

Para remover também o executável:

```bash
make mostlyclean
```

### 5.2.2. Compilação de um programa Pascal

```bash
./mypas programa.pas programa.s
```

### 5.2.3. Montagem e linkagem

O arquivo produzido pode ser montado e ligado com o compilador GNU:

```bash
gcc -x assembler programa.s -o programa
```

A opção `-x assembler` informa explicitamente que a entrada deve ser interpretada como Assembly.

Para executar:

```bash
./programa
```

A saída do programa depende dos comandos presentes no código-fonte. O compilador não implementa, por si só, uma rotina de entrada ou saída Pascal.

## 5.2.4. Segurança na escrita do arquivo de saída

A implementação em `main.c` possui mecanismos para evitar sobrescritas inadequadas.

Antes da compilação, o programa:

1. Abre o arquivo de entrada.
2. Obtém seus metadados por `fstat()`.
3. Verifica o destino com `lstat()`, caso ele já exista.
4. Rejeita destinos que não sejam arquivos regulares.
5. Rejeita destinos que correspondam ao mesmo arquivo físico da entrada, utilizando dispositivo e inode.

A verificação impede que o arquivo-fonte seja sobrescrito acidentalmente pelo arquivo de saída.

### Escrita transacional

A saída não é escrita diretamente no destino final. O programa cria um arquivo temporário no mesmo diretório do destino, utilizando o padrão:

```text
.mypas-XXXXXX
```

O nome é produzido com `mkstemp()`.

Após a execução do parser, o programa verifica:

- Quantidade de erros sintáticos.
- Quantidade de erros semânticos.
- Erros de leitura da entrada.
- Erros de escrita da saída.

Somente quando não há erros e as operações de entrada e saída são concluídas com sucesso, o arquivo temporário é publicado por:

```c
rename(temporary, outputfname);
```

Caso a compilação falhe, o arquivo temporário é removido por `unlink()`.

Esse procedimento evita que uma compilação malsucedida destrua um arquivo de saída anterior. Como o temporário é criado no diretório do destino, a operação de renomeação ocorre no mesmo sistema de arquivos.

---

## 5.3. Validação Automatizada

A suíte de testes está localizada em:

```text
tests/check-mypas.sh
```

O script deve ser executado após a compilação do projeto:

```bash
make
sh tests/check-mypas.sh
```

O teste realiza uma verificação ponta a ponta, cobrindo a compilação do programa-fonte, montagem, linkagem e execução do binário resultante.

### 5.3.1. Fluxo do teste válido

O script cria um programa Pascal temporário que utiliza:

- Variáveis globais.
- Tipos `INTEGER`, `REAL`, `DOUBLE` e `BOOLEAN`.
- Procedimentos.
- Funções.
- Subprogramas aninhados.
- Parâmetros por referência.
- Expressões aritméticas e relacionais.
- Conversão implícita entre tipos numéricos.
- Estruturas `if-then-else`, `while-do` e `repeat-until`.

O Assembly gerado é montado com:

```bash
cc -x assembler -c a.out -o valid.o
```

Em seguida, o símbolo `main` é renomeado:

```bash
objcopy --redefine-sym main=pascal_main valid.o
```

Essa etapa permite que o objeto gerado seja ligado a um programa controlador escrito em C, que declara a função:

```c
extern int pascal_main(void);
```

O driver também consulta uma variável global exportada pelo compilador:

```c
extern int mypas_global_resultado;
```

O teste verifica se a execução termina com código de retorno zero e se a variável global `resultado` assume o valor esperado:

```c
return pascal_main() != 0 || mypas_global_resultado != 20;
```

### 5.3.2. Fluxo do teste inválido

O script também cria um programa com erros sintáticos e semânticos, incluindo:

- Expressão incompleta.
- Identificador não declarado.
- Atribuição de tipo incompatível.
- Condicional sem a palavra `then`.

O teste verifica se:

1. O compilador retorna status diferente de zero.
2. O arquivo de saída anterior permanece inalterado.
3. A saída inexistente não é criada quando a compilação falha.
4. A quantidade de erros sintáticos e semânticos corresponde ao esperado.
5. A chamada sem argumentos exibe a mensagem de uso.

A mensagem esperada para o programa inválido é:

```text
2 syntax error(s), 2 semantic error(s)
```

Ao final da execução bem-sucedida do script, é exibida a mensagem:

```text
MyPas execution and diagnostic checks passed.
```

---

## 5.4. Estudo de Caso

O seguinte programa sintetiza as principais construções verificadas pela suíte automatizada.

```pascal
program check(input, output);

var
    resultado: integer;
    fraction: real;
    total: double;
    ok: boolean;

procedure update(var value: integer);
var
    step: integer;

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

    while resultado < 17 do
        resultado := resultado + 1;

    repeat
        resultado := resultado - 1
    until resultado = 16;

    if ok then
        resultado := resultado + 4
    else
        resultado := -1
end.
```

### 5.4.1. Análise das construções

**Variáveis globais:** `resultado`, `fraction`, `total` e `ok` são declaradas no escopo principal e armazenadas na seção `.bss`.

**Passagem por referência:** o parâmetro `value` de `update` é declarado com `var`, permitindo que as modificações realizadas no procedimento afetem a variável global fornecida como argumento.

**Subprograma aninhado:** `twice` é declarado dentro de `update` e utiliza a variável `step`, que pertence ao escopo léxico externo.

**Função:** `twice` atribui o resultado à própria variável de função:

```pascal
twice := n * 2 + step
```

**Promoção numérica:** a expressão:

```pascal
total := fraction + 2;
```

combina um operando `REAL` com um operando `INTEGER`, promovendo o resultado para `DOUBLE`.

**Estruturas de controle:** o programa utiliza `while`, `repeat-until` e `if-then-else`.

### 5.4.2. Resultado esperado

O script automatizado verifica o valor final:

```text
resultado = 20
```

A sequência de operações é:

1. `17 div 5` resulta em `3`.
2. `17 mod 5` resulta em `2`.
3. A soma inicial resulta em `5`.
4. `update` adiciona `twice(3)`, cujo resultado é `3 * 2 + 4 = 10`.
5. `resultado` passa a ser `15`.
6. O laço `while` incrementa o valor até `17`.
7. O laço `repeat-until` decrementa o valor até `16`.
8. A condição `ok` é verdadeira, pois `total` resulta em `3.5`.
9. O ramo `then` adiciona `4`, produzindo `20`.

### 5.4.3. Trechos representativos do Assembly

O código exato depende dos rótulos e dos registradores utilizados durante a geração. Os trechos seguintes ilustram as instruções características do programa.

**Declaração de variável global:**

```asm
.bss
.balign 4
.globl mypas_global_resultado
mypas_global_resultado:
    .zero 4
```

**Prólogo de subprograma:**

```asm
.P1:
    pushq %rbp
    movq %rsp, %rbp
```

**Acesso ao escopo léxico externo:**

```asm
movq %rbp, %r10
movq 16(%r10), %r10
```

**Operação aritmética inteira:**

```asm
cltd
idivl %r8d
```

**Conversão de `INTEGER` para `REAL`:**

```asm
cvtsi2ssl %eax, %xmm0
movd %xmm0, %eax
```

**Comparação e desvio condicional:**

```asm
testl %eax, %eax
jz .L1
```

**Epílogo:**

```asm
leave
ret
```

---

# 6. Diagnóstico de Erros

## 6.1. Diagnósticos

Os erros são enviados para `stderr`.

O formato padrão utilizado é:

```text
line <N>: <mensagem>
```

O compilador mantém dois contadores independentes:

| Contador     | Significado                    |
| ------------ | ------------------------------ |
| `syn_errors` | Quantidade de erros sintáticos |
| `sem_errors` | Quantidade de erros semânticos |

Os erros sintáticos são registrados pela rotina `syntax()`. Os erros semânticos são registrados por `semantic()`.

Ao final da compilação, quando há erros sintáticos ou semânticos, o programa apresenta um sumário:

```text
<N> syntax error(s), <M> semantic error(s)
```

O executável retorna `EXIT_FAILURE` quando a compilação não é concluída com sucesso.

## 6.2. Exemplos de erros

### Identificador não declarado

Código:

```pascal
begin
    resultado := 10
end
```

Se `resultado` não estiver declarado no escopo acessível, será produzido um diagnóstico semântico:

```text
line <N>: undeclared identifier 'resultado'
```

### Atribuição incompatível

Código:

```pascal
var
    valor: integer;
begin
    valor := true
end
```

O compilador identifica a incompatibilidade entre `INTEGER` e `BOOLEAN`:

```text
line <N>: incompatible assignment to 'valor'
```

### Tipo inadequado em uma condição

Código:

```pascal
if contador then
    contador := 1
```

Uma condição deve resultar em `BOOLEAN`. Caso contrário, é produzido:

```text
line <N>: condition must be boolean
```

### Quantidade incorreta de argumentos

O compilador verifica a quantidade de argumentos recebidos em relação à quantidade de parâmetros formais declarados.

Um exemplo de diagnóstico é:

```text
line <N>: 'rotina' expects 2 argument(s), got 1
```

---

# 7. Estrutura de Arquivos

A organização relevante do repositório para o compilador MyPas é:

```text
EraldoLexer/
│
├── include/
│   ├── tokens.h
│   ├── keywords.h
│   ├── lexer.h
│   ├── parser.h
│   └── symtab.h
│
├── tests/
│   └── check-mypas.sh
│
├── myBC/
│   └── [componente separado do compilador MyPas]
│
├── main.c
├── lexer.c
├── keywords.c
├── parser.c
├── symtab.c
├── Makefile
├── test-pas.pas
├── test-expr.txt
└── README.md
```

## 7.1. Responsabilidades dos arquivos

| Arquivo                | Descrição                                                     |
| ---------------------- | ------------------------------------------------------------- |
| `main.c`               | Inicialização do compilador, CLI e controle de arquivos       |
| `lexer.c`              | Implementação do scanner                                      |
| `keywords.c`           | Lista e consulta de palavras reservadas                       |
| `parser.c`             | Parser, semântica e geração de Assembly                       |
| `symtab.c`             | Implementação da tabela de símbolos                           |
| `include/tokens.h`     | Tokens léxicos básicos                                        |
| `include/keywords.h`   | Tokens das palavras reservadas                                |
| `include/lexer.h`      | Interface do scanner e limite dos lexemas                     |
| `include/parser.h`     | Interface do parser                                           |
| `include/symtab.h`     | Tipos e estruturas da tabela de símbolos                      |
| `Makefile`             | Regras de compilação                                          |
| `tests/check-mypas.sh` | Testes automatizados de execução e diagnóstico                |
| `test-pas.pas`         | Programa Pascal de teste                                      |
| `test-expr.txt`        | Entrada textual de teste de expressões                        |
| `myBC/`                | Componente independente, fora do pipeline descrito para MyPas |

---

## Considerações finais

O MyPas constitui uma implementação didática de um compilador para um subconjunto tipado de Pascal, reunindo análise léxica, análise sintática descendente recursiva, verificação semântica, gerenciamento de escopos léxicos e geração de código Assembly x86-64.

A integração dessas etapas permite observar concretamente a relação entre construções de uma linguagem de alto nível e sua tradução para instruções de máquina. Em particular, a implementação de funções e procedimentos aninhados demonstra o uso de registros de ativação, passagem de parâmetros e elos estáticos para representar ambientes léxicos.

O sistema também apresenta mecanismos relevantes de engenharia de software, como controle de erros, gerenciamento de memória associado à tabela de símbolos e publicação da saída por meio de arquivo temporário.

As limitações documentadas delimitam o subconjunto efetivamente suportado e estabelecem uma base objetiva para futuras extensões, como a implementação de novos operadores, tipos estruturados, procedimentos de entrada e saída e verificações semânticas adicionais.

**MyPas — Compilador de um subconjunto de Pascal para Assembly x86-64.**
