#ifndef TOKENIZER_H
#define TOKENIZER_H

#include <stdbool.h>

#define MAX_TOKENS 128
#define MAX_LINE_LEN 4096

typedef enum {
    TOKEN_OK = 0,
    TOKEN_EMPTY,
    TOKEN_UNMATCHED_QUOTE,
    TOKEN_TOO_MANY
} TokenResult;

typedef struct {
    char *items[MAX_TOKENS];
    int count;
    bool is_background;
    char storage[MAX_LINE_LEN + 2];
} Tokens;

TokenResult tokenize_line(const char *line, Tokens *out);
void build_command_line(const char *program, char *const args[], int arg_count,
                        char *out, int out_size);

#endif /* TOKENIZER_H */
