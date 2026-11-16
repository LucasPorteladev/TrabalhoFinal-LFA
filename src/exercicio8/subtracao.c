#include "subtracao.h"
#include "../comum/operacoes_auxiliares.h"
int subtracao_afd(const Automato *a, const Automato *b, Automato *saida, Erro *erro)
{
    return afd_produto(a, b, PRODUTO_SUBTRACAO, saida, erro);
}
