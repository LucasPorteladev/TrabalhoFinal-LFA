#include "interseccao.h"
#include "../comum/operacoes_auxiliares.h"
/* Usa o produto para aceitar apenas as palavras reconhecidas por ambos os AFDs. */
int interseccao_afd(const Automato *a, const Automato *b, Automato *saida, Erro *erro)
{
    return afd_produto(a, b, PRODUTO_INTERSECCAO, saida, erro);
}
