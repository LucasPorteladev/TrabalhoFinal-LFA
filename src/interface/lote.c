#include "../comum/arquivos_json.h"
#include "../comum/executar_operacao.h"
#include "../exercicio5/testar_palavras.h"
#include "../exercicio10/gerar_json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

/* Lê os dados enviados pelo servidor pela entrada padrão até o fim do fluxo. */
static int ler_entrada(Buffer *texto, Erro *erro)
{
    char bloco[4097];
    size_t bytes;
#ifdef _WIN32
    /* Preserva CR e LF da entrada enviada pelo servidor. */
    if (_setmode(_fileno(stdin), _O_BINARY) < 0)
        return erro_definir(erro, "Nao foi possivel configurar a entrada.");
#endif
    while ((bytes = fread(bloco, 1, sizeof bloco - 1, stdin)) > 0) {
        if (memchr(bloco, 0, bytes)) return erro_definir(erro, "Byte NUL na entrada.");
        bloco[bytes] = 0;
        if (!buffer_adicionar(texto, bloco, erro)) return 0;
    }
    return !ferror(stdin) || erro_definir(erro, "Erro ao ler a entrada.");
}

/* Recebe o nome na primeira linha de stdin e o JSON no restante da entrada. */
static int salvar_lote(int substituir)
{
    Buffer entrada = {0}, caminho = {0};
    Automato automato = {0};
    Erro erro = {{0}};
    EstadoGravacao estado;
    char *json;
    int codigo = EXIT_FAILURE;
    if (!ler_entrada(&entrada, &erro)) goto fim;
    json = entrada.dados ? strchr(entrada.dados, '\n') : NULL;
    if (!json) { erro_definir(&erro, "Informe um nome seguido do JSON."); goto fim; }
    *json++ = '\0';
    if (!automato_ler_json(json, &automato, &erro)) goto fim;
    estado = salvar_em_saidas(&automato, entrada.dados, substituir, &caminho, &erro);
    if (estado == SAIDA_GRAVADA) {
        puts(caminho.dados);
        codigo = EXIT_SUCCESS;
    } else if (estado == SAIDA_EXISTE) {
        erro_definir(&erro, "Arquivo existente: %s", caminho.dados);
        codigo = 3;
    } else if (estado == SAIDA_ERRO) codigo = 4;
fim:
    if (codigo != EXIT_SUCCESS) fprintf(stderr, "%s\n", erro.mensagem);
    buffer_liberar(&entrada);
    buffer_liberar(&caminho);
    automato_liberar(&automato);
    return codigo;
}

/* Para cada operação, o servidor executa este adaptador com os caminhos dos
   arquivos nos argumentos ou os dados de gravação na entrada padrão. */
int main(int argc, char **argv)
{
    Automato a = {0}, b = {0}, resultado = {0};
    Buffer entrada = {0};
    Erro erro = {{0}};
    char *json = NULL, *fim;
    long opcao;
    int binaria, aceita, ok = 0;

    if (argc < 3) goto uso;
    if (!strcmp(argv[1], "salvar")) {
        if (argc != 3 || (strcmp(argv[2], "novo") && strcmp(argv[2], "substituir"))) goto uso;
        return salvar_lote(!strcmp(argv[2], "substituir"));
    }
    if (!strcmp(argv[1], "validar")) opcao = 0;
    else {
        opcao = strtol(argv[1], &fim, 10);
        if (*fim || opcao < 1 || opcao > 10) goto uso;
    }
    binaria = opcao >= 6 && opcao <= 8;
    if (argc != ((binaria || opcao == 5) ? 4 : 3)) goto uso;
    if (opcao == 5 && strcmp(argv[3], "texto") && strcmp(argv[3], "simbolos")) goto uso;

    if (!automato_carregar_json(argv[2], &a, &erro)) goto fim;
    if (binaria && !automato_carregar_json(argv[3], &b, &erro)) goto fim;

    if (opcao == 0) ok = automato_escrever_json(&a, &json, &erro);
    else if (opcao == 5) {
        const char *palavra;
        if (!ler_entrada(&entrada, &erro)) goto fim;
        palavra = entrada.dados ? entrada.dados : "";
        ok = !strcmp(argv[3], "simbolos") ? testar_palavra_json(&a, palavra, &aceita, &erro)
                                         : testar_palavra(&a, palavra, &aceita, &erro);
        if (ok) puts(aceita ? "{\"aceita\":true}" : "{\"aceita\":false}");
    } else if (opcao == 10) ok = gerar_json_automato(&a, &json, &erro);
    else ok = executar_operacao((int)opcao, &a, binaria ? &b : NULL, &resultado, &erro) &&
              automato_escrever_json(&resultado, &json, &erro);

    if (ok && json) fputs(json, stdout);
fim:
    if (!ok) fprintf(stderr, "%s\n", erro.mensagem);
    buffer_liberar(&entrada);
    automato_liberar(&a); automato_liberar(&b); automato_liberar(&resultado);
    free(json);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
uso:
    fputs("Uso: lfa_lote <validar|1-10> A.json [B.json|texto|simbolos]\n", stderr);
    fputs("     lfa_lote salvar <novo|substituir>\n", stderr);
    return 2;
}
