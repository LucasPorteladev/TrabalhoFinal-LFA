#include "executar_operacao.h"
#include "../exercicio1/multiplos_iniciais.h"
#include "../exercicio2/eliminar_lambda.h"
#include "../exercicio3/converter_afn_afd.h"
#include "../exercicio4/minimizar_afd.h"
#include "../exercicio6/uniao.h"
#include "../exercicio7/interseccao.h"
#include "../exercicio8/subtracao.h"
#include "../exercicio9/complemento.h"

/* Encaminha as operações que geram autômatos ao algoritmo correspondente. */
int executar_operacao(int opcao, const Automato *a, const Automato *b, Automato *saida, Erro *erro)
{
    switch (opcao) {
    case 1: return converter_multiplos_iniciais(a, saida, erro);
    case 2: return eliminar_lambda(a, saida, erro);
    case 3: return converter_afn_afd(a, saida, erro);
    case 4: return minimizar_afd(a, saida, erro);
    case 6: case 7: case 8:
        if (!b) return erro_definir(erro, "Informe o segundo AFD.");
        if (opcao == 6) return uniao_afd(a, b, saida, erro);
        if (opcao == 7) return interseccao_afd(a, b, saida, erro);
        return subtracao_afd(a, b, saida, erro);
    case 9: return complemento_afd(a, saida, erro);
    default: return erro_definir(erro, "Operacao invalida.");
    }
}
