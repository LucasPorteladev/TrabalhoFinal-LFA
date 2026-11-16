#include "../src/comum/arquivos_json.h"
#include "../src/comum/executar_operacao.h"
#include "../src/comum/operacoes_auxiliares.h"
#include "../src/exercicio5/testar_palavras.h"
#include "casos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int oraculo_aceita(const Automato *a, const char *palavra);
static size_t verificacoes_operacoes, palavras_operacoes;

#define CONFERIR(condicao, mensagem) do { \
    ++verificacoes_operacoes; \
    if (!(condicao)) { fprintf(stderr, "FALHA operacoes (%s:%d): %s\n", __FILE__, __LINE__, (mensagem)); exit(EXIT_FAILURE); } \
} while (0)

static size_t indice_teste(const Automato *a, const char *estado)
{
    size_t i;
    for (i = 0; i < a->estados.quantidade; ++i) if (!strcmp(a->estados.itens[i], estado)) return i;
    CONFERIR(0, "Estado inexistente."); return 0;
}

static size_t destino_teste(const Automato *a, size_t estado, const char *simbolo)
{
    size_t i, quantidade = 0, destino = 0;
    for (i = 0; i < a->quantidade_transicoes; ++i) {
        const Transicao *t = &a->transicoes[i];
        if (!strcmp(t->origem, a->estados.itens[estado]) && !strcmp(t->simbolo, simbolo)) {
            destino = indice_teste(a, t->destino); ++quantidade;
        }
    }
    CONFERIR(quantidade == 1, "AFD deve ter uma transicao por estado e simbolo.");
    return destino;
}

static void conferir_completo(const Automato *a)
{
    size_t i, j;
    CONFERIR(a->iniciais.quantidade == 1, "AFD deve ter um inicial.");
    for (i = 0; i < a->quantidade_transicoes; ++i)
        CONFERIR(!simbolo_lambda(a->transicoes[i].simbolo), "AFD nao pode ter lambda.");
    for (i = 0; i < a->estados.quantidade; ++i)
        for (j = 0; j < a->alfabeto.quantidade; ++j) destino_teste(a, i, a->alfabeto.itens[j]);
}

/* Busca independente no produto de dois estados: deve existir uma palavra
   que os leve a estados com aceitacao diferente. */
static int distingue(const Automato *a, size_t x, size_t y)
{
    size_t n = a->estados.quantidade, limite = n * n, inicio = 0, fim = 0;
    size_t *fila = memoria_vetor(NULL, limite, sizeof *fila);
    unsigned char *visitados = calloc(limite, 1);
    int distinto = 0;
    CONFERIR(fila && visitados, "Sem memoria.");
    fila[fim++] = x * n + y; visitados[x * n + y] = 1;
    while (inicio < fim) {
        size_t par = fila[inicio++], i;
        x = par / n; y = par % n;
        if (lista_contem(&a->finais, a->estados.itens[x]) != lista_contem(&a->finais, a->estados.itens[y])) {
            distinto = 1; break;
        }
        for (i = 0; i < a->alfabeto.quantidade; ++i) {
            size_t p = destino_teste(a, x, a->alfabeto.itens[i]);
            size_t q = destino_teste(a, y, a->alfabeto.itens[i]);
            size_t chave = p * n + q;
            if (!visitados[chave]) { visitados[chave] = 1; fila[fim++] = chave; }
        }
    }
    free(fila); free(visitados);
    return distinto;
}

