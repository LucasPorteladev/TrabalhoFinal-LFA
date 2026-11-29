#include "testar_palavras.h"
#include "../comum/arquivos_json.h"
#include "../comum/operacoes_auxiliares.h"
#include <stdlib.h>
#include <string.h>

static const char separadores[] = " \t\r\n";

/* Percorre os estados possíveis e aceita se alcançar um final ao consumir a palavra. */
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

/* Detecta se o alfabeto tem algum símbolo com mais de um ponto de código Unicode. */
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

/* Identifica se espaços, tabulações ou quebras de linha fazem parte dos símbolos. */
static int alfabeto_contem_separadores(const Automato *a)
{
    size_t i;
    for (i = 0; i < a->alfabeto.quantidade; ++i)
        if (strpbrk(a->alfabeto.itens[i], separadores)) return 1;
    return 0;
}

typedef struct {
    const char *simbolo;
    size_t bytes;
    int leituras;
} Segmento;

/* Preserva separadores que fazem parte dos símbolos. Percorre os sufixos do
   fim para o início e conta até duas segmentações para detectar ambiguidade. */
static int testar_texto_literal(const Automato *a, const char *texto, size_t tamanho, int *aceita, Erro *erro)
{
    Segmento *segmentos = calloc(tamanho + 1, sizeof *segmentos);
    const char **simbolos = NULL;
    size_t i, j, quantidade = 0;
    int ok;
    if (!segmentos) return erro_definir(erro, "Memoria insuficiente.");
    segmentos[tamanho].leituras = 1;
    for (i = tamanho; i-- > 0;) {
        Segmento *atual = &segmentos[i];
        for (j = 0; j < a->alfabeto.quantidade; ++j) {
            const char *simbolo = a->alfabeto.itens[j];
            size_t bytes = strlen(simbolo);
            if (!bytes || bytes > tamanho - i || !segmentos[i + bytes].leituras ||
                memcmp(texto + i, simbolo, bytes)) continue;
            atual->leituras += segmentos[i + bytes].leituras;
            atual->simbolo = simbolo;
            atual->bytes = bytes;
            if (atual->leituras > 1) { atual->leituras = 2; break; }
        }
    }
    if (!segmentos[0].leituras) {
        /* O texto inteiro tambem esta fora do alfabeto neste caso. */
        ok = testar_simbolos(a, &texto, 1, aceita, erro);
    } else if (segmentos[0].leituras > 1) {
        ok = erro_definir(erro, "Palavra ambigua. Informe a sequencia de simbolos em JSON.");
    } else {
        for (i = 0; i < tamanho; i += segmentos[i].bytes) ++quantidade;
        simbolos = memoria_vetor(NULL, quantidade, sizeof *simbolos);
        if (!simbolos) ok = erro_definir(erro, "Memoria insuficiente.");
        else {
            for (i = 0, j = 0; i < tamanho; i += segmentos[i].bytes) simbolos[j++] = segmentos[i].simbolo;
            ok = testar_simbolos(a, simbolos, quantidade, aceita, erro);
        }
    }
    free(simbolos);
    free(segmentos);
    return ok;
}

/* Interpreta a palavra em texto conforme o alfabeto e passa os símbolos à simulação. */
int testar_palavra(const Automato *a, const char *texto, int *aceita, Erro *erro)
{
    char **tokens = NULL;
    const unsigned char *p = (const unsigned char *)texto;
    size_t quantidade = 0, tamanho = strlen(texto), i;
    int separar = palavra_exige_tokens(a), ok = 0;
    *aceita = 0;
    if (!utf8_valido(texto)) return erro_definir(erro, "Palavra nao esta em UTF-8 valido.");
    if (separar && tamanho && alfabeto_contem_separadores(a))
        return testar_texto_literal(a, texto, tamanho, aceita, erro);
    if (tamanho) {
        tokens = memoria_vetor(NULL, tamanho, sizeof *tokens);
        if (!tokens) return erro_definir(erro, "Memoria insuficiente.");
    }
    while (*p) {
        const unsigned char *inicio;
        size_t bytes;
        if (separar) {
            while (*p && strchr(separadores, *p)) ++p;
            if (!*p) break;
            inicio = p;
            while (*p && !strchr(separadores, *p)) ++p;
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

/* Testa a sequência de símbolos na ordem informada, incluindo repetições. */
int testar_palavra_json(const Automato *a, const char *texto, int *aceita, Erro *erro)
{
    ListaStrings simbolos = {0};
    int ok;
    *aceita = 0;
    if (!ler_sequencia_json(texto, &simbolos, erro)) return 0;
    ok = testar_simbolos(a, (const char *const *)simbolos.itens, simbolos.quantidade, aceita, erro);
    lista_liberar(&simbolos);
    return ok;
}

/* Escolhe entre texto livre e sequência JSON pelo prefixo usado no terminal. */
int testar_consulta(const Automato *a, const char *texto, int *aceita, Erro *erro)
{
    const char prefixo[] = ":json ";
    if (!strncmp(texto, prefixo, sizeof prefixo - 1))
        return testar_palavra_json(a, texto + sizeof prefixo - 1, aceita, erro);
    return testar_palavra(a, texto, aceita, erro);
}
