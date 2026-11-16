#include "menu.h"
#include "arquivos_exemplos.h"
#include "../comum/arquivos_json.h"
#include "../comum/executar_operacao.h"
#include "../exercicio5/testar_palavras.h"
#include "../exercicio10/gerar_json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <stdint.h>

static char *ler_linha(const char *pergunta)
{
    Buffer linha = {0};
    int c;
    fputs(pergunta, stdout);
    fflush(stdout);
    while ((c = getchar()) != EOF && c != '\n') {
        if (c != '\r' && !buffer_caractere(&linha, (char)c, NULL)) {
            buffer_liberar(&linha);
            return NULL;
        }
    }
    if (c == EOF && !linha.tamanho) { buffer_liberar(&linha); return NULL; }
    if (!linha.dados) return texto_copiar("");
    return linha.dados;
}

static void retirar_aspas(char *caminho)
{
    size_t tamanho = strlen(caminho);
    if (tamanho >= 2 && caminho[0] == '"' && caminho[tamanho - 1] == '"') {
        memmove(caminho, caminho + 1, tamanho - 2);
        caminho[tamanho - 2] = 0;
    }
}

static char *escolher_arquivo(const char *titulo)
{
    ListaStrings nomes = {0};
    Erro erro = {{0}};
    char *escolha = NULL;
    size_t i;
    puts(titulo);
    if (!exemplos_listar("exemplos", &nomes, &erro)) printf("Aviso: %s\n", erro.mensagem);
    if (!nomes.quantidade) puts("Nenhum arquivo JSON listado em exemplos/.");
    else {
        puts("Arquivos JSON de exemplos/:");
        for (i = 0; i < nomes.quantidade; ++i) printf("%zu - %s\n", i + 1, nomes.itens[i]);
    }
    puts("Voce tambem pode informar o caminho de outro arquivo JSON.");
    for (;;) {
        const char *inicio;
        char *fim;
        unsigned long long numero;
        escolha = ler_linha("Arquivo (numero ou caminho; 0/Enter cancela): ");
        if (!escolha) break;
        retirar_aspas(escolha);
        if (!*escolha) break;
        inicio = escolha;
        while (isspace((unsigned char)*inicio)) ++inicio;
        errno = 0;
        numero = strtoull(inicio, &fim, 10);
        if (fim == inicio) break;
        while (isspace((unsigned char)*fim)) ++fim;
        if (*fim) break; /* Um caminho como 1.json nao e uma escolha numerica. */
        if (!errno && *inicio != '-' && numero == 0) { *escolha = 0; break; }
        if (errno || *inicio == '-' || numero > SIZE_MAX || numero > nomes.quantidade) {
            puts("Numero de arquivo invalido. Escolha um dos numeros listados.");
            free(escolha); escolha = NULL;
            continue;
        }
        {
            Buffer caminho = {0};
            int ok = buffer_adicionar(&caminho, "exemplos/", &erro) &&
                buffer_adicionar(&caminho, nomes.itens[(size_t)numero - 1], &erro);
            free(escolha); escolha = NULL;
            if (ok) { escolha = caminho.dados; printf("Selecionado: %s\n", escolha); }
            else { fprintf(stderr, "ERRO: %s\n", erro.mensagem); buffer_liberar(&caminho); }
        }
        break;
    }
    lista_liberar(&nomes);
    return escolha;
}

static void salvar_resultado(const Automato *gerado)
{
    Erro erro = {{0}};
    char *destino = ler_linha("Salvar JSON em (Enter nao salva): ");
    if (!destino) return;
    retirar_aspas(destino);
    if (!*destino) { free(destino); return; }
    if (arquivo_json_existe(destino)) {
        char *resposta = ler_linha("Arquivo existente. Substituir? [s/N]: ");
        int confirmar = resposta && (!strcmp(resposta, "s") || !strcmp(resposta, "S"));
        free(resposta);
        if (!confirmar) { free(destino); return; }
    }
    if (!salvar_json_gerado(gerado, destino, &erro)) fprintf(stderr, "ERRO: %s\n", erro.mensagem);
    else printf("Salvo em: %s\n", destino);
    free(destino);
}

static void exportar_ultimo(const Automato *ultimo)
{
    Erro erro = {{0}};
    char *json = NULL;
    if (!gerar_json_automato(ultimo, &json, &erro)) { puts(erro.mensagem); return; }
    printf("\nJSON do ultimo automato gerado:\n%s\n", json);
    free(json);
    salvar_resultado(ultimo);
}

