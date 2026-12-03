#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "busca_mpi.h"
#include "busca_seq.h"
#include "entrada.h"
#include "espaco_busca.h"
#include "sha256.h"

typedef struct {
    const char *caminho_entrada;
    const char *usuario;
    const char *especificacao_alfabeto;
    int comprimento;
    int verificar_resultado;
    int saida_csv;
} ParametrosMpi;

static void imprimir_uso(const char *nome_programa)
{
    fprintf(stderr,
            "Uso: mpirun -np <processos> %s -e <arquivo> -n <comprimento> "
            "[-a <alfabeto>] [-u <usuario>] [-v] [-c]\n"
            "  -e  arquivo de credenciais (usuario:hash_sha256_hex)\n"
            "  -n  comprimento das candidatas (1 a %d)\n"
            "  -a  alfabeto: min, mindig, alnum ou caracteres literais (padrão: min)\n"
            "  -u  usuário a auditar (padrão: primeira credencial)\n"
            "  -v  verificar o resultado com a versão sequencial (opcional)\n"
            "  -c  imprimir uma linha CSV, para experimentos\n"
            "O número de processos é definido por -np do mpirun.\n",
            nome_programa, COMPRIMENTO_MAX);
}

static int converter_inteiro(const char *texto, int minimo, int maximo, int *valor)
{
    char *fim_conversao;
    long valor_lido;

    errno = 0;
    valor_lido = strtol(texto, &fim_conversao, 10);
    if (errno != 0 || texto == fim_conversao || *fim_conversao != '\0' ||
        valor_lido < minimo || valor_lido > maximo) {
        return -1;
    }
    *valor = (int)valor_lido;
    return 0;
}

static int ler_parametros(int argc, char *argv[], ParametrosMpi *parametros)
{
    int opcao;

    parametros->caminho_entrada = NULL;
    parametros->usuario = NULL;
    parametros->especificacao_alfabeto = "min";
    parametros->comprimento = 0;
    parametros->verificar_resultado = 0;
    parametros->saida_csv = 0;

    while ((opcao = getopt(argc, argv, "e:n:a:u:vch")) != -1) {
        switch (opcao) {
        case 'e': parametros->caminho_entrada = optarg; break;
        case 'n':
            if (converter_inteiro(optarg, 1, COMPRIMENTO_MAX, &parametros->comprimento) != 0) {
                fprintf(stderr, "Erro: -n precisa ser inteiro entre 1 e %d.\n", COMPRIMENTO_MAX);
                return -1;
            }
            break;
        case 'a': parametros->especificacao_alfabeto = optarg; break;
        case 'u': parametros->usuario = optarg; break;
        case 'v': parametros->verificar_resultado = 1; break;
        case 'c': parametros->saida_csv = 1; break;
        default:
            imprimir_uso(argv[0]);
            return -1;
        }
    }
    if (parametros->caminho_entrada == NULL || parametros->comprimento == 0 ||
        optind != argc) {
        fprintf(stderr, "Erro: informe -e, -n e nenhuma opção desconhecida.\n");
        imprimir_uso(argv[0]);
        return -1;
    }
    return 0;
}

static void preparar_configuracao(int argc, char *argv[],
                                  ParametrosMpi *parametros,
                                  Credencial *credencial,
                                  ConfiguracaoBusca *configuracao)
{
    configuracao->valida = 0;
    configuracao->comprimento = 0;
    configuracao->tamanho_espaco = 0;

    if (ler_parametros(argc, argv, parametros) != 0 ||
        carregar_credencial(parametros->caminho_entrada, parametros->usuario, credencial) != 0 ||
        alfabeto_definir(&configuracao->alfabeto, parametros->especificacao_alfabeto) != 0) {
        return;
    }
    if (calcular_tamanho_espaco(configuracao->alfabeto.tamanho, parametros->comprimento,
                               &configuracao->tamanho_espaco) != 0) {
        fprintf(stderr, "Erro: o espaço de busca não cabe em uint64_t.\n");
        return;
    }
    configuracao->comprimento = parametros->comprimento;
    memcpy(configuracao->hash_alvo, credencial->hash_alvo, SHA256_TAM_RESUMO);
    configuracao->valida = 1;
}

