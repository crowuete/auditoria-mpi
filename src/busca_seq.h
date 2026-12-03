#ifndef BUSCA_SEQ_H
#define BUSCA_SEQ_H

#include <stdint.h>

#include "espaco_busca.h"
#include "sha256.h"

typedef struct {
    int      encontrada;
    char     senha[COMPRIMENTO_MAX + 1];
    uint64_t indice;
    uint64_t tentativas;
} ResultadoBusca;

void buscar_faixa_sequencial(const uint8_t hash_alvo[SHA256_TAM_RESUMO],
                             const Alfabeto *alfabeto, int comprimento,
                             uint64_t inicio, uint64_t fim,
                             ResultadoBusca *resultado);

#endif
