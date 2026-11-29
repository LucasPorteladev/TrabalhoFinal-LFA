#include "multiplos_iniciais.h"
#include "../comum/operacoes_auxiliares.h"

/* Reúne vários estados iniciais em um único ponto de partida, preservando a linguagem. */
int converter_multiplos_iniciais(const Automato *entrada, Automato *saida, Erro *erro)
{
    Automato resultado = {0};
    char inicial[64];
    size_t i;
    if (entrada == saida) return erro_definir(erro, "Use uma saida diferente da entrada.");
    if (!automato_copiar(entrada, &resultado, erro)) return 0;
    if (!automato_nome_novo(&resultado, "INICIAL", inicial, sizeof inicial, erro) ||
        !lista_adicionar(&resultado.estados, inicial, erro)) goto falha;
    lista_liberar(&resultado.iniciais);
    if (!lista_adicionar(&resultado.iniciais, inicial, erro)) goto falha;
    /* O novo inicial alcança cada inicial antigo sem consumir um símbolo. */
    for (i = 0; i < entrada->iniciais.quantidade; ++i)
        if (!automato_adicionar_transicao(&resultado, inicial, entrada->iniciais.itens[i], "lambda", erro)) goto falha;
    automato_liberar(saida);
    *saida = resultado;
    return 1;
falha:
    automato_liberar(&resultado);
    return 0;
}
