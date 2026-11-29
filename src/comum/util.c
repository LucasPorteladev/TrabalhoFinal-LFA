#include "util.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Guarda a mensagem quando solicitada e retorna zero para indicar falha. */
int erro_definir(Erro *erro, const char *formato, ...)
{
    if (erro) {
        va_list argumentos;
        va_start(argumentos, formato);
        vsnprintf(erro->mensagem, sizeof erro->mensagem, formato, argumentos);
        va_end(argumentos);
    }
    return 0;
}

/* Redimensiona o vetor após verificar se o tamanho total cabe em size_t. */
void *memoria_vetor(void *anterior, size_t quantidade, size_t tamanho)
{
    if (!tamanho || quantidade > SIZE_MAX / tamanho) return NULL;
    return realloc(anterior, quantidade * tamanho);
}

/* Aloca uma cópia independente da string, incluindo o terminador. */
char *texto_copiar(const char *texto)
{
    size_t tamanho = strlen(texto) + 1;
    char *copia = malloc(tamanho);
    if (copia) memcpy(copia, texto, tamanho);
    return copia;
}

/* Verifica as sequências de bytes e a validade de cada ponto de código Unicode. */
int utf8_valido(const char *texto)
{
    const unsigned char *p = (const unsigned char *)texto;
    while (*p) {
        unsigned codigo, minimo;
        size_t restantes;
        if (*p < 0x80) { ++p; continue; }
        if (*p >= 0xC2 && *p <= 0xDF) {
            codigo = *p & 0x1F; restantes = 1; minimo = 0x80;
        } else if (*p >= 0xE0 && *p <= 0xEF) {
            codigo = *p & 0x0F; restantes = 2; minimo = 0x800;
        } else if (*p >= 0xF0 && *p <= 0xF4) {
            codigo = *p & 0x07; restantes = 3; minimo = 0x10000;
        } else return 0;
        ++p;
        while (restantes--) {
            if (*p < 0x80 || *p > 0xBF) return 0;
            codigo = (codigo << 6) | (*p++ & 0x3F);
        }
        if (codigo < minimo || codigo > 0x10FFFF ||
            (codigo >= 0xD800 && codigo <= 0xDFFF)) return 0;
    }
    return 1;
}

/* Aumenta a capacidade quando necessário e concatena mantendo o byte NUL final. */
int buffer_adicionar(Buffer *buffer, const char *texto, Erro *erro)
{
    size_t tamanho = strlen(texto), necessario;
    if (tamanho >= SIZE_MAX - buffer->tamanho)
        return erro_definir(erro, "Texto grande demais.");
    necessario = buffer->tamanho + tamanho + 1;
    if (necessario > buffer->capacidade) {
        size_t capacidade = buffer->capacidade ? buffer->capacidade : 128;
        char *novo;
        while (capacidade < necessario) {
            if (capacidade > SIZE_MAX / 2) { capacidade = necessario; break; }
            capacidade *= 2;
        }
        novo = realloc(buffer->dados, capacidade);
        if (!novo) return erro_definir(erro, "Memoria insuficiente.");
        buffer->dados = novo;
        buffer->capacidade = capacidade;
    }
    memcpy(buffer->dados + buffer->tamanho, texto, tamanho + 1);
    buffer->tamanho += tamanho;
    return 1;
}

/* Usa a concatenação de texto para acrescentar um único byte ao buffer. */
int buffer_caractere(Buffer *buffer, char caractere, Erro *erro)
{
    char texto[2] = {caractere, '\0'};
    return buffer_adicionar(buffer, texto, erro);
}

/* Libera o texto e reinicia o buffer para permitir sua reutilização. */
void buffer_liberar(Buffer *buffer)
{
    free(buffer->dados);
    memset(buffer, 0, sizeof *buffer);
}