static void conferir_minimo(const Automato *a)
{
    size_t n = a->estados.quantidade, i, j, inicio = 0, fim = 0;
    size_t *fila = memoria_vetor(NULL, n, sizeof *fila);
    unsigned char *visitados = calloc(n, 1);
    conferir_completo(a);
    CONFERIR(fila && visitados, "Sem memoria.");
    fila[fim++] = indice_teste(a, a->iniciais.itens[0]); visitados[fila[0]] = 1;
    while (inicio < fim) {
        size_t estado = fila[inicio++];
        for (i = 0; i < a->alfabeto.quantidade; ++i) {
            size_t d = destino_teste(a, estado, a->alfabeto.itens[i]);
            if (!visitados[d]) { visitados[d] = 1; fila[fim++] = d; }
        }
    }
    CONFERIR(fim == n, "Minimizacao deixou estado inacessivel.");
    for (i = 0; i < n; ++i)
        for (j = 0; j < i; ++j) CONFERIR(distingue(a, i, j), "Minimizacao deixou estados equivalentes.");
    free(fila); free(visitados);
}

static void comparar(const Automato *a, const Automato *b, const Automato *r, int operacao,
                     const ListaStrings *alfabeto, Buffer *palavra, unsigned restante)
{
    int aa = oraculo_aceita(a, palavra->dados), esperado = aa, simulado;
    size_t i, tamanho = palavra->tamanho;
    Erro erro = {{0}};
    if (operacao == 9) esperado = !aa;
    if (operacao >= 6 && operacao <= 8) {
        int bb = oraculo_aceita(b, palavra->dados);
        esperado = operacao == 6 ? (aa || bb) : operacao == 7 ? (aa && bb) : (aa && !bb);
    }
    ++palavras_operacoes;
    CONFERIR(oraculo_aceita(r, palavra->dados) == esperado, "Linguagem da operacao incorreta.");
    CONFERIR(testar_palavra(r, palavra->dados, &simulado, &erro), erro.mensagem);
    CONFERIR(simulado == esperado, "Simulador divergiu do oraculo independente.");
    if (!restante) return;
    for (i = 0; i < alfabeto->quantidade; ++i) {
        CONFERIR(buffer_adicionar(palavra, alfabeto->itens[i], &erro), erro.mensagem);
        comparar(a, b, r, operacao, alfabeto, palavra, restante - 1);
        palavra->tamanho = tamanho; palavra->dados[tamanho] = 0;
    }
}

static void conferir_linguagem(const Automato *a, const Automato *b, const Automato *r, int opcao)
{
    Buffer palavra = {0};
    Erro erro = {{0}};
    CONFERIR(buffer_adicionar(&palavra, "", &erro), erro.mensagem);
    comparar(a, b, r, opcao, &r->alfabeto, &palavra, 6);
    buffer_liberar(&palavra);
}

static void conferir_json(const Automato *a)
{
    Automato relido = {0};
    Erro erro = {{0}};
    char *texto = NULL, *novamente = NULL;
    CONFERIR(automato_escrever_json(a, &texto, &erro), erro.mensagem);
    CONFERIR(automato_ler_json(texto, &relido, &erro), erro.mensagem);
    CONFERIR(automato_escrever_json(&relido, &novamente, &erro), erro.mensagem);
    CONFERIR(!strcmp(texto, novamente), "Operacao gerou JSON nao reutilizavel.");
    free(texto); free(novamente); automato_liberar(&relido);
}

