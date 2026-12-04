/*
 * teste_mpi.c
 * Testes automatizados da busca com MPI e comparação com a versão sequencial.
 *
 * Trabalho de Programação Paralela - UEM / DIN
 * Grupo: Caetano Vendrame Mantovani (RA 135846)
 *        Lucas de Oliveira Fratus     (RA 134698)
 *        Victor Gabriel Leite da Costa (RA 133070)
 *
 * Execução (o número de processos vem do mpirun):
 *   mpirun --oversubscribe -np 4 ./bin/teste_mpi
 *
 * Todos os processos executam os mesmos cenários, na mesma ordem, porque a
 * busca é coletiva. Só o processo 0 compara os resultados e imprime.
 * Este arquivo é compilado com CANDIDATAS_POR_RODADA pequeno, para que mesmo
 * os espaços pequenos exijam várias rodadas e a parada antecipada seja testada.
 */
#include <inttypes.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/busca_mpi.h"
#include "../src/busca_seq.h"
#include "../src/espaco_busca.h"
#include "../src/sha256.h"

static unsigned int testes_feitos = 0;  /* número de cenários executados (contado no processo 0) */
static unsigned int testes_falhos = 0;  /* número de resultados divergentes (contado no processo 0) */

/*
 * Executa a mesma entrada nas duas implementações e confere o resultado.
 * Para senha ausente, verifica que todas as candidatas foram testadas uma vez.
 * Para senha presente, compara a primeira candidata encontrada (senha e índice).
 * Chamada por todos os processos; só o processo 0 faz a comparação.
 */
static void testar_cenario(int identificador_processo, int total_processos,
                           const char *alfabeto_texto, int comprimento,
                           const char *senha_alvo)
{
    ConfiguracaoBusca configuracao;  /* dados da busca, replicados em todos os processos */
    ResultadoBusca sequencial;       /* resultado de referência (só no processo 0) */
    ResultadoBusca paralelo;         /* resultado obtido pelos processos (só no processo 0) */
    int correto;                     /* indicador da consistência */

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

/*
 * Testa o cálculo das faixas: devem ser contíguas, disjuntas, cobrir
 * [0, tamanho) e diferir em no máximo uma candidata. Só o processo 0 chama,
 * pois não envolve mensagens.
 */
static void testar_faixas(int total_processos)
{
    const uint64_t tamanhos[] = {1, 2, 7, 14, 100, 456976}; /* tamanhos de espaço testados */
    size_t indice_tamanho;       /* percorre 'tamanhos' */
    int processo;                /* percorre os processos */
    uint64_t esperado;           /* início que a próxima faixa deve ter */
    uint64_t inicio, fim;        /* faixa do processo atual */
    uint64_t menor, maior;       /* menor e maior tamanho de faixa vistos */
    int correto;                 /* 1 enquanto todas as faixas estiverem corretas */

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

/*
 * Reexecuta casos conhecidos, inclusive mais processos que candidatas
 * (faixas vazias) e restos na divisão do espaço.
 */
int main(int argc, char *argv[])
{
    int identificador_processo;  /* rank deste processo */
    int total_processos;         /* quantidade de processos criados pelo mpirun */
    int repeticao;               /* repetições para detectar problemas de ordem das mensagens */

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &identificador_processo);
    MPI_Comm_size(MPI_COMM_WORLD, &total_processos);

    if (identificador_processo == 0) {
        testar_faixas(total_processos);
    }

    testar_cenario(identificador_processo, total_processos, "ab", 1, "a");       /* primeira candidata */
    testar_cenario(identificador_processo, total_processos, "ab", 1, "b");       /* última candidata */
    testar_cenario(identificador_processo, total_processos, "ab", 1, "X");       /* todas as candidatas */
    testar_cenario(identificador_processo, total_processos, "abc", 3, "baa");    /* início de uma faixa */
    testar_cenario(identificador_processo, total_processos, "abc", 3, "bca");    /* candidata intermediária */
    testar_cenario(identificador_processo, total_processos, "abc", 3, "ccc");    /* última candidata */
    testar_cenario(identificador_processo, total_processos, "abc", 3, "XXX");    /* busca exaustiva */
    testar_cenario(identificador_processo, total_processos, "abcd", 5, "abacd"); /* várias faixas */
    testar_cenario(identificador_processo, total_processos, "abcd", 5, "dddda"); /* fora do alfabeto */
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
