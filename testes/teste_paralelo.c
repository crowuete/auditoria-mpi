/*
 * teste_paralelo.c
 * Testes automatizados da busca pthreads e comparacao com a versao sequencial.
 *
 * Grupo: Caetano Vendrame Mantovani (RA 135846)
 *        Lucas de Oliveira Fratus (RA 134698)
 *        Victor Gabriel Leite da Costa (RA 133070)
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/busca_par.h"
#include "../src/busca_seq.h"
#include "../src/espaco_busca.h"
#include "../src/sha256.h"

static unsigned int testes_feitos = 0;  /* numero total de cenarios executados */
static unsigned int testes_falhos = 0;  /* numero de resultados divergentes */

/*
 * Executa a mesma entrada nas duas implementacoes e confere o resultado.
 * Para senha ausente, verifica que todas as candidatas foram testadas uma vez.
 * Para senha presente, compara a primeira candidata encontrada (senha e indice).
 */
static void testar_cenario(const char *alfabeto_texto, int comprimento,
                          const char *senha_alvo, int numero_threads)
{
    Alfabeto alfabeto;                 /* alfabeto validado para a entrada */
    uint64_t tamanho_espaco;          /* quantidade total de senhas */
    uint8_t hash_alvo[SHA256_TAM_RESUMO]; /* SHA-256 da senha alvo */
    ResultadoBusca sequencial;        /* resultado de referencia */
    ResultadoBusca paralelo;          /* resultado obtido pelas threads */
    int correto;                      /* indicador da consistencia */

    if (alfabeto_definir(&alfabeto, alfabeto_texto) != 0 ||
        calcular_tamanho_espaco(alfabeto.tamanho, comprimento, &tamanho_espaco) != 0) {
        fprintf(stderr, "Falha ao preparar teste.\n");
        exit(EXIT_FAILURE);
    }
    sha256_mensagem_curta((const uint8_t *)senha_alvo, strlen(senha_alvo), hash_alvo);
    buscar_faixa_sequencial(hash_alvo, &alfabeto, comprimento,
                            0, tamanho_espaco, &sequencial);
    if (buscar_paralelamente(hash_alvo, &alfabeto, comprimento, tamanho_espaco,
                              numero_threads, &paralelo, NULL) != 0) {
        fprintf(stderr, "Falha na execucao paralela.\n");
        exit(EXIT_FAILURE);
    }

    correto = (sequencial.encontrada == paralelo.encontrada) &&
              (paralelo.tentativas <= tamanho_espaco);
    if (sequencial.encontrada) {
        correto = correto && sequencial.indice == paralelo.indice &&
                  strcmp(sequencial.senha, paralelo.senha) == 0;
    } else {
        correto = correto && paralelo.tentativas == tamanho_espaco &&
                  sequencial.tentativas == tamanho_espaco;
    }
    testes_feitos++;
    if (!correto) {
        testes_falhos++;
        printf("FALHOU: A=%s, n=%d, alvo=%s, threads=%d: "
               "seq achou=%d indice=%" PRIu64 " / par achou=%d indice=%" PRIu64
               " tentativas=%" PRIu64 "\n", alfabeto_texto, comprimento, senha_alvo,
               numero_threads, sequencial.encontrada, sequencial.indice,
               paralelo.encontrada, paralelo.indice, paralelo.tentativas);
    }
}

/*
 * Reexecuta casos conhecidos com diferentes quantidades de threads,
 * inclusive mais threads que candidatas (faixas vazias) e restos na divisao.
 */
int main(void)
{
    const int contagens_threads[] = {1, 2, 3, 4, 5, 8, 16, 32}; /* distribuicoes testadas */
    size_t indice_contagem;      /* indice da configuracao de threads */
    int repeticao;               /* repeticoes para detectar problemas de concorrencia */

    for (indice_contagem = 0;
         indice_contagem < sizeof(contagens_threads) / sizeof(contagens_threads[0]);
         indice_contagem++) {
        int threads = contagens_threads[indice_contagem]; /* contagem do teste atual */
        testar_cenario("ab", 1, "a", threads);           /* primeira candidata */
        testar_cenario("ab", 1, "b", threads);           /* ultima candidata */
        testar_cenario("ab", 1, "X", threads);           /* todas as candidatas */
        testar_cenario("abc", 3, "baa", threads);        /* inicio de uma faixa */
        testar_cenario("abc", 3, "bca", threads);        /* candidato intermediario */
        testar_cenario("abc", 3, "ccc", threads);        /* ultima candidata */
        testar_cenario("abc", 3, "XXX", threads);        /* busca exaustiva */
        testar_cenario("abcd", 5, "abacd", threads);     /* varias faixas */
    }
    for (repeticao = 0; repeticao < 30; repeticao++) {
        testar_cenario("abcdef", 4, "feed", 7);
        testar_cenario("abcdef", 4, "ffff", 7);
        testar_cenario("abcdef", 4, "XXXX", 7);
    }

    printf("Teste pthreads: %u cenarios, %u falha(s)\n", testes_feitos, testes_falhos);
    return testes_falhos == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
