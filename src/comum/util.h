#ifndef LFA_UTIL_H
#define LFA_UTIL_H

#include <stddef.h>

typedef struct { char mensagem[512]; } Erro;
typedef struct { char *dados; size_t tamanho, capacidade; } Buffer;

int erro_definir(Erro *erro, const char *formato, ...);
void *memoria_vetor(void *anterior, size_t quantidade, size_t tamanho);
char *texto_copiar(const char *texto);
int utf8_valido(const char *texto);
int buffer_adicionar(Buffer *buffer, const char *texto, Erro *erro);
int buffer_caractere(Buffer *buffer, char caractere, Erro *erro);
void buffer_liberar(Buffer *buffer);

#endif
