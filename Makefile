CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2
COMUM = $(wildcard src/comum/*.c src/exercicio*/*.c)

.PHONY: all testar sanitizar gui clean
all: bin/lfa

bin:
	mkdir -p bin

bin/lfa: $(COMUM) src/main.c src/interface/menu.c src/interface/arquivos_exemplos.c $(wildcard src/comum/*.h src/exercicio*/*.h src/interface/*.h) | bin
	$(CC) $(CFLAGS) $(COMUM) src/main.c src/interface/menu.c src/interface/arquivos_exemplos.c -o $@

bin/test_conversao: $(COMUM) testes/test_conversao.c testes/test_operacoes.c testes/test_exportacao.c testes/casos.h $(wildcard src/comum/*.h src/exercicio*/*.h) | bin
	$(CC) $(CFLAGS) $(COMUM) testes/test_conversao.c testes/test_operacoes.c testes/test_exportacao.c -o $@

testar: bin/test_conversao
	./bin/test_conversao testes

sanitizar: | bin
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer $(COMUM) testes/test_conversao.c testes/test_operacoes.c testes/test_exportacao.c -o bin/test_sanitizado
	./bin/test_sanitizado testes

# Este alvo requer GCC/MinGW-w64 para Windows.
gui: | bin
	$(CC) $(CFLAGS) -mwindows $(COMUM) src/interface/grafica_windows.c -o bin/lfa_gui.exe -lcomdlg32 -lgdi32 -luser32 -lm

clean:
	rm -f bin/lfa bin/test_conversao bin/test_sanitizado bin/lfa_gui.exe
