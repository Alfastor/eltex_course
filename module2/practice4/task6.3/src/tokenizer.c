#include "tokenizer.h"

#include <ctype.h>
#include <stdlib.h>

int tokenize(const char *expr, Token *tokens, int max_tokens)
{
    int count = 0;
    int i = 0;

    if (expr == NULL || tokens == NULL || max_tokens < 1) {
        return -1;
    }

    while (expr[i] != '\0') {
        unsigned char current = (unsigned char)expr[i];

        if (isspace(current)) {
            ++i;
            continue;
        }

        if (count >= max_tokens - 1) {
            return -1;
        }

        if (isdigit(current) ||
            (current == '.' && isdigit((unsigned char)expr[i + 1]))) {
            char *endptr = NULL;
            tokens[count].type = TOKEN_NUMBER;
            tokens[count].value = strtod(&expr[i], &endptr);
            if (endptr == &expr[i]) {
                return -1;
            }
            tokens[count].operator_symbol = '\0';
            i += (int)(endptr - &expr[i]);
            ++count;
            continue;
        }

        if (current == '(') {
            tokens[count].type = TOKEN_LPAREN;
            tokens[count].operator_symbol = '\0';
        } else if (current == ')') {
            tokens[count].type = TOKEN_RPAREN;
            tokens[count].operator_symbol = '\0';
        } else if (ispunct(current) && current != '.') {
            tokens[count].type = TOKEN_OPERATOR;
            tokens[count].operator_symbol = (char)current;
        } else {
            return -1;
        }

        tokens[count].value = 0.0;
        ++count;
        ++i;
    }

    tokens[count].type = TOKEN_EOF;
    tokens[count].value = 0.0;
    tokens[count].operator_symbol = '\0';
    return count;
}
