#ifndef LFA_GERAR_JSON_H
#define LFA_GERAR_JSON_H
#include "../comum/automato.h"

/* Recebe o ultimo resultado mantido pela interface. O chamador libera *json.
   Nao modifica o automato e preserva o contrato JSON do professor. */
int gerar_json_automato(const Automato *gerado, char **json, Erro *erro);
int salvar_json_gerado(const Automato *gerado, const char *caminho, Erro *erro);
#endif
