#include "operacoes_auxiliares.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Localiza o estado pelo nome e retorna SIZE_MAX se ele estiver ausente. */
size_t automato_indice_estado(const Automato *a, const char *nome)
{
    size_t i;
    for (i = 0; i < a->estados.quantidade; ++i)
        if (!strcmp(a->estados.itens[i], nome)) return i;
    return SIZE_MAX;
}

/* Expande o conjunto pelas transições λ até que nenhum estado novo seja encontrado. */
void automato_fecho_lambda(const Automato *a, unsigned char *conjunto)
{
    int mudou;
    do {
        size_t i;
        mudou = 0;
        for (i = 0; i < a->quantidade_transicoes; ++i) {
            const Transicao *t = &a->transicoes[i];
            size_t origem, destino;
            if (!simbolo_lambda(t->simbolo)) continue;
            origem = automato_indice_estado(a, t->origem);
            destino = automato_indice_estado(a, t->destino);
            if (conjunto[origem] && !conjunto[destino]) { conjunto[destino] = 1; mudou = 1; }
        }
    } while (mudou);
}

/* Combina o prefixo com o primeiro número que produz um nome livre. */
int automato_nome_novo(const Automato *a, const char *prefixo, char *nome, size_t tamanho, Erro *erro)
{
    size_t numero = 0;
    do {
        int n = snprintf(nome, tamanho, "%s%zu", prefixo, numero++);
        if (n < 0 || (size_t)n >= tamanho) return erro_definir(erro, "Nome de estado muito longo.");
    } while (lista_contem(&a->estados, nome));
    return 1;
}

/* Verifica as regras de determinismo e aceita AFDs com transições ausentes. */
int afd_validar(const Automato *a, Erro *erro)
{
    size_t i, j;
    if (!automato_validar(a, erro)) return 0;
    if (a->iniciais.quantidade != 1) return erro_definir(erro, "Esta operacao exige AFD com um unico inicial.");
    for (i = 0; i < a->quantidade_transicoes; ++i) {
        const Transicao *t = &a->transicoes[i];
        if (simbolo_lambda(t->simbolo)) return erro_definir(erro, "Esta operacao exige AFD sem lambda.");
        for (j = 0; j < i; ++j)
            if (!strcmp(a->transicoes[j].origem, t->origem) &&
                !strcmp(a->transicoes[j].simbolo, t->simbolo) &&
                strcmp(a->transicoes[j].destino, t->destino))
                return erro_definir(erro, "Entrada nao deterministica. Converta com a opcao 3.");
    }
    return 1;
}

/* Busca o destino para um estado e um símbolo. SIZE_MAX indica transição ausente. */
size_t afd_destino(const Automato *a, size_t origem, const char *simbolo)
{
    size_t i;
    for (i = 0; i < a->quantidade_transicoes; ++i) {
        const Transicao *t = &a->transicoes[i];
        if (!strcmp(t->origem, a->estados.itens[origem]) && !strcmp(t->simbolo, simbolo))
            return automato_indice_estado(a, t->destino);
    }
    return SIZE_MAX;
}

/* Completa uma cópia do AFD com o alfabeto pedido e um estado de erro se necessário. */
int afd_completar(const Automato *a, const ListaStrings *alfabeto, Automato *saida, Erro *erro)
{
    Automato completo = {0};
    size_t i, j, estados;
    char erro_estado[64] = {0};
    if (!afd_validar(a, erro) || !automato_copiar(a, &completo, erro)) return 0;
    for (i = 0; i < alfabeto->quantidade; ++i) {
        if (simbolo_lambda(alfabeto->itens[i])) { erro_definir(erro, "Alfabeto contem lambda."); goto falha; }
        if (!lista_adicionar(&completo.alfabeto, alfabeto->itens[i], erro)) goto falha;
    }
    /* Itera apenas pelos estados originais; os lacos do erro sao criados depois. */
    estados = completo.estados.quantidade;
    for (i = 0; i < estados; ++i)
        for (j = 0; j < completo.alfabeto.quantidade; ++j)
            if (afd_destino(&completo, i, completo.alfabeto.itens[j]) == SIZE_MAX) {
                if (!*erro_estado) {
                    if (!automato_nome_novo(&completo, "ERRO", erro_estado, sizeof erro_estado, erro) ||
                        !lista_adicionar(&completo.estados, erro_estado, erro)) goto falha;
                }
                if (!automato_adicionar_transicao(&completo, completo.estados.itens[i], erro_estado,
                                                  completo.alfabeto.itens[j], erro)) goto falha;
            }
    if (*erro_estado)
        for (j = 0; j < completo.alfabeto.quantidade; ++j)
            if (!automato_adicionar_transicao(&completo, erro_estado, erro_estado,
                                              completo.alfabeto.itens[j], erro)) goto falha;
    automato_liberar(saida);
    *saida = completo;
    return 1;
falha:
    automato_liberar(&completo);
    return 0;
}

