#include "busca_seq.h"
#include <string.h>

void buscar_faixa_sequencial(const uint8_t hash_alvo[SHA256_TAM_RESUMO],
                             const Alfabeto *alfabeto, int comprimento,
                             uint64_t inicio, uint64_t fim,
                             ResultadoBusca *resultado)
{
    char     senha_candidata[COMPRIMENTO_MAX + 1];
    uint8_t  hash_candidata[SHA256_TAM_RESUMO];
    uint64_t tentativas_realizadas = 0;
    uint64_t indice;

    resultado->encontrada = 0;
    resultado->senha[0] = '\0';
    resultado->indice = 0;

    for (indice = inicio; indice < fim; indice++) {
        indice_para_senha(indice, alfabeto, comprimento, senha_candidata);
        sha256_mensagem_curta((const uint8_t *)senha_candidata, (size_t)comprimento, hash_candidata);
        tentativas_realizadas++;

        if (memcmp(hash_candidata, hash_alvo, SHA256_TAM_RESUMO) == 0) {
            resultado->encontrada = 1;
            memcpy(resultado->senha, senha_candidata, (size_t)comprimento + 1);
            resultado->indice = indice;
            break;
        }
    }

    resultado->tentativas = tentativas_realizadas;
}