static int verificar_corretude(const ConfiguracaoBusca *configuracao,
                               const ResultadoBusca *resultado_paralelo)
{
    ResultadoBusca resultado_sequencial;
    int resultados_iguais;

    buscar_faixa_sequencial(configuracao->hash_alvo, &configuracao->alfabeto,
                            configuracao->comprimento, 0, configuracao->tamanho_espaco,
                            &resultado_sequencial);
    resultados_iguais = resultado_paralelo->encontrada == resultado_sequencial.encontrada;
    if (resultado_sequencial.encontrada) {
        resultados_iguais = resultados_iguais &&
            resultado_paralelo->indice == resultado_sequencial.indice &&
            strcmp(resultado_paralelo->senha, resultado_sequencial.senha) == 0;
    } else {
        resultados_iguais = resultados_iguais &&
            resultado_sequencial.tentativas == configuracao->tamanho_espaco &&
            resultado_paralelo->tentativas == configuracao->tamanho_espaco;
    }

    if (resultados_iguais) {
        fprintf(stderr, "[VERIFICAÇÃO] OK: resultados MPI e sequencial coincidem.\n");
    } else {
        fprintf(stderr,
                "[VERIFICAÇÃO] FALHOU: seq {achou=%d, indice=%" PRIu64 ", senha=%s, tentativas=%" PRIu64 "} "
                "mpi {achou=%d, indice=%" PRIu64 ", senha=%s, tentativas=%" PRIu64 "}\n",
                resultado_sequencial.encontrada, resultado_sequencial.indice,
                resultado_sequencial.senha, resultado_sequencial.tentativas,
                resultado_paralelo->encontrada, resultado_paralelo->indice,
                resultado_paralelo->senha, resultado_paralelo->tentativas);
    }
    return resultados_iguais ? 0 : -1;
}

static void imprimir_cabecalho(const ParametrosMpi *parametros,
                               const Credencial *credencial,
                               const ConfiguracaoBusca *configuracao,
                               int total_processos)
{
    char hash_alvo_hex[2 * SHA256_TAM_RESUMO + 1];

    bytes_para_hex(configuracao->hash_alvo, SHA256_TAM_RESUMO, hash_alvo_hex);
    printf("=== Auditoria de senhas por força bruta (versão MPI) ===\n");
    printf("Arquivo de entrada : %s\n", parametros->caminho_entrada);
    printf("Usuário auditado   : %s\n", credencial->usuario);
    printf("Hash alvo          : %s\n", hash_alvo_hex);
    printf("Alfabeto           : %s (%d caracteres)\n",
           configuracao->alfabeto.caracteres, configuracao->alfabeto.tamanho);
    printf("Comprimento        : %d\n", configuracao->comprimento);
    printf("Processos          : %d\n", total_processos);
    printf("Espaço de busca    : %" PRIu64 " candidatas\n\n", configuracao->tamanho_espaco);
    fflush(stdout);
}

int main(int argc, char *argv[])
{
    int identificador_processo;
    int total_processos;
    ParametrosMpi parametros;
    Credencial credencial;
    ConfiguracaoBusca configuracao;
    ResultadoBusca resultado_paralelo;
    double tempo_busca = 0.0;
    int verificacao_ok = 1;
    int configuracao_valida;
    int codigo_saida = EXIT_SUCCESS;

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &identificador_processo);
    MPI_Comm_size(MPI_COMM_WORLD, &total_processos);

    memset(&parametros, 0, sizeof(parametros));
    memset(&credencial, 0, sizeof(credencial));
    memset(&resultado_paralelo, 0, sizeof(resultado_paralelo));
    memset(&configuracao, 0, sizeof(configuracao));
    if (identificador_processo == 0) {
        preparar_configuracao(argc, argv, &parametros, &credencial, &configuracao);
    }

    configuracao_valida = distribuir_configuracao(identificador_processo, total_processos,
                                                  &configuracao);
    if (configuracao_valida != 0) {
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    if (identificador_processo == 0 && !parametros.saida_csv) {
        imprimir_cabecalho(&parametros, &credencial, &configuracao, total_processos);
    }

    if (buscar_com_mpi(identificador_processo, total_processos, &configuracao,
                       &resultado_paralelo, &tempo_busca) != 0) {
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    if (identificador_processo == 0) {
        if (parametros.verificar_resultado) {
            verificacao_ok = verificar_corretude(&configuracao, &resultado_paralelo) == 0;
        }

        if (parametros.saida_csv) {

            printf("mpi,%s,%d,%d,%d,%" PRIu64 ",%" PRIu64 ",%d,%" PRIu64 ",%.6f\n",
                   credencial.usuario, configuracao.alfabeto.tamanho, configuracao.comprimento,
                   total_processos, configuracao.tamanho_espaco,
                   resultado_paralelo.tentativas, resultado_paralelo.encontrada,
                   resultado_paralelo.indice, tempo_busca);
        } else {
            if (resultado_paralelo.encontrada) {
                printf("Resultado          : SENHA ENCONTRADA\n");
                printf("Senha              : %s\n", resultado_paralelo.senha);
                printf("Índice             : %" PRIu64 "\n", resultado_paralelo.indice);
            } else {
                printf("Resultado          : senha não está no espaço de busca\n");
            }
            printf("Tentativas         : %" PRIu64 "\n", resultado_paralelo.tentativas);
            printf("Tempo de busca     : %.6f s\n", tempo_busca);
            if (tempo_busca > 0.0) {
                printf("Taxa               : %.2f milhões de hashes/s\n",
                       (double)resultado_paralelo.tentativas / tempo_busca / 1e6);
            }
            if (parametros.verificar_resultado) {
                printf("Verificação        : %s\n", verificacao_ok ? "OK" : "FALHOU");
            }
        }
        fflush(stdout);
        codigo_saida = verificacao_ok ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    MPI_Finalize();
    return codigo_saida;
}