static void conferir_unarias(const Automato *a)
{
    Automato lambda = {0}, sem_lambda = {0}, deterministico = {0}, minimo = {0}, repetido = {0};
    Erro erro = {{0}};
    char *antes = NULL, *depois = NULL;
    size_t i;
    CONFERIR(automato_escrever_json(a, &antes, &erro), erro.mensagem);
    CONFERIR(executar_operacao(1, a, NULL, &lambda, &erro), erro.mensagem);
    CONFERIR(lambda.iniciais.quantidade == 1 && lambda.estados.quantidade == a->estados.quantidade + 1,
             "Opcao 1 deve criar um novo inicial unico.");
    conferir_linguagem(a, NULL, &lambda, 1); conferir_json(&lambda);
    CONFERIR(executar_operacao(2, &lambda, NULL, &sem_lambda, &erro), erro.mensagem);
    for (i = 0; i < sem_lambda.quantidade_transicoes; ++i)
        CONFERIR(!simbolo_lambda(sem_lambda.transicoes[i].simbolo), "Opcao 2 deixou lambda.");
    conferir_linguagem(a, NULL, &sem_lambda, 2); conferir_json(&sem_lambda);
    CONFERIR(executar_operacao(3, &sem_lambda, NULL, &deterministico, &erro), erro.mensagem);
    conferir_completo(&deterministico);
    CONFERIR(executar_operacao(4, &deterministico, NULL, &minimo, &erro), erro.mensagem);
    conferir_minimo(&minimo); conferir_linguagem(a, NULL, &minimo, 4); conferir_json(&minimo);
    CONFERIR(executar_operacao(4, &minimo, NULL, &repetido, &erro), erro.mensagem);
    CONFERIR(repetido.estados.quantidade == minimo.estados.quantidade, "Minimizacao nao idempotente.");
    CONFERIR(executar_operacao(9, &deterministico, NULL, &repetido, &erro), erro.mensagem);
    conferir_completo(&repetido); conferir_linguagem(&deterministico, NULL, &repetido, 9); conferir_json(&repetido);
    for (i = 6; i <= 8; ++i) {
        CONFERIR(executar_operacao((int)i, &deterministico, &deterministico, &repetido, &erro), erro.mensagem);
        conferir_completo(&repetido); conferir_linguagem(&deterministico, &deterministico, &repetido, (int)i);
    }
    CONFERIR(automato_escrever_json(a, &depois, &erro), erro.mensagem);
    CONFERIR(!strcmp(antes, depois), "Operacao alterou a entrada.");
    free(antes); free(depois);
    automato_liberar(&lambda); automato_liberar(&sem_lambda); automato_liberar(&deterministico);
    automato_liberar(&minimo); automato_liberar(&repetido);
}

static const char *fixture_a = "{\"automato1\":{\"alfabeto\":[\"a\"],\"estados\":[\"ERRO0\"],"
    "\"estados-iniciais\":[\"ERRO0\"],\"estados-finais\":[\"ERRO0\"],\"transicoes\":[[\"ERRO0\",\"ERRO0\",\"a\"]]}}";
static const char *fixture_b = "{\"automato1\":{\"alfabeto\":[\"b\"],\"estados\":[\"B\"],"
    "\"estados-iniciais\":[\"B\"],\"estados-finais\":[\"B\"],\"transicoes\":[[\"B\",\"B\",\"b\"]]}}";

