#include "complemento.h"
#include "../comum/operacoes_auxiliares.h"

/* Aceita, sobre o alfabeto declarado, as palavras rejeitadas pelo AFD original. */
int complemento_afd(const Automato *entrada, Automato *saida, Erro *erro)
{
    Automato resultado = {0};
    ListaStrings finais = {0};
    size_t i;
    if (entrada == saida) return erro_definir(erro, "Use uma saida diferente da entrada.");
    /* Inverter finais so complementa a linguagem se o AFD estiver completo. */
    if (!afd_completar(entrada, &entrada->alfabeto, &resultado, erro)) return 0;
    for (i = 0; i < resultado.estados.quantidade; ++i)
        if (!lista_contem(&resultado.finais, resultado.estados.itens[i]) &&
            !lista_adicionar(&finais, resultado.estados.itens[i], erro)) {
            lista_liberar(&finais); automato_liberar(&resultado); return 0;
        }
    lista_liberar(&resultado.finais);
    resultado.finais = finais;
    automato_liberar(saida);
    *saida = resultado;
    return 1;
}
