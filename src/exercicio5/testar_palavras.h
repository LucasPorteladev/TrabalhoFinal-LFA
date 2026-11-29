#ifndef LFA_TESTAR_PALAVRAS_H
#define LFA_TESTAR_PALAVRAS_H
#include "../comum/automato.h"

/* Retorno da funcao: sucesso/erro. Aceitacao da palavra: parametro aceita.
   Fora do alfabeto e rejeicao normal, nao erro na estrutura do automato. */
int testar_simbolos(const Automato *a, const char *const *simbolos, size_t quantidade, int *aceita, Erro *erro);
int palavra_exige_tokens(const Automato *a);
/* Texto continuo para caracteres UTF-8. Para simbolos compostos, separa
   tokens ou preserva tudo se os separadores fizerem parte do alfabeto. */
int testar_palavra(const Automato *a, const char *texto, int *aceita, Erro *erro);
int testar_palavra_json(const Automato *a, const char *texto, int *aceita, Erro *erro);
/* No terminal, o prefixo :json permite informar a sequência exata de símbolos. */
int testar_consulta(const Automato *a, const char *texto, int *aceita, Erro *erro);
#endif