static void conferir_binarias_e_bordas(void)
{
    Automato a = {0}, b = {0}, r = {0}, inverso = {0}, minimo = {0};
    Erro erro = {{0}};
    int opcao, aceita;
    char *antes = NULL, *depois = NULL;
    CONFERIR(automato_ler_json(fixture_a, &a, &erro), erro.mensagem);
    CONFERIR(automato_ler_json(fixture_b, &b, &erro), erro.mensagem);
    for (opcao = 6; opcao <= 8; ++opcao) {
        CONFERIR(executar_operacao(opcao, &a, &b, &r, &erro), erro.mensagem);
        CONFERIR(r.alfabeto.quantidade == 2, "Produto deve combinar alfabetos.");
        conferir_completo(&r); conferir_linguagem(&a, &b, &r, opcao); conferir_json(&r);
        CONFERIR(executar_operacao(opcao, &b, &a, &inverso, &erro), erro.mensagem);
        conferir_linguagem(&b, &a, &inverso, opcao);
    }
    CONFERIR(!oraculo_aceita(&r, "") && oraculo_aceita(&r, "a") && !oraculo_aceita(&r, "b"), "A-B incorreto.");
    CONFERIR(oraculo_aceita(&inverso, "b") && !oraculo_aceita(&inverso, "a"), "B-A incorreto.");
    /* AFD incompleto: b ausente exige erro novo, sem colidir com ERRO0. */
    CONFERIR(lista_adicionar(&a.alfabeto, "b", &erro), erro.mensagem);
    CONFERIR(executar_operacao(9, &a, NULL, &r, &erro), erro.mensagem);
    CONFERIR(r.estados.quantidade == 2 && lista_contem(&r.estados, "ERRO1"), "Colisao no nome do erro.");
    conferir_linguagem(&a, NULL, &r, 9);
    CONFERIR(executar_operacao(4, &a, NULL, &minimo, &erro), erro.mensagem);
    CONFERIR(minimo.estados.quantidade == 2, "Minimo completo deve preservar estado de erro distinguivel.");
    conferir_minimo(&minimo);
    CONFERIR(automato_escrever_json(&r, &antes, &erro), erro.mensagem);
    CONFERIR(automato_adicionar_transicao(&a, "ERRO0", "ERRO0", "lambda", &erro), erro.mensagem);
    for (opcao = 4; opcao <= 9; ++opcao) if (opcao != 5) {
        CONFERIR(!executar_operacao(opcao, &a, &b, &r, &erro), "Operacao AFD aceitou lambda.");
        CONFERIR(automato_escrever_json(&r, &depois, &erro), erro.mensagem);
        CONFERIR(!strcmp(antes, depois), "Falha alterou saida anterior.");
        free(depois); depois = NULL;
    }
    CONFERIR(testar_palavra(&a, "?", &aceita, &erro) && !aceita, "Fora do alfabeto deve rejeitar.");
    automato_liberar(&a);
    CONFERIR(automato_ler_json(fixture_a, &a, &erro), erro.mensagem);
    CONFERIR(lista_adicionar(&a.estados, "X", &erro) &&
        automato_adicionar_transicao(&a, "ERRO0", "X", "a", &erro), erro.mensagem);
    CONFERIR(!executar_operacao(4, &a, NULL, &r, &erro), "Minimizacao aceitou nao determinismo.");
    CONFERIR(!executar_operacao(9, &a, NULL, &r, &erro), "Complemento aceitou nao determinismo.");
    CONFERIR(!executar_operacao(6, &a, &b, &r, &erro), "Produto aceitou nao determinismo.");
    automato_liberar(&a);
    CONFERIR(automato_ler_json(fixture_a, &a, &erro), erro.mensagem);
    CONFERIR(lista_adicionar(&a.estados, "X", &erro) && lista_adicionar(&a.iniciais, "X", &erro), erro.mensagem);
    CONFERIR(!executar_operacao(4, &a, NULL, &r, &erro), "AFD nao pode ter dois iniciais.");
    CONFERIR(!executar_operacao(9, &a, NULL, &r, &erro), "Complemento aceitou dois iniciais.");
    free(antes);
    automato_liberar(&a); automato_liberar(&b); automato_liberar(&r); automato_liberar(&inverso); automato_liberar(&minimo);
}

