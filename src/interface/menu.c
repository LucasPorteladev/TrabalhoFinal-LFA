#include "arquivos_entrada.h"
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
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* Mostra a pergunta e entrega ao chamador uma linha alocada, sem a quebra final. */
static char *ler_linha(const char *pergunta)
{
    Buffer linha = {0};
    int c;
    fputs(pergunta, stdout);
    fflush(stdout);
    while ((c = getchar()) != EOF && c != '\n') {
        if (!buffer_caractere(&linha, (char)c, NULL)) {
            buffer_liberar(&linha);
            return NULL;
        }
    }
    if (c == EOF && !linha.tamanho) { buffer_liberar(&linha); return NULL; }
    if (c == '\n' && linha.tamanho && linha.dados[linha.tamanho - 1] == '\r')
        linha.dados[--linha.tamanho] = 0;
    if (!linha.dados) return texto_copiar("");
    return linha.dados;
}

/* Retira apenas as aspas que envolvem o caminho inteiro. */
static void retirar_aspas(char *caminho)
{
    size_t tamanho = strlen(caminho);
    if (tamanho >= 2 && caminho[0] == '"' && caminho[tamanho - 1] == '"') {
        memmove(caminho, caminho + 1, tamanho - 2);
        caminho[tamanho - 2] = 0;
    }
}

/* Prioriza o nome exato e também aceita a escolha sem a extensão .json. */
static const char *buscar_entrada(const ListaStrings *nomes, const char *escolha)
{
    const char *sem_extensao = NULL;
    size_t i, tamanho = strlen(escolha);
    for (i = 0; i < nomes->quantidade; ++i) {
        const char *nome = nomes->itens[i];
        if (!strcmp(nome, escolha)) return nome;
        if (!sem_extensao && strlen(nome) == tamanho + 5 && !strncmp(nome, escolha, tamanho))
            sem_extensao = nome;
    }
    return sem_extensao;
}

/* Atualiza o catálogo e resolve a escolha por número, nome ou caminho direto. */
static char *escolher_arquivo(const char *titulo)
{
    ListaStrings nomes = {0};
    Erro erro = {{0}};
    char *escolha = NULL;
    size_t i;
    puts(titulo);
    if (!entradas_listar("entradas", &nomes, &erro)) printf("Aviso: %s\n", erro.mensagem);
    if (!nomes.quantidade) puts("Nenhum arquivo JSON listado em entradas/.");
    else {
        puts("Arquivos JSON em entradas/:");
        for (i = 0; i < nomes.quantidade; ++i) printf("%zu - %s\n", i + 1, nomes.itens[i]);
    }
    puts("Escolha pelo numero listado ou digite o nome com ou sem .json.");
    puts("Para abrir um arquivo de outra pasta, informe o caminho.");
    for (;;) {
        const char *inicio, *nome;
        Buffer caminho = {0};
        char *fim;
        unsigned long long numero;
        escolha = ler_linha("Arquivo (numero, nome ou caminho; 0/Enter cancela): ");
        if (!escolha) break;
        retirar_aspas(escolha);
        if (!*escolha) { free(escolha); escolha = NULL; break; }
        inicio = escolha;
        while (isspace((unsigned char)*inicio)) ++inicio;
        errno = 0;
        numero = strtoull(inicio, &fim, 10);
        if (fim != inicio) while (isspace((unsigned char)*fim)) ++fim;
        if (fim != inicio && !*fim) {
            if (!errno && *inicio != '-' && numero == 0) { free(escolha); escolha = NULL; break; }
            if (errno || *inicio == '-' || numero > SIZE_MAX || numero > nomes.quantidade) {
                puts("Numero de arquivo invalido. Escolha um dos numeros listados.");
                free(escolha); escolha = NULL;
                continue;
            }
            nome = nomes.itens[(size_t)numero - 1];
        } else {
            nome = buscar_entrada(&nomes, escolha);
            if (!nome) {
                if (strpbrk(escolha, "/\\") || escolha[1] == ':' || arquivo_json_existe(escolha)) break;
                puts("Arquivo nao encontrado em entradas/. Confira o nome ou informe o caminho.");
                free(escolha); escolha = NULL;
                continue;
            }
        }
        free(escolha); escolha = NULL;
        if (buffer_adicionar(&caminho, "entradas/", &erro) && buffer_adicionar(&caminho, nome, &erro)) {
            escolha = caminho.dados;
            printf("Selecionado: %s\n", escolha);
        } else {
            fprintf(stderr, "ERRO: %s\n", erro.mensagem);
            buffer_liberar(&caminho);
        }
        break;
    }
    lista_liberar(&nomes);
    return escolha;
}

