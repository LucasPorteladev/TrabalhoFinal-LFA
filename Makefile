CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2
PYTHON ?= python3
COMUM = $(wildcard src/comum/*.c src/exercicio*/*.c)
CABECALHOS = $(wildcard src/comum/*.h src/exercicio*/*.h)
MENU = src/interface/menu.c src/interface/arquivos_entrada.c

.PHONY: all web clean
all: bin/lfa

bin:
	mkdir -p bin

bin/lfa: $(COMUM) $(MENU) $(CABECALHOS) src/interface/arquivos_entrada.h | bin
	$(CC) $(CFLAGS) $(COMUM) $(MENU) -o $@

bin/lfa_lote: $(COMUM) src/interface/lote.c $(CABECALHOS) | bin
	$(CC) $(CFLAGS) $(COMUM) src/interface/lote.c -o $@

web: bin/lfa_lote
	$(PYTHON) web/servidor.py --motor bin/lfa_lote

clean:
	rm -f bin/lfa bin/lfa_lote
