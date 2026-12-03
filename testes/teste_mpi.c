#include <inttypes.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/busca_mpi.h"
#include "../src/busca_seq.h"
#include "../src/espaco_busca.h"
#include "../src/sha256.h"

static unsigned int testes_feitos = 0;
static unsigned int testes_falhos = 0;

static void testar_cenario(int identificador_processo, int total_processos,
                           const char *alfabeto_texto, int comprimento,
                           const char *senha_alvo)
{
    ConfiguracaoBusca configuracao;
    ResultadoBusca sequencial;
    ResultadoBusca paralelo;
    int correto;

    memset(&configuracao, 0, sizeof(configuracao));
    memset(&paralelo, 0, sizeof(paralelo));
    if (identificador_processo == 0) {
        if (alfabeto_definir(&configuracao.alfabeto, alfabeto_texto) != 0 ||
            calcular_tamanho_espaco(configuracao.alfabeto.tamanho, comprimento,
                                    &configuracao.tamanho_espaco) != 0) {
            fprintf(stderr, "Falha ao preparar teste.\n");
            exit(EXIT_FAILURE);
        }
        configuracao.comprimento = comprimento;
        configuracao.valida = 1;
        sha256_mensagem_curta((const uint8_t *)senha_alvo, strlen(senha_alvo), configuracao.hash_alvo);
    }
    if (distribuir_configuracao(identificador_processo, total_processos, &configuracao) != 0 ||
        buscar_com_mpi(identificador_processo, total_processos, &configuracao, &paralelo, NULL) != 0) {
        fprintf(stderr, "Falha na execução com MPI.\n");
        exit(EXIT_FAILURE);
    }
    if (identificador_processo != 0) {
        return;
    }

    buscar_faixa_sequencial(configuracao.hash_alvo, &configuracao.alfabeto, comprimento,
                            0, configuracao.tamanho_espaco, &sequencial);
    correto = (sequencial.encontrada == paralelo.encontrada) &&
              (paralelo.tentativas <= configuracao.tamanho_espaco);
    if (sequencial.encontrada) {
        correto = correto && sequencial.indice == paralelo.indice &&
                  strcmp(sequencial.senha, paralelo.senha) == 0;
    } else {
        correto = correto && paralelo.tentativas == configuracao.tamanho_espaco &&
                  sequencial.tentativas == configuracao.tamanho_espaco;
    }
    testes_feitos++;
    if (!correto) {
        testes_falhos++;
        printf("FALHOU: A=%s, n=%d, alvo=%s, processos=%d: "
               "seq achou=%d indice=%" PRIu64 " / mpi achou=%d indice=%" PRIu64
               " tentativas=%" PRIu64 "\n", alfabeto_texto, comprimento, senha_alvo,
               total_processos, sequencial.encontrada, sequencial.indice,
               paralelo.encontrada, paralelo.indice, paralelo.tentativas);
    }
}

static void testar_faixas(int total_processos)
{
    const uint64_t tamanhos[] = {1, 2, 7, 14, 100, 456976};
    size_t indice_tamanho;
    int processo;
    uint64_t esperado;
    uint64_t inicio, fim;
    uint64_t menor, maior;
    int correto;

    for (indice_tamanho = 0; indice_tamanho < sizeof(tamanhos) / sizeof(tamanhos[0]); indice_tamanho++) {
        esperado = 0;
        correto = 1;
        menor = UINT64_MAX;
        maior = 0;
        for (processo = 0; processo < total_processos; processo++) {
            calcular_faixa_processo(processo, total_processos, tamanhos[indice_tamanho], &inicio, &fim);
            correto = correto && inicio == esperado && fim >= inicio;
            if (fim - inicio < menor) menor = fim - inicio;
            if (fim - inicio > maior) maior = fim - inicio;
            esperado = fim;
        }
        correto = correto && esperado == tamanhos[indice_tamanho] && maior - menor <= 1;
        testes_feitos++;
        if (!correto) {
            testes_falhos++;
            printf("FALHOU: faixas com tamanho=%" PRIu64 ", processos=%d\n",
                   tamanhos[indice_tamanho], total_processos);
        }
    }
}

int main(int argc, char *argv[])
{
    int identificador_processo;
    int total_processos;
    int repeticao;

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &identificador_processo);
    MPI_Comm_size(MPI_COMM_WORLD, &total_processos);

    if (identificador_processo == 0) {
        testar_faixas(total_processos);
    }

    testar_cenario(identificador_processo, total_processos, "ab", 1, "a");
    testar_cenario(identificador_processo, total_processos, "ab", 1, "b");
    testar_cenario(identificador_processo, total_processos, "ab", 1, "X");
    testar_cenario(identificador_processo, total_processos, "abc", 3, "baa");
    testar_cenario(identificador_processo, total_processos, "abc", 3, "bca");
    testar_cenario(identificador_processo, total_processos, "abc", 3, "ccc");
    testar_cenario(identificador_processo, total_processos, "abc", 3, "XXX");
    testar_cenario(identificador_processo, total_processos, "abcd", 5, "abacd");
    testar_cenario(identificador_processo, total_processos, "abcd", 5, "dddda");
    for (repeticao = 0; repeticao < 20; repeticao++) {
        testar_cenario(identificador_processo, total_processos, "abcdef", 4, "feed");
        testar_cenario(identificador_processo, total_processos, "abcdef", 4, "ffff");
        testar_cenario(identificador_processo, total_processos, "abcdef", 4, "XXXX");
        testar_cenario(identificador_processo, total_processos, "abcdefgh", 5, "hhhhh");
        testar_cenario(identificador_processo, total_processos, "abcdefgh", 5, "cafeh");
    }

    if (identificador_processo == 0) {
        printf("Teste MPI (%d processos): %u cenários, %u falha(s)\n",
               total_processos, testes_feitos, testes_falhos);
    }
    MPI_Finalize();
    return (identificador_processo == 0 && testes_falhos != 0) ? EXIT_FAILURE : EXIT_SUCCESS;
}
