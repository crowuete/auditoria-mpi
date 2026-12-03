#include "sha256.h"
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static const uint32_t H_INICIAL[8] = {
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

#define CH(x, y, z)  (((x) & (y)) ^ (~(x) & (z)))
#define MAJ(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define BSIG0(x) (ROTR(x, 2) ^ ROTR(x, 13) ^ ROTR(x, 22))
#define BSIG1(x) (ROTR(x, 6) ^ ROTR(x, 11) ^ ROTR(x, 25))
#define SSIG0(x) (ROTR(x, 7) ^ ROTR(x, 18) ^ ((x) >> 3))
#define SSIG1(x) (ROTR(x, 17) ^ ROTR(x, 19) ^ ((x) >> 10))

static uint32_t ler_word_big_endian(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) |
           ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8)  |
           ((uint32_t)bytes[3]);
}

static void comprimir_bloco(uint32_t estado[8], const uint8_t bloco[SHA256_TAM_BLOCO])
{
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h;
    uint32_t temp1, temp2;
    int i;

    for (i = 0; i < 16; i++) {
        w[i] = ler_word_big_endian(bloco + 4 * i);
    }
    for (i = 16; i < 64; i++) {
        w[i] = SSIG1(w[i - 2]) + w[i - 7] + SSIG0(w[i - 15]) + w[i - 16];
    }

    a = estado[0]; b = estado[1]; c = estado[2]; d = estado[3];
    e = estado[4]; f = estado[5]; g = estado[6]; h = estado[7];

    for (i = 0; i < 64; i++) {
        temp1 = h + BSIG1(e) + CH(e, f, g) + K[i] + w[i];
        temp2 = BSIG0(a) + MAJ(a, b, c);
        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    estado[0] += a; estado[1] += b; estado[2] += c; estado[3] += d;
    estado[4] += e; estado[5] += f; estado[6] += g; estado[7] += h;
}

static void escrever_resumo(const uint32_t estado[8], uint8_t resumo[SHA256_TAM_RESUMO])
{
    int i;
    for (i = 0; i < 8; i++) {
        resumo[4 * i]     = (uint8_t)(estado[i] >> 24);
        resumo[4 * i + 1] = (uint8_t)(estado[i] >> 16);
        resumo[4 * i + 2] = (uint8_t)(estado[i] >> 8);
        resumo[4 * i + 3] = (uint8_t)(estado[i]);
    }
}

static void escrever_tamanho_em_bits(uint8_t bloco[SHA256_TAM_BLOCO], uint64_t total_bits)
{
    int i;
    for (i = 0; i < 8; i++) {
        bloco[SHA256_TAM_BLOCO - 1 - i] = (uint8_t)(total_bits >> (8 * i));
    }
}

void sha256_inicializar(Sha256Contexto *contexto)
{
    memcpy(contexto->estado, H_INICIAL, sizeof(H_INICIAL));
    contexto->bytes_no_bloco = 0;
    contexto->total_bits = 0;
}

void sha256_atualizar(Sha256Contexto *contexto, const uint8_t *dados, size_t tamanho)
{
    size_t i;
    for (i = 0; i < tamanho; i++) {
        contexto->bloco[contexto->bytes_no_bloco++] = dados[i];

        if (contexto->bytes_no_bloco == SHA256_TAM_BLOCO) {
            comprimir_bloco(contexto->estado, contexto->bloco);
            contexto->bytes_no_bloco = 0;
        }
    }
    contexto->total_bits += (uint64_t)tamanho * 8u;
}

void sha256_finalizar(Sha256Contexto *contexto, uint8_t resumo[SHA256_TAM_RESUMO])
{

    contexto->bloco[contexto->bytes_no_bloco++] = 0x80;

    if (contexto->bytes_no_bloco > SHA256_TAM_BLOCO - 8) {
        memset(contexto->bloco + contexto->bytes_no_bloco, 0,
               SHA256_TAM_BLOCO - contexto->bytes_no_bloco);
        comprimir_bloco(contexto->estado, contexto->bloco);
        contexto->bytes_no_bloco = 0;
    }

    memset(contexto->bloco + contexto->bytes_no_bloco, 0,
           (SHA256_TAM_BLOCO - 8) - contexto->bytes_no_bloco);
    escrever_tamanho_em_bits(contexto->bloco, contexto->total_bits);
    comprimir_bloco(contexto->estado, contexto->bloco);

    escrever_resumo(contexto->estado, resumo);
}

void sha256_calcular(const uint8_t *dados, size_t tamanho, uint8_t resumo[SHA256_TAM_RESUMO])
{
    Sha256Contexto contexto;
    sha256_inicializar(&contexto);
    sha256_atualizar(&contexto, dados, tamanho);
    sha256_finalizar(&contexto, resumo);
}

void sha256_mensagem_curta(const uint8_t *dados, size_t tamanho, uint8_t resumo[SHA256_TAM_RESUMO])
{
    uint8_t  bloco[SHA256_TAM_BLOCO];
    uint32_t estado[8];

    memcpy(estado, H_INICIAL, sizeof(H_INICIAL));

    memcpy(bloco, dados, tamanho);
    bloco[tamanho] = 0x80;
    memset(bloco + tamanho + 1, 0, SHA256_MAX_CURTA - tamanho);

    escrever_tamanho_em_bits(bloco, (uint64_t)tamanho * 8u);

    comprimir_bloco(estado, bloco);
    escrever_resumo(estado, resumo);
}
