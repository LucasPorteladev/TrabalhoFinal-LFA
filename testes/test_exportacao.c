#include "../src/exercicio10/gerar_json.h"
#include "../src/exercicio3/converter_afn_afd.h"
#include "../src/comum/arquivos_json.h"
#include "casos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define EXIGIR(c, m) do { if (!(c)) { \
    fprintf(stderr, "FALHA exportacao (%d): %s\n", __LINE__, (m)); exit(EXIT_FAILURE); \
} } while (0)

void testar_exportacao(const char *pasta)
{
    Automato vazio = {0};
    Erro erro = {{0}};
    char caminho[2048], temporario[2048], *json = NULL;
    size_t i;
    EXIGIR(!gerar_json_automato(NULL, &json, &erro) && !json, "Resultado ausente foi aceito.");
    EXIGIR(!gerar_json_automato(&vazio, &json, &erro) && !json, "Resultado vazio foi aceito.");
    EXIGIR(!salvar_json_gerado(&vazio, "nao_criar.json", &erro), "Gravacao sem resultado foi aceita.");
    for (i = 0; i < sizeof arquivos_teste / sizeof arquivos_teste[0]; ++i) {
        Automato entrada = {0}, gerado = {0}, relido = {0};
        char *antes = NULL, *depois = NULL, *disco = NULL;
        EXIGIR(snprintf(caminho, sizeof caminho, "%s/%s", pasta, arquivos_teste[i]) < (int)sizeof caminho, "Caminho longo.");
        EXIGIR(automato_carregar_json(caminho, &entrada, &erro), erro.mensagem);
        EXIGIR(converter_afn_afd(&entrada, &gerado, &erro), erro.mensagem);
        EXIGIR(automato_escrever_json(&gerado, &antes, &erro), erro.mensagem);
        EXIGIR(gerar_json_automato(&gerado, &json, &erro), erro.mensagem);
        EXIGIR(!strcmp(antes, json), "Exportacao alterou o JSON padrao.");
        EXIGIR(snprintf(temporario, sizeof temporario, "%s/exportacao_%lu_%zu.json", pasta,
            (unsigned long)time(NULL), i) < (int)sizeof temporario, "Caminho longo.");
        EXIGIR(!arquivo_json_existe(temporario), "Arquivo temporario ja existe.");
        EXIGIR(!salvar_json_gerado(&gerado, "", &erro), "Destino vazio aceito.");
        EXIGIR(!salvar_json_gerado(&gerado, NULL, &erro), "Destino ausente aceito.");
        EXIGIR(salvar_json_gerado(&gerado, temporario, &erro), erro.mensagem);
        EXIGIR(automato_carregar_json(temporario, &relido, &erro), erro.mensagem);
        EXIGIR(remove(temporario) == 0, "Falha ao remover temporario.");
        EXIGIR(automato_escrever_json(&relido, &disco, &erro), erro.mensagem);
        EXIGIR(automato_escrever_json(&gerado, &depois, &erro), erro.mensagem);
        EXIGIR(!strcmp(json, disco) && !strcmp(antes, depois), "Gravacao alterou o automato.");
        free(antes); free(depois); free(disco); free(json); json = NULL;
        automato_liberar(&entrada); automato_liberar(&gerado); automato_liberar(&relido);
    }
    printf("OK opcao 10: %zu resultados exportados e relidos no padrao do professor.\n", i);
}
