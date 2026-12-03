#ifndef BUSCA_MPI_H
#define BUSCA_MPI_H

#include <stdint.h>

#include "busca_seq.h"

#ifndef CANDIDATAS_POR_RODADA
#define CANDIDATAS_POR_RODADA 65536u
#endif

typedef struct {
    int      valida;
    uint8_t  hash_alvo[SHA256_TAM_RESUMO];
    Alfabeto alfabeto;
    int      comprimento;
    uint64_t tamanho_espaco;
} ConfiguracaoBusca;

void calcular_faixa_processo(int identificador_processo, int total_processos,
                             uint64_t tamanho_espaco,
                             uint64_t *inicio, uint64_t *fim);

int distribuir_configuracao(int identificador_processo, int total_processos,
                            ConfiguracaoBusca *configuracao);

int buscar_com_mpi(int identificador_processo, int total_processos,
                   const ConfiguracaoBusca *configuracao,
                   ResultadoBusca *resultado,
                   double *tempo_busca_segundos);

#endif
