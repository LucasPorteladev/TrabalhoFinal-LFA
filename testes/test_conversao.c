#include "../src/comum/arquivos_json.h"
#include "../src/exercicio3/converter_afn_afd.h"
#include "casos.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static size_t verificacoes, palavras, casos;
void testar_operacoes(const char *pasta);
void testar_exportacao(const char *pasta);

#define EXIGIR(condicao, mensagem) do { \
    ++verificacoes; \
    if (!(condicao)) { \
        fprintf(stderr, "FALHA (%s:%d): %s\n", __FILE__, __LINE__, (mensagem)); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static size_t indice(const Automato *a, const char *nome)
{
    size_t i;
    for (i = 0; i < a->estados.quantidade; ++i)
        if (!strcmp(a->estados.itens[i], nome)) return i;
    EXIGIR(0, "Estado inexistente no oraculo.");
    return 0;
}

/* Oraculo independente: busca por configuracoes (estado, posicao), sem
   chamar fecho lambda nem construir estados compostos como o conversor. */
int oraculo_aceita(const Automato *a, const char *palavra)
{
    typedef struct { size_t estado, posicao; } Configuracao;
    size_t tamanho = strlen(palavra), limite, inicio = 0, fim = 0, i;
    unsigned char *visitados;
    Configuracao *fila;
    int resultado = 0;
    EXIGIR(a->estados.quantidade <= SIZE_MAX / (tamanho + 1), "Palavra grande demais.");
    limite = a->estados.quantidade * (tamanho + 1);
    visitados = calloc(limite, 1);
    fila = memoria_vetor(NULL, limite, sizeof *fila);
    EXIGIR(visitados && fila, "Sem memoria no oraculo.");
    for (i = 0; i < a->iniciais.quantidade; ++i) {
        size_t estado = indice(a, a->iniciais.itens[i]), chave = estado * (tamanho + 1);
        if (visitados[chave]) continue;
        visitados[chave] = 1;
        fila[fim++] = (Configuracao){estado, 0};
    }
    while (inicio < fim) {
        Configuracao atual = fila[inicio++];
        if (atual.posicao == tamanho && lista_contem(&a->finais, a->estados.itens[atual.estado])) {
            resultado = 1; break;
        }
        for (i = 0; i < a->quantidade_transicoes; ++i) {
            const Transicao *t = &a->transicoes[i];
            size_t posicao = atual.posicao, destino, chave;
            if (strcmp(t->origem, a->estados.itens[atual.estado])) continue;
            if (!simbolo_lambda(t->simbolo)) {
                size_t comprimento = strlen(t->simbolo);
                if (comprimento > tamanho - posicao ||
                    memcmp(palavra + posicao, t->simbolo, comprimento)) continue;
                posicao += comprimento;
            }
            destino = indice(a, t->destino);
            chave = destino * (tamanho + 1) + posicao;
            if (!visitados[chave]) {
                visitados[chave] = 1;
                EXIGIR(fim < limite, "Fila excedeu o numero de configuracoes.");
                fila[fim++] = (Configuracao){destino, posicao};
            }
        }
    }
    free(fila); free(visitados);
    return resultado;
}

static void comparar_palavras(const Automato *afn, const Automato *afd, Buffer *palavra, unsigned restante)
{
    size_t i, tamanho = palavra->tamanho;
    ++palavras;
    EXIGIR(oraculo_aceita(afn, palavra->dados) == oraculo_aceita(afd, palavra->dados), "AFN e AFD discordam.");
    if (!restante) return;
    for (i = 0; i < afn->alfabeto.quantidade; ++i) {
        EXIGIR(buffer_adicionar(palavra, afn->alfabeto.itens[i], NULL), "Sem memoria.");
        comparar_palavras(afn, afd, palavra, restante - 1);
        palavra->tamanho = tamanho;
        palavra->dados[tamanho] = 0;
    }
}

static void conferir_afd(const Automato *afd)
{
    size_t i, j, k;
    Erro erro = {{0}};
    EXIGIR(automato_validar(afd, &erro), erro.mensagem);
    EXIGIR(afd->iniciais.quantidade == 1, "AFD com quantidade incorreta de iniciais.");
    EXIGIR(afd->quantidade_transicoes == afd->estados.quantidade * afd->alfabeto.quantidade,
           "AFD incompleto.");
    for (i = 0; i < afd->estados.quantidade; ++i)
        for (j = 0; j < afd->alfabeto.quantidade; ++j) {
            size_t quantidade = 0;
            for (k = 0; k < afd->quantidade_transicoes; ++k) {
                const Transicao *t = &afd->transicoes[k];
                if (!strcmp(t->origem, afd->estados.itens[i]) &&
                    !strcmp(t->simbolo, afd->alfabeto.itens[j])) ++quantidade;
            }
            EXIGIR(quantidade == 1, "Transicao nao deterministica ou ausente.");
        }
}

static void testar_automato(const Automato *afn, const char *nome, const char *pasta)
{
    Automato afd = {0}, novamente = {0}, relido = {0};
    Erro erro = {{0}};
    Buffer palavra = {0};
    char *original = NULL, *depois = NULL, *json = NULL, *repetido = NULL;
    char temporario[2048];
    ++casos;
    EXIGIR(automato_escrever_json(afn, &original, &erro), erro.mensagem);
    EXIGIR(converter_afn_afd(afn, &afd, &erro), erro.mensagem);
    conferir_afd(&afd);
    EXIGIR(buffer_adicionar(&palavra, "", &erro), erro.mensagem);
    comparar_palavras(afn, &afd, &palavra, 8);
    buffer_liberar(&palavra);
    EXIGIR(automato_escrever_json(afn, &depois, &erro), erro.mensagem);
    EXIGIR(!strcmp(original, depois), "Conversor modificou a entrada.");
    EXIGIR(automato_escrever_json(&afd, &json, &erro), erro.mensagem);
    EXIGIR(automato_ler_json(json, &relido, &erro), erro.mensagem);
    conferir_afd(&relido);
    EXIGIR(automato_escrever_json(&relido, &repetido, &erro), erro.mensagem);
    EXIGIR(!strcmp(json, repetido), "Serializacao JSON mudou o resultado.");
    free(repetido); repetido = NULL;
    EXIGIR(converter_afn_afd(afn, &novamente, &erro), erro.mensagem);
    EXIGIR(automato_escrever_json(&novamente, &repetido, &erro), erro.mensagem);
    EXIGIR(!strcmp(json, repetido), "Conversoes sucessivas diferentes.");
    EXIGIR(snprintf(temporario, sizeof temporario, "%s/temporario_lfa_%lu_%zu.json",
                   pasta, (unsigned long)time(NULL), casos) < (int)sizeof temporario, "Caminho longo.");
    EXIGIR(!arquivo_json_existe(temporario), "Arquivo temporario ja existe.");
    EXIGIR(automato_salvar_json(afn, temporario, &erro), erro.mensagem);
    EXIGIR(automato_carregar_json(temporario, &relido, &erro), erro.mensagem);
    EXIGIR(remove(temporario) == 0, "Nao foi possivel remover o arquivo temporario.");
    free(repetido); repetido = NULL;
    EXIGIR(automato_escrever_json(&relido, &repetido, &erro), erro.mensagem);
    EXIGIR(!strcmp(original, repetido), "Gravacao em disco alterou os dados.");
    printf("OK %s: %zu estados, %zu transicoes\n", nome, afd.estados.quantidade, afd.quantidade_transicoes);
    free(original); free(depois); free(json); free(repetido);
    automato_liberar(&afd); automato_liberar(&novamente); automato_liberar(&relido);
}

static void testar_contrato(const char *pasta)
{
    Automato a = {0};
    Erro erro = {{0}};
    char caminho[2048], *json = NULL;
    const char *campo_finais, *campo_iniciais;
    snprintf(caminho, sizeof caminho, "%s/test_professor.json", pasta);
    EXIGIR(automato_carregar_json(caminho, &a, &erro), erro.mensagem);
    EXIGIR(a.quantidade_transicoes == 4, "Exemplo do professor tem quatro transicoes.");
    EXIGIR(!strcmp(a.transicoes[0].origem, "Q0"), "Indice 0 deve ser origem.");
    EXIGIR(!strcmp(a.transicoes[0].destino, "Q1"), "Indice 1 deve ser destino.");
    EXIGIR(!strcmp(a.transicoes[0].simbolo, "a"), "Indice 2 deve ser simbolo.");
    EXIGIR(oraculo_aceita(&a, "ab") && !oraculo_aceita(&a, "a"), "Linguagem do exemplo incorreta.");
    EXIGIR(automato_escrever_json(&a, &json, &erro), erro.mensagem);
    campo_finais = strstr(json, "\"estados-finais\"");
    campo_iniciais = strstr(json, "\"estados-iniciais\"");
    EXIGIR(campo_finais && campo_iniciais && campo_finais < campo_iniciais, "Ordem dos campos.");
    EXIGIR(strstr(json, "[\"Q0\", \"Q1\", \"a\"]") != NULL, "Ordem da tripla gravada.");
    free(json); automato_liberar(&a);
}

int main(int argc, char **argv)
{
    const char *pasta = argc > 1 ? argv[1] : "testes";
    size_t i;
    char caminho[2048];
    Erro erro = {{0}};
    for (i = 0; i < sizeof arquivos_teste / sizeof arquivos_teste[0]; ++i) {
        Automato a = {0};
        EXIGIR(snprintf(caminho, sizeof caminho, "%s/%s", pasta, arquivos_teste[i]) < (int)sizeof caminho,
               "Caminho longo demais.");
        EXIGIR(automato_carregar_json(caminho, &a, &erro), erro.mensagem);
        testar_automato(&a, arquivos_teste[i], pasta);
        automato_liberar(&a);
    }
    for (i = 0; i < sizeof casos_validos / sizeof casos_validos[0]; ++i) {
        Automato a = {0};
        EXIGIR(automato_ler_json(casos_validos[i].json, &a, &erro), erro.mensagem);
        testar_automato(&a, casos_validos[i].nome, pasta);
        automato_liberar(&a);
    }
    for (i = 0; i < sizeof casos_invalidos / sizeof casos_invalidos[0]; ++i) {
        Automato a = {0};
        char *antes = NULL, *depois = NULL;
        EXIGIR(automato_ler_json(casos_validos[0].json, &a, &erro), erro.mensagem);
        EXIGIR(automato_escrever_json(&a, &antes, &erro), erro.mensagem);
        EXIGIR(!automato_ler_json(casos_invalidos[i], &a, &erro), "JSON invalido foi aceito.");
        EXIGIR(automato_escrever_json(&a, &depois, &erro), erro.mensagem);
        EXIGIR(!strcmp(antes, depois), "Leitura invalida alterou automato anterior.");
        free(antes); free(depois); automato_liberar(&a);
    }
    EXIGIR(simbolo_lambda("\xCE\xBB") && simbolo_lambda("\xCE\xB5"), "Aliases Unicode.");
    EXIGIR(!simbolo_lambda("?"), "Interrogacao nao e lambda.");
    testar_contrato(pasta);
    testar_operacoes(pasta);
    testar_exportacao(pasta);
    printf("SUCESSO: %zu casos, %zu palavras, %zu verificacoes, %zu entradas invalidas rejeitadas.\n",
           casos, palavras, verificacoes, sizeof casos_invalidos / sizeof casos_invalidos[0]);
    return EXIT_SUCCESS;
}
