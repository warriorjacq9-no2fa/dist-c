CC = gcc
CFLAGS = -O0 -Wall -Wextra -g# \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer

LD = $(CC)
LDFLAGS = -O0# \
    -fsanitize=address,undefined \
    -fno-omit-frame-pointer
LIBS = 

OBJS = \
parser.o \
lexer.o \
ast.o \
dict.o \
compiler.o \
main.o

.PHONY: all clean

all: main

main: $(OBJS)
	$(LD) $(LDFLAGS) $^ -o $@ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $^ -o $@

clean:
	rm -rf $(OBJS) main