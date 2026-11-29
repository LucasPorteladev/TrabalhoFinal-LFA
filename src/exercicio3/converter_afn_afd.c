#include "converter_afn_afd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Localiza o estado para acessar sua posição no vetor do subconjunto. */
static size_t indice_estado(const Automato *automato, const char *nome)
{
    size_t i;
    for (i = 0; i < automato->estados.quantidade; ++i)
        if (strcmp(automato->estados.itens[i], nome) == 0) return i;
    return automato->estados.quantidade;
}

/* Cada byte indica se o estado correspondente pertence ao conjunto.
   Acrescentamos destinos lambda ate nenhuma alteracao ocorrer. */
static void fecho_lambda(const Automato *automato, unsigned char *conjunto)
{
    int mudou;
    do {
        size_t i;
        mudou = 0;
        for (i = 0; i < automato->quantidade_transicoes; ++i) {
            const Transicao *t = &automato->transicoes[i];
            size_t origem, destino;
            if (!simbolo_lambda(t->simbolo)) continue;
            origem = indice_estado(automato, t->origem);
            destino = indice_estado(automato, t->destino);
            if (conjunto[origem] && !conjunto[destino]) { conjunto[destino] = 1; mudou = 1; }
        }
    } while (mudou);
}

/* Guarda uma cópia do subconjunto recém-descoberto e dá a ele um nome no AFD. */
static int registrar_conjunto(unsigned char ***conjuntos, size_t *quantidade,
                              const unsigned char *novo, size_t estados,
                              Automato *afd, Erro *erro)
{
    unsigned char **vetor, *copia = malloc(estados);
    char nome[64];
    if (!copia) return erro_definir(erro, "Memoria insuficiente para conjunto.");
    memcpy(copia, novo, estados);
    vetor = memoria_vetor(*conjuntos, *quantidade + 1, sizeof *vetor);
    if (!vetor) { free(copia); return erro_definir(erro, "Memoria insuficiente."); }
    *conjuntos = vetor;
    vetor[*quantidade] = copia;
    snprintf(nome, sizeof nome, "D%zu", *quantidade);
    ++*quantidade;
    return lista_adicionar(&afd->estados, nome, erro);
}

/* Determiniza o AFN por construção de subconjuntos, incluindo os fechos λ. */
int converter_afn_afd(const Automato *entrada, Automato *saida, Erro *erro)
{
    Automato afd;
    unsigned char **conjuntos = NULL, *proximo = NULL;
    size_t quantidade = 0, cabeca, i, j, estados = entrada->estados.quantidade;
    int ok = 0;
    if (entrada == saida) return erro_definir(erro, "Entrada e saida devem ser objetos diferentes.");
    if (!automato_validar(entrada, erro)) return 0;
    automato_inicializar(&afd);
    proximo = calloc(estados, 1);
    if (!proximo) { erro_definir(erro, "Memoria insuficiente."); goto fim; }
    for (i = 0; i < entrada->alfabeto.quantidade; ++i)
        if (!lista_adicionar(&afd.alfabeto, entrada->alfabeto.itens[i], erro)) goto fim;
    for (i = 0; i < entrada->iniciais.quantidade; ++i)
        proximo[indice_estado(entrada, entrada->iniciais.itens[i])] = 1;
    /* D0 representa o fecho λ do conjunto de estados iniciais do AFN. */
    fecho_lambda(entrada, proximo);
    if (!registrar_conjunto(&conjuntos, &quantidade, proximo, estados, &afd, erro) ||
        !lista_adicionar(&afd.iniciais, "D0", erro)) goto fim;
    /* Cada conjunto descoberto vira um estado D; a fila cresce durante a busca. */
    for (cabeca = 0; cabeca < quantidade; ++cabeca) {
        const unsigned char *atual = conjuntos[cabeca];
        for (i = 0; i < entrada->finais.quantidade; ++i)
            if (atual[indice_estado(entrada, entrada->finais.itens[i])]) {
                if (!lista_adicionar(&afd.finais, afd.estados.itens[cabeca], erro)) goto fim;
                break;
            }
        for (i = 0; i < afd.alfabeto.quantidade; ++i) {
            size_t destino;
            memset(proximo, 0, estados);
            for (j = 0; j < entrada->quantidade_transicoes; ++j) {
                const Transicao *t = &entrada->transicoes[j];
                if (!strcmp(t->simbolo, afd.alfabeto.itens[i]) &&
                    atual[indice_estado(entrada, t->origem)])
                    proximo[indice_estado(entrada, t->destino)] = 1;
            }
            fecho_lambda(entrada, proximo);
            for (destino = 0; destino < quantidade; ++destino)
                if (!memcmp(conjuntos[destino], proximo, estados)) break;
            /* O conjunto vazio tambem vira estado, com lacos para todo o alfabeto. */
            if (destino == quantidade &&
                !registrar_conjunto(&conjuntos, &quantidade, proximo, estados, &afd, erro)) goto fim;
            if (!automato_adicionar_transicao(&afd, afd.estados.itens[cabeca],
                    afd.estados.itens[destino], afd.alfabeto.itens[i], erro)) goto fim;
        }
    }
    automato_liberar(saida);
    *saida = afd;
    automato_inicializar(&afd);
    ok = 1;
fim:
    free(proximo);
    for (i = 0; i < quantidade; ++i) free(conjuntos[i]);
    free(conjuntos);
    automato_liberar(&afd);
    return ok;
}
