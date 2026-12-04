/*  
    Caetano Vendrame Mantovani (RA 135846)
    Lucas de Oliveira Fratus (RA 134698)
    Victor Gabriel Leite da Costa (RA 133070)
*/

#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "busca_seq.h"
#include "entrada.h"
#include "espaco_busca.h"
#include "sha256.h"
#include "tempo.h"

typedef struct {
    const char *caminho_entrada;
    const char *usuario;
    const char *especificacao_alfabeto;
    int         comprimento;
    int         saida_csv;
} Parametros;

static void imprimir_uso(const char *nome_programa)
{
    fprintf(stderr,
            "Uso: %s -e <arquivo> -n <comprimento> [-a <alfabeto>] [-u <usuario>] [-c]\n"
            "  -e  arquivo de credenciais (usuario:hash_sha256_hex)\n"
            "  -n  comprimento das senhas candidatas (1 a %d)\n"
            "  -a  alfabeto: min (a-z), mindig (a-z0-9), alnum (a-zA-Z0-9)\n"
            "      ou lista literal de caracteres (padrão: min)\n"
            "  -u  usuário a auditar (padrão: primeira credencial do arquivo)\n"
            "  -c  saída em uma linha CSV, para os scripts de medição\n",
            nome_programa, COMPRIMENTO_MAX);
}

static int ler_parametros(int argc, char *argv[], Parametros *parametros)
{
    int opcao;

    parametros->caminho_entrada = NULL;
    parametros->usuario = NULL;
    parametros->especificacao_alfabeto = "min";
    parametros->comprimento = 0;
    parametros->saida_csv = 0;

    while ((opcao = getopt(argc, argv, "e:n:a:u:ch")) != -1) {
        switch (opcao) {
        case 'e': parametros->caminho_entrada = optarg; break;
        case 'n': parametros->comprimento = atoi(optarg); break;
        case 'a': parametros->especificacao_alfabeto = optarg; break;
        case 'u': parametros->usuario = optarg; break;
        case 'c': parametros->saida_csv = 1; break;
        default:
            imprimir_uso(argv[0]);
            return -1;
        }
    }

    if (parametros->caminho_entrada == NULL) {
        fprintf(stderr, "Erro: informe o arquivo de entrada com -e.\n");
        imprimir_uso(argv[0]);
        return -1;
    }
    if (parametros->comprimento < 1 || parametros->comprimento > COMPRIMENTO_MAX) {
        fprintf(stderr, "Erro: comprimento (-n) deve estar entre 1 e %d.\n", COMPRIMENTO_MAX);
        imprimir_uso(argv[0]);
        return -1;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    Parametros     parametros;
    Credencial     credencial;
    Alfabeto       alfabeto;
    uint64_t       tamanho_espaco;
    ResultadoBusca resultado;
    char           hash_alvo_hex[2 * SHA256_TAM_RESUMO + 1];
    double         instante_inicio, instante_fim, tempo_busca;

    if (ler_parametros(argc, argv, &parametros) != 0) {
        return EXIT_FAILURE;
    }
    if (carregar_credencial(parametros.caminho_entrada, parametros.usuario, &credencial) != 0) {
        return EXIT_FAILURE;
    }
    if (alfabeto_definir(&alfabeto, parametros.especificacao_alfabeto) != 0) {
        return EXIT_FAILURE;
    }
    if (calcular_tamanho_espaco(alfabeto.tamanho, parametros.comprimento, &tamanho_espaco) != 0) {
        fprintf(stderr, "Erro: %d^%d não cabe em 64 bits. Reduza o alfabeto ou o comprimento.\n",
                alfabeto.tamanho, parametros.comprimento);
        return EXIT_FAILURE;
    }
    bytes_para_hex(credencial.hash_alvo, SHA256_TAM_RESUMO, hash_alvo_hex);

    if (!parametros.saida_csv) {
        printf("=== Auditoria de senhas por força bruta (versão sequencial) ===\n");
        printf("Arquivo de entrada : %s\n", parametros.caminho_entrada);
        printf("Usuário auditado   : %s\n", credencial.usuario);
        printf("Hash alvo          : %s\n", hash_alvo_hex);
        printf("Alfabeto           : %s (%d caracteres)\n", alfabeto.caracteres, alfabeto.tamanho);
        printf("Comprimento        : %d\n", parametros.comprimento);
        printf("Espaço de busca    : %" PRIu64 " candidatas\n\n", tamanho_espaco);
        fflush(stdout);
    }

    instante_inicio = tempo_atual_segundos();
    buscar_faixa_sequencial(credencial.hash_alvo, &alfabeto, parametros.comprimento,
                            0, tamanho_espaco, &resultado);
    instante_fim = tempo_atual_segundos();
    tempo_busca = instante_fim - instante_inicio;

    if (parametros.saida_csv) {

        printf("seq,%s,%d,%d,1,%" PRIu64 ",%" PRIu64 ",%d,%" PRIu64 ",%.6f\n",
               credencial.usuario, alfabeto.tamanho, parametros.comprimento,
               tamanho_espaco, resultado.tentativas, resultado.encontrada,
               resultado.indice, tempo_busca);
        return EXIT_SUCCESS;
    }

    if (resultado.encontrada) {
        printf("Resultado          : SENHA ENCONTRADA\n");
        printf("Senha              : %s\n", resultado.senha);
        printf("Índice             : %" PRIu64 "\n", resultado.indice);
    } else {
        printf("Resultado          : senha não está no espaço de busca\n");
    }
    printf("Tentativas         : %" PRIu64 "\n", resultado.tentativas);
    printf("Tempo de busca     : %.6f s\n", tempo_busca);
    if (tempo_busca > 0.0) {
        printf("Taxa               : %.2f milhões de hashes/s\n",
               (double)resultado.tentativas / tempo_busca / 1e6);
    }
    return EXIT_SUCCESS;
}
