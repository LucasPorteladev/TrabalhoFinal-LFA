#include "minimizar_afd.h"
#include "../comum/operacoes_auxiliares.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Usa uma tabela de pares para agrupar os estados alcançáveis equivalentes. */
int minimizar_afd(const Automato *entrada, Automato *saida, Erro *erro)
{
    Automato completo = {0}, minimo = {0};
    size_t *alcancaveis = NULL, *posicao = NULL, *classe = NULL, *representante = NULL;
    unsigned char *distintos = NULL;
    size_t n = 0, total, grupos = 0, i, j, k;
    int mudou, ok = 0;
    if (entrada == saida) return erro_definir(erro, "Use uma saida diferente da entrada.");
    if (!afd_completar(entrada, &entrada->alfabeto, &completo, erro)) return 0;
    total = completo.estados.quantidade;
    alcancaveis = memoria_vetor(NULL, total, sizeof *alcancaveis);
    posicao = memoria_vetor(NULL, total, sizeof *posicao);
    classe = memoria_vetor(NULL, total, sizeof *classe);
    representante = memoria_vetor(NULL, total, sizeof *representante);
    if (!alcancaveis || !posicao || !classe || !representante) {
        erro_definir(erro, "Memoria insuficiente."); goto fim;
    }
    for (i = 0; i < total; ++i) posicao[i] = SIZE_MAX;
    alcancaveis[n++] = automato_indice_estado(&completo, completo.iniciais.itens[0]);
    posicao[alcancaveis[0]] = 0;
    /* BFS remove estados inacessiveis antes de comparar equivalencia. */
    for (i = 0; i < n; ++i)
        for (j = 0; j < completo.alfabeto.quantidade; ++j) {
            size_t destino = afd_destino(&completo, alcancaveis[i], completo.alfabeto.itens[j]);
            if (posicao[destino] == SIZE_MAX) { posicao[destino] = n; alcancaveis[n++] = destino; }
        }
    if (n > SIZE_MAX / n) { erro_definir(erro, "Tabela de minimizacao grande demais."); goto fim; }
    distintos = calloc(n * n, 1);
    if (!distintos) { erro_definir(erro, "Memoria insuficiente para tabela de pares."); goto fim; }
    /* A palavra vazia já distingue um estado final de um estado não final. */
    for (i = 0; i < n; ++i)
        for (j = 0; j < i; ++j) {
            int fi = lista_contem(&completo.finais, completo.estados.itens[alcancaveis[i]]);
            int fj = lista_contem(&completo.finais, completo.estados.itens[alcancaveis[j]]);
            if (fi != fj) distintos[i * n + j] = distintos[j * n + i] = 1;
        }
    /* Um par e distinto se algum simbolo leva a outro par ja distinto.
       Repete ate a tabela estabilizar; pares restantes sao equivalentes. */
    do {
        mudou = 0;
        for (i = 0; i < n; ++i)
            for (j = 0; j < i; ++j) {
                if (distintos[i * n + j]) continue;
                for (k = 0; k < completo.alfabeto.quantidade; ++k) {
                    const char *simbolo = completo.alfabeto.itens[k];
                    size_t a = posicao[afd_destino(&completo, alcancaveis[i], simbolo)];
                    size_t b = posicao[afd_destino(&completo, alcancaveis[j], simbolo)];
                    if (distintos[a * n + b]) {
                        distintos[i * n + j] = distintos[j * n + i] = 1;
                        mudou = 1; break;
                    }
                }
            }
    } while (mudou);
    /* Cada classe de equivalencia passa a ser um estado M do AFD minimo. */
    for (i = 0; i < n; ++i) {
        for (j = 0; j < i; ++j) if (!distintos[i * n + j]) break;
        if (j < i) classe[i] = classe[j];
        else {
            char nome[64];
            classe[i] = grupos;
            representante[grupos] = i;
            snprintf(nome, sizeof nome, "M%zu", grupos++);
            if (!lista_adicionar(&minimo.estados, nome, erro)) goto fim;
        }
    }
    if (!lista_adicionar(&minimo.iniciais, minimo.estados.itens[classe[0]], erro)) goto fim;
    for (i = 0; i < completo.alfabeto.quantidade; ++i)
        if (!lista_adicionar(&minimo.alfabeto, completo.alfabeto.itens[i], erro)) goto fim;
    for (i = 0; i < grupos; ++i) {
        size_t estado = alcancaveis[representante[i]];
        if (lista_contem(&completo.finais, completo.estados.itens[estado]) &&
            !lista_adicionar(&minimo.finais, minimo.estados.itens[i], erro)) goto fim;
        for (j = 0; j < completo.alfabeto.quantidade; ++j) {
            const char *simbolo = completo.alfabeto.itens[j];
            size_t destino = classe[posicao[afd_destino(&completo, estado, simbolo)]];
            if (!automato_adicionar_transicao(&minimo, minimo.estados.itens[i],
                minimo.estados.itens[destino], simbolo, erro)) goto fim;
        }
    }
    automato_liberar(saida);
    *saida = minimo;
    automato_inicializar(&minimo);
    ok = 1;
fim:
    free(alcancaveis); free(posicao); free(classe); free(representante); free(distintos);
    automato_liberar(&completo); automato_liberar(&minimo);
    return ok;
}
