#ifndef LFA_GERAR_JSON_H
#define LFA_GERAR_JSON_H
#include "../comum/automato.h"

/* Recebe o ultimo resultado mantido pela interface. O chamador libera *json.
   Nao modifica o automato e preserva o contrato JSON do professor. */
int gerar_json_automato(const Automato *gerado, char **json, Erro *erro);
int salvar_json_gerado(const Automato *gerado, const char *caminho, Erro *erro);

typedef enum { SAIDA_ERRO, SAIDA_GRAVADA, SAIDA_EXISTE, SAIDA_NOME_INVALIDO } EstadoGravacao;

/* Usa apenas o nome do arquivo. O caminho deve ser um Buffer inicializado. */
EstadoGravacao salvar_em_saidas(const Automato *gerado, const char *nome,
                              int substituir, Buffer *caminho, Erro *erro);
#endif
