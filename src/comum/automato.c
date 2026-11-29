#include "automato.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Prepara um autômato vazio para receber dados ou ser liberado. */
void automato_inicializar(Automato *automato)
{
    memset(automato, 0, sizeof *automato);
}

/* Libera as strings e o vetor e deixa a lista vazia. */
void lista_liberar(ListaStrings *lista)
{
    size_t i;
    for (i = 0; i < lista->quantidade; ++i) free(lista->itens[i]);
    free(lista->itens);
    memset(lista, 0, sizeof *lista);
}

/* Libera as listas e as transições que pertencem ao autômato. */
void automato_liberar(Automato *automato)
{
    size_t i;
    lista_liberar(&automato->alfabeto);
    lista_liberar(&automato->estados);
    lista_liberar(&automato->iniciais);
    lista_liberar(&automato->finais);
    for (i = 0; i < automato->quantidade_transicoes; ++i) {
        free(automato->transicoes[i].origem);
        free(automato->transicoes[i].destino);
        free(automato->transicoes[i].simbolo);
    }
    free(automato->transicoes);
    automato_inicializar(automato);
}

/* Busca pelo texto exato, respeitando maiúsculas e minúsculas. */
int lista_contem(const ListaStrings *lista, const char *texto)
{
    size_t i;
    for (i = 0; i < lista->quantidade; ++i)
        if (strcmp(lista->itens[i], texto) == 0) return 1;
    return 0;
}

/* Copia o texto se ele ainda não estiver presente, pois a lista é um conjunto. */
int lista_adicionar(ListaStrings *lista, const char *texto, Erro *erro)
{
    char **novo;
    char *copia;
    if (lista_contem(lista, texto)) return 1;
    copia = texto_copiar(texto);
    if (!copia) return erro_definir(erro, "Memoria insuficiente.");
    novo = memoria_vetor(lista->itens, lista->quantidade + 1, sizeof *novo);
    if (!novo) { free(copia); return erro_definir(erro, "Memoria insuficiente."); }
    lista->itens = novo;
    lista->itens[lista->quantidade++] = copia;
    return 1;
}

/* Compara os nomes alternativos de λ sem distinção entre maiúsculas e minúsculas. */
static int igual_sem_maiusculas(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    }
    return *a == *b;
}

/* Reconhece os rótulos reservados para transições vazias. */
int simbolo_lambda(const char *simbolo)
{
    return strcmp(simbolo, "e") == 0 || igual_sem_maiusculas(simbolo, "eps") ||
        igual_sem_maiusculas(simbolo, "epsilon") || igual_sem_maiusculas(simbolo, "lambda") ||
        strcmp(simbolo, "\xCE\xBB") == 0 || strcmp(simbolo, "\xCE\xB5") == 0;
}

/* Registra uma cópia da tripla quando ainda não existe uma transição idêntica. */
int automato_adicionar_transicao(Automato *automato, const char *origem,
                                const char *destino, const char *simbolo, Erro *erro)
{
    size_t i;
    Transicao nova, *vetor;
    for (i = 0; i < automato->quantidade_transicoes; ++i) {
        const Transicao *t = &automato->transicoes[i];
        if (!strcmp(t->origem, origem) && !strcmp(t->destino, destino) &&
            !strcmp(t->simbolo, simbolo)) return 1;
    }
    nova.origem = texto_copiar(origem);
    nova.destino = texto_copiar(destino);
    nova.simbolo = texto_copiar(simbolo);
    if (!nova.origem || !nova.destino || !nova.simbolo) {
        free(nova.origem); free(nova.destino); free(nova.simbolo);
        return erro_definir(erro, "Memoria insuficiente.");
    }
    vetor = memoria_vetor(automato->transicoes, automato->quantidade_transicoes + 1, sizeof *vetor);
    if (!vetor) {
        free(nova.origem); free(nova.destino); free(nova.simbolo);
        return erro_definir(erro, "Memoria insuficiente.");
    }
    automato->transicoes = vetor;
    vetor[automato->quantidade_transicoes++] = nova;
    return 1;
}

/* Confere a estrutura e a consistência entre estados, alfabeto e transições. */
int automato_validar(const Automato *automato, Erro *erro)
{
    size_t i, j;
    const ListaStrings *listas[] = {&automato->alfabeto, &automato->estados,
                                   &automato->iniciais, &automato->finais};
    if (!automato->estados.quantidade || !automato->iniciais.quantidade)
        return erro_definir(erro, "Informe pelo menos um estado e um estado inicial.");
    for (i = 0; i < 4; ++i)
        for (j = 0; j < listas[i]->quantidade; ++j) {
            const char *s = listas[i]->itens[j];
            if (!*s || !utf8_valido(s)) return erro_definir(erro, "Nome ou simbolo vazio/UTF-8 invalido.");
        }
    for (i = 0; i < automato->alfabeto.quantidade; ++i)
        if (simbolo_lambda(automato->alfabeto.itens[i]))
            return erro_definir(erro, "Lambda nao pertence ao alfabeto de entrada.");
    for (i = 0; i < automato->iniciais.quantidade; ++i)
        if (!lista_contem(&automato->estados, automato->iniciais.itens[i]))
            return erro_definir(erro, "Estado inicial nao declarado: %s", automato->iniciais.itens[i]);
    for (i = 0; i < automato->finais.quantidade; ++i)
        if (!lista_contem(&automato->estados, automato->finais.itens[i]))
            return erro_definir(erro, "Estado final nao declarado: %s", automato->finais.itens[i]);
    for (i = 0; i < automato->quantidade_transicoes; ++i) {
        const Transicao *t = &automato->transicoes[i];
        if (!lista_contem(&automato->estados, t->origem) || !lista_contem(&automato->estados, t->destino))
            return erro_definir(erro, "Transicao com estado nao declarado: %s -> %s", t->origem, t->destino);
        if (!simbolo_lambda(t->simbolo) && !lista_contem(&automato->alfabeto, t->simbolo))
            return erro_definir(erro, "Simbolo fora do alfabeto: %s", t->simbolo);
    }
    return 1;
}

/* Copia listas e transições para que origem e saída tenham memória própria. */
int automato_copiar(const Automato *origem, Automato *saida, Erro *erro)
{
    Automato copia = {0};
    const ListaStrings *de[] = {&origem->alfabeto, &origem->estados, &origem->iniciais, &origem->finais};
    ListaStrings *para[] = {&copia.alfabeto, &copia.estados, &copia.iniciais, &copia.finais};
    size_t i, j;
    if (!automato_validar(origem, erro)) return 0;
    for (i = 0; i < 4; ++i)
        for (j = 0; j < de[i]->quantidade; ++j)
            if (!lista_adicionar(para[i], de[i]->itens[j], erro)) goto falha;
    for (i = 0; i < origem->quantidade_transicoes; ++i) {
        const Transicao *t = &origem->transicoes[i];
        if (!automato_adicionar_transicao(&copia, t->origem, t->destino, t->simbolo, erro)) goto falha;
    }
    automato_liberar(saida);
    *saida = copia;
    return 1;
falha:
    automato_liberar(&copia);
    return 0;
}
