#ifndef LFA_TESTAR_PALAVRAS_H
#define LFA_TESTAR_PALAVRAS_H
#include "../comum/automato.h"

/* Retorno da funcao: sucesso/erro. Aceitacao da palavra: parametro aceita.
   Fora do alfabeto e rejeicao normal, nao erro na estrutura do automato. */
int testar_simbolos(const Automato *a, const char *const *simbolos, size_t quantidade, int *aceita, Erro *erro);
int palavra_exige_tokens(const Automato *a);
/* Para alfabetos de caracteres UTF-8, recebe texto continuo; para simbolos
   com mais de um caractere, recebe tokens separados por espacos/tabulacoes. */
int testar_palavra(const Automato *a, const char *texto, int *aceita, Erro *erro);
#endif
