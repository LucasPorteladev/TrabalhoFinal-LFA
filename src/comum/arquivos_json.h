#ifndef LFA_ARQUIVOS_JSON_H
#define LFA_ARQUIVOS_JSON_H

#include "automato.h"

/* A leitura recebe Automato inicializado e preserva seu conteudo em falhas. */
int automato_ler_json(const char *texto, Automato *saida, Erro *erro);
int automato_carregar_json(const char *caminho, Automato *saida, Erro *erro);
/* Aloca *texto no sucesso e deixa NULL na falha; o chamador libera com free(). */
int automato_escrever_json(const Automato *automato, char **texto, Erro *erro);
/* Substitui o arquivo de destino; a interface deve confirmar a sobrescrita. */
int automato_salvar_json(const Automato *automato, const char *caminho, Erro *erro);
int arquivo_json_existe(const char *caminho);

#endif
