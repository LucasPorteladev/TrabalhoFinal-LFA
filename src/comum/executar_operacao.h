#ifndef LFA_EXECUTAR_OPERACAO_H
#define LFA_EXECUTAR_OPERACAO_H
#include "automato.h"
/* Opcoes 5 e 10 usam suas APIs de consulta/exportacao, sem gerar novo automato. */
int executar_operacao(int opcao, const Automato *a, const Automato *b, Automato *saida, Erro *erro);
#endif
