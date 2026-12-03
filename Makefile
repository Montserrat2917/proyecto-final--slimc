# Makefile - SlimC Analyzer (Flex + Bison + GCC)
CC     = gcc
CFLAGS = -Wall

all: slimc

parser.tab.c parser.tab.h: parser.y tabla_simbolos.h
	bison -d parser.y

lex.yy.c: lexer.l parser.tab.h
	flex lexer.l

slimc: parser.tab.c lex.yy.c tabla_simbolos.c tabla_simbolos.h
	$(CC) $(CFLAGS) -o slimc parser.tab.c lex.yy.c tabla_simbolos.c

test: slimc
	@echo "##### correcto.c (debe dar ACCEPT) #####"
	-./slimc correcto.c
	@echo
	@echo "##### errores.c (debe reportar 7 errores semanticos) #####"
	-./slimc errores.c
	@echo
	@echo "##### errores_lexsin.c (errores lexicos y sintacticos) #####"
	-./slimc errores_lexsin.c

clean:
	rm -f slimc parser.tab.c parser.tab.h lex.yy.c

.PHONY: all test clean
