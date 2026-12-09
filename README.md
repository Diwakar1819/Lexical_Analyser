# C Lexical Analyzer

A small C program that reads a source file and prints its tokens in source
order. It recognizes C keywords, identifiers, numeric/string/character
constants, preprocessor lines, operators, and delimiters. Whitespace and
comments are skipped.

## Build and run

```sh
make
./lexer path/to/program.c
make clean
```

## Scope

This is a lexer with basic delimiter checks, not a C compiler or parser. It
does not validate grammar or reliably detect missing semicolons. The supplied
project brief references an official flowchart and tables that were not
provided, so exact labels, required function names, and the expected
missing-semicolon rules still need to be checked against that specification.