static void conferir_tokens_e_minimo_conhecido(void)
{
    const char *tokens[] = {"ab", "ab"};
    Automato a = {0}, r = {0};
    Erro erro = {{0}};
    int aceita;
    const char *json = "{\"automato1\":{\"alfabeto\":[\"ab\"],\"estados\":[\"q\"],"
        "\"estados-iniciais\":[\"q\"],\"estados-finais\":[\"q\"],\"transicoes\":[[\"q\",\"q\",\"ab\"]]}}";
    CONFERIR(automato_ler_json(json, &a, &erro), erro.mensagem);
    CONFERIR(palavra_exige_tokens(&a), "Simbolo composto exige tokens.");
    CONFERIR(testar_palavra(&a, "ab ab", &aceita, &erro) && aceita, "Tokens repetidos devem ser preservados.");
    CONFERIR(testar_simbolos(&a, tokens, 2, &aceita, &erro) && aceita, "API de simbolos incorreta.");
    CONFERIR(testar_palavra(&a, "abab", &aceita, &erro) && !aceita, "Token desconhecido deve rejeitar.");
    automato_liberar(&a);
    CONFERIR(lista_adicionar(&a.alfabeto, "\xC3\xA7", &erro), erro.mensagem);
    CONFERIR(lista_adicionar(&a.estados, "q", &erro) && lista_adicionar(&a.iniciais, "q", &erro) &&
             lista_adicionar(&a.finais, "q", &erro), erro.mensagem);
    CONFERIR(automato_adicionar_transicao(&a, "q", "q", "\xC3\xA7", &erro), erro.mensagem);
    CONFERIR(!palavra_exige_tokens(&a), "Caractere UTF-8 nao deve ser confundido com simbolo composto.");
    CONFERIR(testar_palavra(&a, "\xC3\xA7\xC3\xA7", &aceita, &erro) && aceita, "Palavra Unicode incorreta.");
    CONFERIR(!testar_palavra(&a, "\xFF", &aceita, &erro), "UTF-8 invalido deve gerar erro.");
    automato_liberar(&a);
    json = "{\"automato1\":{\"alfabeto\":[\"a\"],\"estados\":[\"S\",\"F1\",\"F2\",\"U\"],"
        "\"estados-iniciais\":[\"S\"],\"estados-finais\":[\"F1\",\"F2\"],"
        "\"transicoes\":[[\"S\",\"F1\",\"a\"],[\"F1\",\"F2\",\"a\"],[\"F2\",\"F1\",\"a\"],[\"U\",\"U\",\"a\"]]}}";
    CONFERIR(automato_ler_json(json, &a, &erro), erro.mensagem);
    CONFERIR(executar_operacao(4, &a, NULL, &r, &erro), erro.mensagem);
    CONFERIR(r.estados.quantidade == 2, "Minimo conhecido deve ter dois estados.");
    conferir_minimo(&r); conferir_linguagem(&a, NULL, &r, 4);
    automato_liberar(&a); automato_liberar(&r);
}

void testar_operacoes(const char *pasta)
{
    size_t i;
    char caminho[2048];
    Erro erro = {{0}};
    Automato anterior = {0};
    for (i = 0; i < sizeof arquivos_teste / sizeof arquivos_teste[0]; ++i) {
        Automato a = {0};
        snprintf(caminho, sizeof caminho, "%s/%s", pasta, arquivos_teste[i]);
        CONFERIR(automato_carregar_json(caminho, &a, &erro), erro.mensagem);
        conferir_unarias(&a);
        {
            Automato deterministico = {0}, produto = {0};
            int opcao;
            CONFERIR(executar_operacao(3, &a, NULL, &deterministico, &erro), erro.mensagem);
            if (anterior.estados.quantidade)
                for (opcao = 6; opcao <= 8; ++opcao) {
                    CONFERIR(executar_operacao(opcao, &anterior, &deterministico, &produto, &erro), erro.mensagem);
                    conferir_completo(&produto);
                    conferir_linguagem(&anterior, &deterministico, &produto, opcao);
                    conferir_json(&produto);
                }
            automato_liberar(&anterior); anterior = deterministico;
            automato_liberar(&produto);
        }
        automato_liberar(&a);
    }
    for (i = 0; i < sizeof casos_validos / sizeof casos_validos[0]; ++i) {
        Automato a = {0};
        CONFERIR(automato_ler_json(casos_validos[i].json, &a, &erro), erro.mensagem);
        conferir_unarias(&a); automato_liberar(&a);
    }
    CONFERIR(sizeof casos_invalidos / sizeof casos_invalidos[0] > 0, "Casos negativos devem existir.");
    conferir_binarias_e_bordas();
    conferir_tokens_e_minimo_conhecido();
    automato_liberar(&anterior);
    printf("OK operacoes 1 a 9: %zu palavras e %zu verificacoes adicionais.\n", palavras_operacoes, verificacoes_operacoes);
}
