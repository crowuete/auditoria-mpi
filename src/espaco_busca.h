#ifndef ESPACO_BUSCA_H
#define ESPACO_BUSCA_H

#include <stdint.h>

#define COMPRIMENTO_MAX 16
#define ALFABETO_MAX    255

typedef struct {
    char caracteres[ALFABETO_MAX + 1];
    int  tamanho;
} Alfabeto;

int alfabeto_definir(Alfabeto *alfabeto, const char *especificacao);

int calcular_tamanho_espaco(int tamanho_alfabeto, int comprimento, uint64_t *tamanho_espaco);

void indice_para_senha(uint64_t indice, const Alfabeto *alfabeto, int comprimento, char *senha);

uint64_t senha_para_indice(const char *senha, const Alfabeto *alfabeto, int comprimento);

#endif
