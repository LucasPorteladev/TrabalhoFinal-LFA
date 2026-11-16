#include "uniao.h"
#include "../comum/operacoes_auxiliares.h"
int uniao_afd(const Automato *a, const Automato *b, Automato *saida, Erro *erro)
{
    return afd_produto(a, b, PRODUTO_UNIAO, saida, erro);
}
