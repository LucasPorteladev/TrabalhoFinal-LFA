#ifndef LFA_AUTOMATO_H
#define LFA_AUTOMATO_H

#include "util.h"

typedef struct { char **itens; size_t quantidade; } ListaStrings;
typedef struct { char *origem, *destino, *simbolo; } Transicao;
/* O automato possui suas strings e vetores: inicialize com {0} e libere com
   automato_liberar. Copias da struct por atribuicao compartilham esses ponteiros;
   use automato_copiar quando ambos os objetos precisarem continuar validos. */
typedef struct {
    ListaStrings alfabeto, estados, iniciais, finais;
    Transicao *transicoes;
    size_t quantidade_transicoes;
} Automato;

void automato_inicializar(Automato *automato);
void automato_liberar(Automato *automato);
void lista_liberar(ListaStrings *lista);
int lista_contem(const ListaStrings *lista, const char *texto);
/* Copia o texto e ignora repeticoes, pois as listas representam conjuntos. */
int lista_adicionar(ListaStrings *lista, const char *texto, Erro *erro);
int simbolo_lambda(const char *simbolo);
int automato_adicionar_transicao(Automato *automato, const char *origem,
                                const char *destino, const char *simbolo, Erro *erro);
int automato_validar(const Automato *automato, Erro *erro);
/* Nas operacoes de transformacao, a saida deve estar inicializada e ser
   diferente das entradas; falhas preservam seu conteudo anterior. */
int automato_copiar(const Automato *origem, Automato *saida, Erro *erro);

#endif
