#ifndef LFA_CONVERTER_AFN_AFD_H
#define LFA_CONVERTER_AFN_AFD_H

#include "../comum/automato.h"

/* Saida inicializada e diferente de entrada. A entrada nao e modificada. */
int converter_afn_afd(const Automato *entrada, Automato *saida, Erro *erro);

#endif
