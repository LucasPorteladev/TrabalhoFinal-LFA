#include "eliminar_lambda.h"
#include "../comum/operacoes_auxiliares.h"
#include <stdlib.h>
#include <string.h>

/* Absorve os efeitos de λ nos estados finais e nas transições com símbolos. */
int eliminar_lambda(const Automato *entrada, Automato *saida, Erro *erro)
{
    Automato resultado = {0};
    unsigned char *fecho = NULL, *destinos = NULL;
    size_t n = entrada->estados.quantidade, i, j, k;
    int ok = 0;
    if (entrada == saida) return erro_definir(erro, "Use uma saida diferente da entrada.");
    if (!automato_validar(entrada, erro)) return 0;
    fecho = calloc(n, 1); destinos = calloc(n, 1);
    if (!fecho || !destinos) { erro_definir(erro, "Memoria insuficiente."); goto fim; }
    for (i = 0; i < n; ++i)
        if (!lista_adicionar(&resultado.estados, entrada->estados.itens[i], erro)) goto fim;
    for (i = 0; i < entrada->alfabeto.quantidade; ++i)
        if (!lista_adicionar(&resultado.alfabeto, entrada->alfabeto.itens[i], erro)) goto fim;
    for (i = 0; i < entrada->iniciais.quantidade; ++i)
        if (!lista_adicionar(&resultado.iniciais, entrada->iniciais.itens[i], erro)) goto fim;
    for (i = 0; i < n; ++i) {
        memset(fecho, 0, n); fecho[i] = 1;
        automato_fecho_lambda(entrada, fecho);
        /* Se o fecho alcanca um final sem consumir simbolo, este estado e final. */
        for (j = 0; j < entrada->finais.quantidade; ++j)
            if (fecho[automato_indice_estado(entrada, entrada->finais.itens[j])]) {
                if (!lista_adicionar(&resultado.finais, entrada->estados.itens[i], erro)) goto fim;
                break;
            }
        for (j = 0; j < entrada->alfabeto.quantidade; ++j) {
            const char *simbolo = entrada->alfabeto.itens[j];
            memset(destinos, 0, n);
            for (k = 0; k < entrada->quantidade_transicoes; ++k) {
                const Transicao *t = &entrada->transicoes[k];
                if (!strcmp(t->simbolo, simbolo) && fecho[automato_indice_estado(entrada, t->origem)])
                    destinos[automato_indice_estado(entrada, t->destino)] = 1;
            }
            /* delta'(q, s) = fecho_lambda(delta(fecho_lambda(q), s)). */
            automato_fecho_lambda(entrada, destinos);
            for (k = 0; k < n; ++k)
                if (destinos[k] && !automato_adicionar_transicao(&resultado, entrada->estados.itens[i],
                    entrada->estados.itens[k], simbolo, erro)) goto fim;
        }
    }
    automato_liberar(saida);
    *saida = resultado;
    automato_inicializar(&resultado);
    ok = 1;
fim:
    free(fecho); free(destinos); automato_liberar(&resultado);
    return ok;
}