/* Oferece a gravação e confirma a substituição de um arquivo existente. */
static void salvar_resultado(const Automato *gerado)
{
    Erro erro = {{0}};
    Buffer caminho = {0};
    EstadoGravacao gravacao;
    char *nome = ler_linha("Nome do JSON em saidas/ (Enter nao salva): ");
    if (!nome) return;
    retirar_aspas(nome);
    if (!*nome) { free(nome); return; }
    gravacao = salvar_em_saidas(gerado, nome, 0, &caminho, &erro);
    if (gravacao == SAIDA_EXISTE) {
        printf("Destino: %s\n", caminho.dados);
        char *resposta = ler_linha("Arquivo existente. Substituir? [s/N]: ");
        int confirmar = resposta && (!strcmp(resposta, "s") || !strcmp(resposta, "S"));
        free(resposta);
        if (confirmar) gravacao = salvar_em_saidas(gerado, nome, 1, &caminho, &erro);
    }
    if (gravacao == SAIDA_GRAVADA) printf("Salvo em: %s\n", caminho.dados);
    else if (gravacao != SAIDA_EXISTE) fprintf(stderr, "ERRO: %s\n", erro.mensagem);
    buffer_liberar(&caminho);
    free(nome);
}

/* Exibe o JSON do último autômato da sessão e oferece a gravação. */
static void exportar_ultimo(const Automato *ultimo)
{
    Erro erro = {{0}};
    char *json = NULL;
    if (!gerar_json_automato(ultimo, &json, &erro)) { puts(erro.mensagem); return; }
    printf("\nJSON do ultimo automato gerado:\n%s\n", json);
    free(json);
    salvar_resultado(ultimo);
}

/* Carrega as entradas, executa a transformação e guarda o resultado da sessão. */
static void operar_arquivos(int opcao, Automato *ultimo)
{
    Automato afn = {0}, afd = {0}, segundo = {0};
    Erro erro = {{0}};
    char *caminho = escolher_arquivo("Automato A");
    char *json = NULL, *caminho_b = NULL;
    if (!caminho) return;
    if (!automato_carregar_json(caminho, &afn, &erro)) goto falha;
    if (opcao >= 6 && opcao <= 8) {
        if (opcao == 8) puts("Subtracao: linguagem de A menos linguagem de B (A - B).");
        caminho_b = escolher_arquivo("Automato B (AFD)");
        if (!caminho_b) goto fim;
        if (!automato_carregar_json(caminho_b, &segundo, &erro)) goto falha;
    }
    if (!executar_operacao(opcao, &afn, &segundo, &afd, &erro) ||
        !automato_escrever_json(&afd, &json, &erro)) goto falha;
    printf("\nAutomato resultante:\n%s\nEstados: %zu | Transicoes: %zu\n",
           json, afd.estados.quantidade, afd.quantidade_transicoes);
    /* Transfere o resultado para o menu, onde a opção 10 o reutiliza.
       Zera afd para evitar que a limpeza desta função libere seus dados. */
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

/* Carrega o autômato uma vez para testar várias palavras até voltar ao menu. */
static void consultar_palavras(void)
{
    Automato a = {0};
    Erro erro = {{0}};
    char *caminho = escolher_arquivo("Automato para testar palavras");
    if (!caminho) return;
    if (!automato_carregar_json(caminho, &a, &erro)) {
        fprintf(stderr, "ERRO: %s\n", erro.mensagem); free(caminho); return;
    }
    free(caminho);
    puts("Enter testa a palavra vazia. Digite :voltar para retornar ao menu.");
    puts("Use :json [\"a b\", \" \"] para informar a sequencia exata de simbolos.");
    if (palavra_exige_tokens(&a)) puts("Use espacos entre tokens quando eles nao fizerem parte do alfabeto.");
    else puts("Digite a palavra sem separadores (caracteres UTF-8).");
    for (;;) {
        char *palavra = ler_linha("Palavra: ");
        int aceita;
        if (!palavra) break;
        if (!strcmp(palavra, ":voltar")) { free(palavra); break; }
        if (!testar_consulta(&a, palavra, &aceita, &erro)) fprintf(stderr, "ERRO: %s\n", erro.mensagem);
        else puts(aceita ? "ACEITA" : "REJEITADA");
        free(palavra);
    }
    automato_liberar(&a);
}

/* Mantém a sessão do terminal e encaminha cada opção escolhida. */
int main(void)
{
    Automato ultimo = {0};
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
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
    return 0;
}
