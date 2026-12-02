#include "tokenizer.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

TokenResult tokenize_line(const char *line, Tokens *out) {
    memset(out, 0, sizeof(*out));

    bool has_non_ws = false;
    for (const char *p = line; *p != '\0'; p++) {
        if (!isspace((unsigned char)*p)) {
            has_non_ws = true;
            break;
        }
    }
    if (!has_non_ws) {
        return TOKEN_EMPTY;
    }

    int s_idx = 0;
    bool in_quotes = false;
    bool in_token = false;
    bool last_was_quoted = false;
    int token_start = 0;

    for (const char *p = line; *p != '\0' && s_idx < MAX_LINE_LEN; p++) {
        char ch = *p;

        if (!in_quotes && isspace((unsigned char)ch)) {
            if (in_token) {
                out->storage[s_idx++] = '\0';
                if (out->count >= MAX_TOKENS) {
                    return TOKEN_TOO_MANY;
                }
                out->items[out->count++] = &out->storage[token_start];
                in_token = false;
            }
            continue;
        }

        if (ch == '"' && !in_quotes) {
            if (!in_token) {
                token_start = s_idx;
                in_token = true;
            }
            in_quotes = true;
            last_was_quoted = true;
            continue;
        }

        if (ch == '"' && in_quotes) {
            in_quotes = false;
            out->storage[s_idx++] = '\0';
            if (out->count >= MAX_TOKENS) {
                return TOKEN_TOO_MANY;
            }
            out->items[out->count++] = &out->storage[token_start];
            in_token = false;
            continue;
        }

        if (!in_token) {
            token_start = s_idx;
            in_token = true;
            last_was_quoted = false;
        }
        out->storage[s_idx++] = ch;
    }

    if (in_quotes) {
        return TOKEN_UNMATCHED_QUOTE;
    }

    if (in_token) {
        out->storage[s_idx++] = '\0';
        if (out->count >= MAX_TOKENS) {
            return TOKEN_TOO_MANY;
        }
        out->items[out->count++] = &out->storage[token_start];
        last_was_quoted = false;
    }

    if (out->count == 0) {
        return TOKEN_EMPTY;
    }

    char *last = out->items[out->count - 1];
    size_t last_len = strlen(last);
    if (strcmp(last, "&") == 0) {
        out->is_background = true;
        out->count--;
    } else if (!last_was_quoted && last_len > 1 && last[last_len - 1] == '&') {
        last[last_len - 1] = '\0';
        out->is_background = true;
    }

    if (out->count == 0) {
        return TOKEN_EMPTY;
    }

    return TOKEN_OK;
}

static void append_quoted_arg(char *out, int out_size, int *pos, const char *arg, bool first) {
    if (!first && *pos < out_size - 1) {
        out[(*pos)++] = ' ';
    }

    bool needs_quotes = (*arg == '\0');
    for (const char *p = arg; *p != '\0'; p++) {
        if (isspace((unsigned char)*p) || *p == '"') {
            needs_quotes = true;
            break;
        }
    }

    if (needs_quotes && *pos < out_size - 1) {
        out[(*pos)++] = '"';
    }
    for (const char *p = arg; *p != '\0' && *pos < out_size - 2; p++) {
        if (*p == '"') {
            out[(*pos)++] = '\\';
        }
        out[(*pos)++] = *p;
    }
    if (needs_quotes && *pos < out_size - 1) {
        out[(*pos)++] = '"';
    }
    out[*pos] = '\0';
}

void build_command_line(const char *program, char *const args[], int arg_count,
                        char *out, int out_size) {
    int pos = 0;
    out[0] = '\0';
    append_quoted_arg(out, out_size, &pos, program, true);
    for (int i = 0; i < arg_count; i++) {
        append_quoted_arg(out, out_size, &pos, args[i], false);
    }
}
