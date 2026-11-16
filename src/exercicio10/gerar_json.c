#include "gerar_json.h"
#include "../comum/arquivos_json.h"

static int possui_resultado(const Automato *gerado, Erro *erro)
{
    if (!gerado || !gerado->estados.quantidade)
        return erro_definir(erro, "Nenhum automato gerado. Execute primeiro uma operacao de 1 a 4 ou de 6 a 9.");
    return 1;
}

int gerar_json_automato(const Automato *gerado, char **json, Erro *erro)
{
    *json = NULL;
    if (!possui_resultado(gerado, erro)) return 0;
    return automato_escrever_json(gerado, json, erro);
}

int salvar_json_gerado(const Automato *gerado, const char *caminho, Erro *erro)
{
    if (!possui_resultado(gerado, erro)) return 0;
    if (!caminho || !*caminho) return erro_definir(erro, "Informe o caminho do arquivo JSON.");
    return automato_salvar_json(gerado, caminho, erro);
}