typedef struct { size_t a, b; } ParEstados;

/* Registra o par descoberto e atribui a ele um nome de estado do produto. */
static int adicionar_par(ParEstados **pares, size_t *quantidade, ParEstados par,
                         Automato *resultado, Erro *erro)
{
    ParEstados *novo = memoria_vetor(*pares, *quantidade + 1, sizeof *novo);
    char nome[64];
    if (!novo) return erro_definir(erro, "Memoria insuficiente para produto.");
    *pares = novo;
    novo[*quantidade] = par;
    snprintf(nome, sizeof nome, "P%zu", (*quantidade)++);
    return lista_adicionar(&resultado->estados, nome, erro);
}

/* Constrói o AFD da união, intersecção ou diferença sobre o alfabeto combinado. */
int afd_produto(const Automato *a, const Automato *b, TipoProduto tipo, Automato *saida, Erro *erro)
{
    Automato ca = {0}, cb = {0}, resultado = {0};
    ListaStrings alfabeto = {0};
    ParEstados *pares = NULL;
    size_t i, cabeca, quantidade = 0;
    int ok = 0;
    if (saida == a || saida == b) return erro_definir(erro, "Use uma saida diferente das entradas.");
    if (!afd_validar(a, erro) || !afd_validar(b, erro)) return 0;
    for (i = 0; i < a->alfabeto.quantidade; ++i)
        if (!lista_adicionar(&alfabeto, a->alfabeto.itens[i], erro)) goto fim;
    for (i = 0; i < b->alfabeto.quantidade; ++i)
        if (!lista_adicionar(&alfabeto, b->alfabeto.itens[i], erro)) goto fim;
    /* Ambos precisam de destino para cada simbolo do alfabeto combinado. */
    if (!afd_completar(a, &alfabeto, &ca, erro) || !afd_completar(b, &alfabeto, &cb, erro)) goto fim;
    for (i = 0; i < alfabeto.quantidade; ++i)
        if (!lista_adicionar(&resultado.alfabeto, alfabeto.itens[i], erro)) goto fim;
    if (!adicionar_par(&pares, &quantidade,
        (ParEstados){automato_indice_estado(&ca, ca.iniciais.itens[0]),
                     automato_indice_estado(&cb, cb.iniciais.itens[0])}, &resultado, erro) ||
        !lista_adicionar(&resultado.iniciais, "P0", erro)) goto fim;
    /* A fila cresce durante a busca: registra somente pares alcancaveis de P0. */
    for (cabeca = 0; cabeca < quantidade; ++cabeca) {
        ParEstados atual = pares[cabeca];
        int final_a = lista_contem(&ca.finais, ca.estados.itens[atual.a]);
        int final_b = lista_contem(&cb.finais, cb.estados.itens[atual.b]);
        /* União, intersecção e diferença usam as mesmas transições do produto.
           A operação escolhida determina quais pares são finais. */
        int final = tipo == PRODUTO_UNIAO ? (final_a || final_b) :
                    tipo == PRODUTO_INTERSECCAO ? (final_a && final_b) : (final_a && !final_b);
        if (final && !lista_adicionar(&resultado.finais, resultado.estados.itens[cabeca], erro)) goto fim;
        for (i = 0; i < alfabeto.quantidade; ++i) {
            size_t destino;
            ParEstados proximo = {afd_destino(&ca, atual.a, alfabeto.itens[i]),
                                  afd_destino(&cb, atual.b, alfabeto.itens[i])};
            for (destino = 0; destino < quantidade; ++destino)
                if (pares[destino].a == proximo.a && pares[destino].b == proximo.b) break;
            if (destino == quantidade && !adicionar_par(&pares, &quantidade, proximo, &resultado, erro)) goto fim;
            if (!automato_adicionar_transicao(&resultado, resultado.estados.itens[cabeca],
                    resultado.estados.itens[destino], alfabeto.itens[i], erro)) goto fim;
        }
    }
    automato_liberar(saida);
    *saida = resultado;
    automato_inicializar(&resultado);
    ok = 1;
fim:
    free(pares); lista_liberar(&alfabeto);
    automato_liberar(&ca); automato_liberar(&cb); automato_liberar(&resultado);
    return ok;
}
