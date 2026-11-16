#include "testar_palavras.h"
#include "../comum/operacoes_auxiliares.h"
#include <stdlib.h>
#include <string.h>

int testar_simbolos(const Automato *a, const char *const *simbolos, size_t quantidade, int *aceita, Erro *erro)
{
    unsigned char *atual = NULL, *proximo = NULL;
    size_t n = a->estados.quantidade, i, j;
    int ok = 0;
    *aceita = 0;
    if (!automato_validar(a, erro)) return 0;
    atual = calloc(n, 1); proximo = calloc(n, 1);
    if (!atual || !proximo) { erro_definir(erro, "Memoria insuficiente."); goto fim; }
    for (i = 0; i < a->iniciais.quantidade; ++i)
        atual[automato_indice_estado(a, a->iniciais.itens[i])] = 1;
    /* Inclui movimentos sem consumo antes do primeiro simbolo e apos cada passo. */
    automato_fecho_lambda(a, atual);
    for (i = 0; i < quantidade; ++i) {
        if (!lista_contem(&a->alfabeto, simbolos[i])) { ok = 1; goto fim; }
        memset(proximo, 0, n);
        for (j = 0; j < a->quantidade_transicoes; ++j) {
            const Transicao *t = &a->transicoes[j];
            if (!strcmp(t->simbolo, simbolos[i]) && atual[automato_indice_estado(a, t->origem)])
                proximo[automato_indice_estado(a, t->destino)] = 1;
        }
        automato_fecho_lambda(a, proximo);
        { unsigned char *troca = atual; atual = proximo; proximo = troca; }
    }
    for (i = 0; i < a->finais.quantidade; ++i)
        if (atual[automato_indice_estado(a, a->finais.itens[i])]) { *aceita = 1; break; }
    ok = 1;
fim:
    free(atual); free(proximo);
    return ok;
}

int palavra_exige_tokens(const Automato *a)
{
    size_t i;
    for (i = 0; i < a->alfabeto.quantidade; ++i) {
        const unsigned char *p = (const unsigned char *)a->alfabeto.itens[i];
        size_t caracteres = 0;
        for (; *p; ++p) if ((*p & 0xC0) != 0x80) ++caracteres;
        if (caracteres != 1) return 1;
    }
    return 0;
}

int testar_palavra(const Automato *a, const char *texto, int *aceita, Erro *erro)
{
    char **tokens = NULL;
    const unsigned char *p = (const unsigned char *)texto;
    size_t quantidade = 0, tamanho = strlen(texto), i;
    int separar = palavra_exige_tokens(a), ok = 0;
    *aceita = 0;
    if (!utf8_valido(texto)) return erro_definir(erro, "Palavra nao esta em UTF-8 valido.");
    if (tamanho) {
        tokens = memoria_vetor(NULL, tamanho, sizeof *tokens);
        if (!tokens) return erro_definir(erro, "Memoria insuficiente.");
    }
    while (*p) {
        const unsigned char *inicio;
        size_t bytes;
        if (separar) {
            while (*p && strchr(" \t\r\n", *p)) ++p;
            if (!*p) break;
            inicio = p;
            while (*p && !strchr(" \t\r\n", *p)) ++p;
            bytes = (size_t)(p - inicio);
        } else {
            inicio = p;
            bytes = *p < 0x80 ? 1 : *p < 0xE0 ? 2 : *p < 0xF0 ? 3 : 4;
            p += bytes;
        }
        tokens[quantidade] = malloc(bytes + 1);
        if (!tokens[quantidade]) { erro_definir(erro, "Memoria insuficiente."); goto fim; }
        memcpy(tokens[quantidade], inicio, bytes); tokens[quantidade++][bytes] = 0;
    }
    ok = testar_simbolos(a, (const char *const *)tokens, quantidade, aceita, erro);
fim:
    for (i = 0; i < quantidade; ++i) free(tokens[i]);
    free(tokens);
    return ok;
}
