#ifndef LFA_ARQUIVOS_ENTRADA_H
#define LFA_ARQUIVOS_ENTRADA_H

#include "../comum/automato.h"

/* Lista arquivos JSON da pasta, sem subpastas, ordenados por nome.
   nomes deve estar inicializada; falhas preservam seu conteudo anterior. */
int entradas_listar(const char *pasta, ListaStrings *nomes, Erro *erro);

#endif
