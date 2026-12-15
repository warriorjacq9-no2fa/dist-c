CC = gcc
CFLAGS = -O0 -Wall -Wextra -g \
    -Iinclude -MMD -MP \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer

LD = $(CC)
LDFLAGS = -O0 \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer
LIBS = 

SRCS = \
common/ast.c \
common/dict.c \
common/strings.c \
common/util.c \
common/vec.c \
\
parser/lexer.c \
parser/parser.c \
parser/strings.c \
\
symbols/symbols.c \
symbols/test.c \
symbols/types.c \
\
main.c

OBJS = $(SRCS:.c=.o)
DEPS = $(SRCS:.c=.d)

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
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJS) $(DEPS) main out out.o out.asm out.log

-include $(DEPS)