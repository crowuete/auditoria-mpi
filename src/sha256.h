#ifndef SHA256_H
#define SHA256_H

#include <stddef.h>
#include <stdint.h>

#define SHA256_TAM_RESUMO 32
#define SHA256_TAM_BLOCO  64
#define SHA256_MAX_CURTA  55

typedef struct {
    uint32_t estado[8];
    uint8_t  bloco[SHA256_TAM_BLOCO];
    size_t   bytes_no_bloco;
    uint64_t total_bits;
} Sha256Contexto;

void sha256_inicializar(Sha256Contexto *contexto);

void sha256_atualizar(Sha256Contexto *contexto, const uint8_t *dados, size_t tamanho);

void sha256_finalizar(Sha256Contexto *contexto, uint8_t resumo[SHA256_TAM_RESUMO]);

void sha256_calcular(const uint8_t *dados, size_t tamanho, uint8_t resumo[SHA256_TAM_RESUMO]);

void sha256_mensagem_curta(const uint8_t *dados, size_t tamanho, uint8_t resumo[SHA256_TAM_RESUMO]);

#endif
