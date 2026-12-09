CC = gcc
CFLAGS = -O0 -Wall -Wextra -g \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer

LD = $(CC)
LDFLAGS = -O0 \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer
LIBS = 

OBJS = \
frontend/parser.o \
frontend/lexer.o \
frontend/ast.o \
backend/dict.o \
backend/compiler.o \
backend/symbols.o \
backend/types.o \
main.o

.PHONY: all test clean

all: main

test: main
	./main test.dc 2>out.asm 1>out.log
	nasm -f elf64 -F dwarf -g out.asm -o out.o
	ld out.o -o out
	- ./out $(ARG)

main: $(OBJS)
	$(LD) $(LDFLAGS) $^ -o $@ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $^ -o $@

clean:
	rm -rf $(OBJS) main out out.o out.asm out.log