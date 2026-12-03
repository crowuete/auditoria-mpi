#ifndef ENTRADA_H
#define ENTRADA_H

#include <stddef.h>
#include <stdint.h>

#include "sha256.h"

#define USUARIO_MAX 64

typedef struct {
    char    usuario[USUARIO_MAX + 1];
    uint8_t hash_alvo[SHA256_TAM_RESUMO];
} Credencial;

int carregar_credencial(const char *caminho, const char *usuario_desejado, Credencial *credencial);

int hex_para_bytes(const char *hex, uint8_t *bytes, size_t tamanho);

void bytes_para_hex(const uint8_t *bytes, size_t tamanho, char *hex);

#endif
