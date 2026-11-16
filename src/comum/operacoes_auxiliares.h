#ifndef LFA_OPERACOES_AUXILIARES_H
#define LFA_OPERACOES_AUXILIARES_H

#include "automato.h"
#include <stdint.h>

size_t automato_indice_estado(const Automato *a, const char *nome);
/* Expande o vetor de presenca ate incluir todos os destinos lambda.
   Recebe automato validado e um byte por estado, na ordem de a->estados. */
void automato_fecho_lambda(const Automato *a, unsigned char *conjunto);
int automato_nome_novo(const Automato *a, const char *prefixo, char *nome, size_t tamanho, Erro *erro);
/* Aceita AFD parcial: transicoes ausentes sao tratadas por afd_completar. */
int afd_validar(const Automato *a, Erro *erro);
/* Retorna SIZE_MAX quando nao existe transicao para esse simbolo. */
size_t afd_destino(const Automato *a, size_t origem, const char *simbolo);
int afd_completar(const Automato *a, const ListaStrings *alfabeto, Automato *saida, Erro *erro);

typedef enum { PRODUTO_UNIAO, PRODUTO_INTERSECCAO, PRODUTO_SUBTRACAO } TipoProduto;
int afd_produto(const Automato *a, const Automato *b, TipoProduto tipo, Automato *saida, Erro *erro);

#endif
