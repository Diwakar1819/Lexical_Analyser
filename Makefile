CC = cc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic

.PHONY: all clean

all: lexer

lexer: lexer.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f lexer
