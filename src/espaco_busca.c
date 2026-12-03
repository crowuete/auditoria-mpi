#include "espaco_busca.h"
#include <stdio.h>
#include <string.h>

static const char ALFABETO_MIN[]    = "abcdefghijklmnopqrstuvwxyz";
static const char ALFABETO_MINDIG[] = "abcdefghijklmnopqrstuvwxyz0123456789";
static const char ALFABETO_ALNUM[]  = "abcdefghijklmnopqrstuvwxyz"
                                      "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                      "0123456789";

int alfabeto_definir(Alfabeto *alfabeto, const char *especificacao)
{
    const char *caracteres_escolhidos;
    unsigned char ja_apareceu[256];
    size_t quantidade;
    size_t i;

    if (strcmp(especificacao, "min") == 0) {
        caracteres_escolhidos = ALFABETO_MIN;
    } else if (strcmp(especificacao, "mindig") == 0) {
        caracteres_escolhidos = ALFABETO_MINDIG;
    } else if (strcmp(especificacao, "alnum") == 0) {
        caracteres_escolhidos = ALFABETO_ALNUM;
    } else {
        caracteres_escolhidos = especificacao;
    }

    quantidade = strlen(caracteres_escolhidos);
    if (quantidade == 0) {
        fprintf(stderr, "Erro: alfabeto vazio.\n");
        return -1;
    }
    if (quantidade > ALFABETO_MAX) {
        fprintf(stderr, "Erro: alfabeto com %zu caracteres (máximo %d).\n",
                quantidade, ALFABETO_MAX);
        return -1;
    }

    memset(ja_apareceu, 0, sizeof(ja_apareceu));
    for (i = 0; i < quantidade; i++) {
        unsigned char caractere = (unsigned char)caracteres_escolhidos[i];
        if (ja_apareceu[caractere]) {
            fprintf(stderr, "Erro: caractere '%c' repetido no alfabeto.\n", caractere);
            return -1;
        }
        ja_apareceu[caractere] = 1;
    }

    memcpy(alfabeto->caracteres, caracteres_escolhidos, quantidade + 1);
    alfabeto->tamanho = (int)quantidade;
    return 0;
}

int calcular_tamanho_espaco(int tamanho_alfabeto, int comprimento, uint64_t *tamanho_espaco)
{
    uint64_t produto = 1;
    int i;

    for (i = 0; i < comprimento; i++) {

        if (produto > UINT64_MAX / (uint64_t)tamanho_alfabeto) {
            return -1;
        }
        produto *= (uint64_t)tamanho_alfabeto;
    }
    *tamanho_espaco = produto;
    return 0;
}

void indice_para_senha(uint64_t indice, const Alfabeto *alfabeto, int comprimento, char *senha)
{
    const uint64_t base = (uint64_t)alfabeto->tamanho;
    int posicao;

    for (posicao = comprimento - 1; posicao >= 0; posicao--) {
        senha[posicao] = alfabeto->caracteres[indice % base];
        indice /= base;
    }
    senha[comprimento] = '\0';
}

uint64_t senha_para_indice(const char *senha, const Alfabeto *alfabeto, int comprimento)
{
    const uint64_t base = (uint64_t)alfabeto->tamanho;
    uint64_t indice = 0;
    int posicao;

    for (posicao = 0; posicao < comprimento; posicao++) {
        const char *encontrado = strchr(alfabeto->caracteres, senha[posicao]);
        if (encontrado == NULL || senha[posicao] == '\0') {
            return UINT64_MAX;
        }
        indice = indice * base + (uint64_t)(encontrado - alfabeto->caracteres);
    }
    return indice;
}
