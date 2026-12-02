#ifndef COMMANDS_H
#define COMMANDS_H

#include <stdbool.h>
#include "platform.h"
#include "tokenizer.h"

/* Returns true if the shell handled a built-in command (including exit via *should_exit). */
bool try_run_builtin(const Tokens *tokens, ProcessList *processes, bool *should_exit);

#endif /* COMMANDS_H */
