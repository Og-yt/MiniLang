#ifndef MINILANG_PARSER_H
#define MINILANG_PARSER_H

#include <stdio.h>

int parse_minilang(FILE *input, FILE *output, FILE *errors);
int minilang_strlen_stream(FILE *input, FILE *output, FILE *errors);
int run_minilang(FILE *input, FILE *output, FILE *errors);

#endif