static void operar_arquivos(int opcao, Automato *ultimo)
{
    Automato afn = {0}, afd = {0}, segundo = {0};
    Erro erro = {{0}};
    char *caminho = escolher_arquivo("Automato A");
    char *json = NULL, *caminho_b = NULL;
    if (!caminho) return;
    retirar_aspas(caminho);
    if (!*caminho) goto fim;
    if (!automato_carregar_json(caminho, &afn, &erro)) goto falha;
    if (opcao >= 6 && opcao <= 8) {
        if (opcao == 8) puts("Subtracao: linguagem de A menos linguagem de B (A - B).");
        caminho_b = escolher_arquivo("Automato B (AFD)");
        if (!caminho_b) goto fim;
        retirar_aspas(caminho_b);
        if (!*caminho_b) goto fim;
        if (!automato_carregar_json(caminho_b, &segundo, &erro)) goto falha;
    }
    if (!executar_operacao(opcao, &afn, &segundo, &afd, &erro) ||
        !automato_escrever_json(&afd, &json, &erro)) goto falha;
    printf("\nAutomato resultante:\n%s\nEstados: %zu | Transicoes: %zu\n",
           json, afd.estados.quantidade, afd.quantidade_transicoes);
    /* Transfere os ponteiros para o menu; zerar afd evita libera-los em fim. */
    automato_liberar(ultimo);
    *ultimo = afd;
    automato_inicializar(&afd);
    salvar_resultado(ultimo);
    goto fim;
falha:
    fprintf(stderr, "ERRO: %s\n", erro.mensagem);
fim:
    free(caminho); free(json); free(caminho_b);
    automato_liberar(&afn); automato_liberar(&afd); automato_liberar(&segundo);
}

static void consultar_palavras(void)
{
    Automato a = {0};
    Erro erro = {{0}};
    char *caminho = escolher_arquivo("Automato para testar palavras");
    if (!caminho) return;
    retirar_aspas(caminho);
    if (!*caminho) { free(caminho); return; }
    if (!automato_carregar_json(caminho, &a, &erro)) {
        fprintf(stderr, "ERRO: %s\n", erro.mensagem); free(caminho); return;
    }
    free(caminho);
    puts("Enter testa a palavra vazia. Digite :voltar para retornar ao menu.");
    if (palavra_exige_tokens(&a)) puts("Alfabeto com simbolos compostos: separe os simbolos por espacos.");
    else puts("Digite a palavra sem separadores (caracteres UTF-8).");
    for (;;) {
        char *palavra = ler_linha("Palavra: ");
        int aceita;
        if (!palavra) break;
        if (!strcmp(palavra, ":voltar")) { free(palavra); break; }
        if (!testar_palavra(&a, palavra, &aceita, &erro)) fprintf(stderr, "ERRO: %s\n", erro.mensagem);
        else puts(aceita ? "ACEITA" : "REJEITADA");
        free(palavra);
    }
    automato_liberar(&a);
}

void executar_menu(void)
{
    Automato ultimo = {0};
    for (;;) {
        char *opcao;
        puts("\nTRABALHO LFA - AUTOMATOS EM C");
        puts("1 - AFN com multiplos iniciais para AFN-Lambda");
        puts("2 - AFN-Lambda para AFN");
        puts("3 - AFN para AFD");
        puts("4 - Minimizar AFD");
        puts("5 - Testar palavras");
        puts("6 - Uniao de dois AFDs");
        puts("7 - Interseccao de dois AFDs");
        puts("8 - Subtracao de dois AFDs (A - B)");
        puts("9 - Complemento de um AFD");
        puts("10 - Gerar/exportar JSON do ultimo automato gerado");
        puts("0 - Sair");
        opcao = ler_linha("Opcao: ");
        if (!opcao) break;
        if (!strcmp(opcao, "0")) { free(opcao); break; }
        if (!strcmp(opcao, "5")) consultar_palavras();
        else if (!strcmp(opcao, "10")) exportar_ultimo(&ultimo);
        else if (strlen(opcao) == 1 && opcao[0] >= '1' && opcao[0] <= '9')
            operar_arquivos(opcao[0] - '0', &ultimo);
        else puts("Opcao invalida. Escolha de 0 a 10.");
        free(opcao);
    }
    automato_liberar(&ultimo);
}
