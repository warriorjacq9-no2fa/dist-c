CC = gcc
CFLAGS = -O0 -Wall -Wextra -g \
    -Iinclude \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer

LD = $(CC)
LDFLAGS = -O0 \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer
LIBS = 

OBJS = \
common/ast.o \
common/dict.o \
common/strings.o \
\
parser/lexer.o \
parser/parser.o \
parser/strings.o \
\
symbols/symbols.o \
symbols/test.o \
symbols/types.o \
\
main.o

HEADERS = \
include/common/ast.h \
include/common/dict.h \
\
include/parser/lexer.h \
include/parser/parser.h \
\
include/symbols/symbols.h \
include/symbols/types.h

.PHONY: all test clean

all: main

test: main
	./main test.dc 2>out.asm 1>out.log
	nasm -f elf64 -F dwarf -g out.asm -o out.o
	ld out.o -o out
	- ./out $(ARG)

main: $(OBJS)
	$(LD) $(LDFLAGS) $^ -o $@ $(LIBS)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJS) main out out.o out.asm out.log