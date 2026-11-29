#include "uniao.h"
#include "../comum/operacoes_auxiliares.h"
/* Usa o produto para aceitar as palavras reconhecidas por pelo menos um dos AFDs. */
int uniao_afd(const Automato *a, const Automato *b, Automato *saida, Erro *erro)
{
    return afd_produto(a, b, PRODUTO_UNIAO, saida, erro);
}
