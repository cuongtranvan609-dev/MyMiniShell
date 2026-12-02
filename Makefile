CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -O2
TARGET  = myShell.exe
SRCS    = src/main.c src/shell.c src/commands.c src/platform.c src/tokenizer.c
OBJS    = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	del /Q $(subst /,\,$(OBJS)) $(TARGET) 2>nul || rm -f $(OBJS) $(TARGET)

.PHONY: all clean
