#include "busca_mpi.h"
#include <mpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tempo.h"

#define TAG_CONFIGURACAO 1
#define TAG_RELATORIO    2
#define TAG_DECISAO      3
#define TAG_TENTATIVAS   4

#define PALAVRAS_POR_UINT64 2

typedef struct {
    uint64_t inicio;
    uint64_t fim;
    uint64_t proximo_indice;
    uint64_t menor_indice_local;
    uint64_t tentativas;
} EstadoProcesso;

static void empacotar_uint64(uint64_t valor, unsigned int destino[PALAVRAS_POR_UINT64])
{
    destino[0] = (unsigned int)(valor >> 32);
    destino[1] = (unsigned int)(valor & 0xFFFFFFFFu);
}

static uint64_t desempacotar_uint64(const unsigned int origem[PALAVRAS_POR_UINT64])
{
    return ((uint64_t)origem[0] << 32) | (uint64_t)origem[1];
}

void calcular_faixa_processo(int identificador_processo, int total_processos,
                             uint64_t tamanho_espaco,
                             uint64_t *inicio, uint64_t *fim)
{
    uint64_t tamanho_base = tamanho_espaco / (uint64_t)total_processos;
    uint64_t resto_divisao = tamanho_espaco % (uint64_t)total_processos;
    uint64_t id = (uint64_t)identificador_processo;

    if (id < resto_divisao) {

        *inicio = id * (tamanho_base + 1u);
        *fim = *inicio + tamanho_base + 1u;
    } else {

        *inicio = resto_divisao * (tamanho_base + 1u) + (id - resto_divisao) * tamanho_base;
        *fim = *inicio + tamanho_base;
    }
}

int distribuir_configuracao(int identificador_processo, int total_processos,
                            ConfiguracaoBusca *configuracao)
{
    MPI_Status status_recebimento;
    int cabecalho[3];
    unsigned int espaco_empacotado[PALAVRAS_POR_UINT64];
    int processo_destino;

    if (identificador_processo == 0) {
        cabecalho[0] = configuracao->valida;
        cabecalho[1] = configuracao->comprimento;
        cabecalho[2] = configuracao->alfabeto.tamanho;
        empacotar_uint64(configuracao->tamanho_espaco, espaco_empacotado);

        for (processo_destino = 1; processo_destino < total_processos; processo_destino++) {
            MPI_Send(cabecalho, 3, MPI_INT, processo_destino, TAG_CONFIGURACAO, MPI_COMM_WORLD);
            if (configuracao->valida) {

                MPI_Send(configuracao->alfabeto.caracteres, configuracao->alfabeto.tamanho + 1,
                         MPI_CHAR, processo_destino, TAG_CONFIGURACAO, MPI_COMM_WORLD);
                MPI_Send(configuracao->hash_alvo, SHA256_TAM_RESUMO, MPI_UNSIGNED_CHAR,
                         processo_destino, TAG_CONFIGURACAO, MPI_COMM_WORLD);
                MPI_Send(espaco_empacotado, PALAVRAS_POR_UINT64, MPI_UNSIGNED,
                         processo_destino, TAG_CONFIGURACAO, MPI_COMM_WORLD);
            }
        }
    } else {
        MPI_Recv(cabecalho, 3, MPI_INT, 0, TAG_CONFIGURACAO, MPI_COMM_WORLD, &status_recebimento);
        configuracao->valida = cabecalho[0];
        if (configuracao->valida) {
            configuracao->comprimento = cabecalho[1];
            configuracao->alfabeto.tamanho = cabecalho[2];
            MPI_Recv(configuracao->alfabeto.caracteres, configuracao->alfabeto.tamanho + 1,
                     MPI_CHAR, 0, TAG_CONFIGURACAO, MPI_COMM_WORLD, &status_recebimento);
            MPI_Recv(configuracao->hash_alvo, SHA256_TAM_RESUMO, MPI_UNSIGNED_CHAR,
                     0, TAG_CONFIGURACAO, MPI_COMM_WORLD, &status_recebimento);
            MPI_Recv(espaco_empacotado, PALAVRAS_POR_UINT64, MPI_UNSIGNED,
                     0, TAG_CONFIGURACAO, MPI_COMM_WORLD, &status_recebimento);
            configuracao->tamanho_espaco = desempacotar_uint64(espaco_empacotado);
        }
    }
    return configuracao->valida ? 0 : -1;
}

static void processar_rodada(EstadoProcesso *estado,
                             const ConfiguracaoBusca *configuracao,
                             uint64_t limite_global)
{
    char senha_candidata[COMPRIMENTO_MAX + 1];
    uint8_t hash_candidata[SHA256_TAM_RESUMO];
    uint64_t testadas_na_rodada = 0;

    while (testadas_na_rodada < CANDIDATAS_POR_RODADA &&
           estado->proximo_indice < estado->fim &&
           estado->proximo_indice < limite_global) {
        indice_para_senha(estado->proximo_indice, &configuracao->alfabeto,
                          configuracao->comprimento, senha_candidata);
        sha256_mensagem_curta((const uint8_t *)senha_candidata,
                              (size_t)configuracao->comprimento, hash_candidata);
        estado->tentativas++;
        testadas_na_rodada++;

        if (memcmp(hash_candidata, configuracao->hash_alvo, SHA256_TAM_RESUMO) == 0) {
            estado->menor_indice_local = estado->proximo_indice;
            estado->proximo_indice = estado->fim;
            return;
        }
        estado->proximo_indice++;
    }
}

static void executar_gerente(int total_processos,
                             const ConfiguracaoBusca *configuracao,
                             EstadoProcesso *estado_gerente,
                             uint64_t *menor_indice_global,
                             uint64_t *tentativas_totais)
{
    MPI_Status status_recebimento;
    unsigned int relatorio[2 * PALAVRAS_POR_UINT64];
    unsigned int decisao[PALAVRAS_POR_UINT64 + 1];
    unsigned int tentativas_empacotadas[PALAVRAS_POR_UINT64];
    uint64_t *menores_locais;
    uint64_t *proximos_indices;
    uint64_t *fins_das_faixas;
    uint64_t inicio_ignorado;
    int processo;
    int terminou;

    menores_locais = malloc((size_t)total_processos * sizeof(*menores_locais));
    proximos_indices = malloc((size_t)total_processos * sizeof(*proximos_indices));
    fins_das_faixas = malloc((size_t)total_processos * sizeof(*fins_das_faixas));
    if (menores_locais == NULL || proximos_indices == NULL || fins_das_faixas == NULL) {

        fprintf(stderr, "Erro: memória insuficiente no gerente.\n");
        exit(EXIT_FAILURE);
    }
    for (processo = 0; processo < total_processos; processo++) {
        calcular_faixa_processo(processo, total_processos, configuracao->tamanho_espaco,
                                &inicio_ignorado, &fins_das_faixas[processo]);
    }

    *menor_indice_global = UINT64_MAX;
    do {
        processar_rodada(estado_gerente, configuracao, *menor_indice_global);
        menores_locais[0] = estado_gerente->menor_indice_local;
        proximos_indices[0] = estado_gerente->proximo_indice;

        for (processo = 1; processo < total_processos; processo++) {
            MPI_Recv(relatorio, 2 * PALAVRAS_POR_UINT64, MPI_UNSIGNED, processo,
                     TAG_RELATORIO, MPI_COMM_WORLD, &status_recebimento);
            menores_locais[processo] = desempacotar_uint64(&relatorio[0]);
            proximos_indices[processo] = desempacotar_uint64(&relatorio[PALAVRAS_POR_UINT64]);
        }

        terminou = 1;
        for (processo = 0; processo < total_processos; processo++) {
            if (menores_locais[processo] < *menor_indice_global) {
                *menor_indice_global = menores_locais[processo];
            }
        }
        for (processo = 0; processo < total_processos; processo++) {
            if (proximos_indices[processo] < fins_das_faixas[processo] &&
                proximos_indices[processo] < *menor_indice_global) {
                terminou = 0;
            }
        }

        empacotar_uint64(*menor_indice_global, &decisao[0]);
        decisao[PALAVRAS_POR_UINT64] = (unsigned int)terminou;
        for (processo = 1; processo < total_processos; processo++) {
            MPI_Send(decisao, PALAVRAS_POR_UINT64 + 1, MPI_UNSIGNED, processo,
                     TAG_DECISAO, MPI_COMM_WORLD);
        }
    } while (!terminou);

    *tentativas_totais = estado_gerente->tentativas;
    for (processo = 1; processo < total_processos; processo++) {
        MPI_Recv(tentativas_empacotadas, PALAVRAS_POR_UINT64, MPI_UNSIGNED, processo,
                 TAG_TENTATIVAS, MPI_COMM_WORLD, &status_recebimento);
        *tentativas_totais += desempacotar_uint64(tentativas_empacotadas);
    }

    free(menores_locais);
    free(proximos_indices);
    free(fins_das_faixas);
}

static void executar_operario(const ConfiguracaoBusca *configuracao,
                              EstadoProcesso *estado_operario)
{
    MPI_Status status_recebimento;
    unsigned int relatorio[2 * PALAVRAS_POR_UINT64];
    unsigned int decisao[PALAVRAS_POR_UINT64 + 1];
    unsigned int tentativas_empacotadas[PALAVRAS_POR_UINT64];
    uint64_t menor_indice_global = UINT64_MAX;
    int terminou;

    do {
        processar_rodada(estado_operario, configuracao, menor_indice_global);

        empacotar_uint64(estado_operario->menor_indice_local, &relatorio[0]);
        empacotar_uint64(estado_operario->proximo_indice, &relatorio[PALAVRAS_POR_UINT64]);
        MPI_Send(relatorio, 2 * PALAVRAS_POR_UINT64, MPI_UNSIGNED, 0, TAG_RELATORIO, MPI_COMM_WORLD);

        MPI_Recv(decisao, PALAVRAS_POR_UINT64 + 1, MPI_UNSIGNED, 0, TAG_DECISAO,
                 MPI_COMM_WORLD, &status_recebimento);
        menor_indice_global = desempacotar_uint64(&decisao[0]);
        terminou = (int)decisao[PALAVRAS_POR_UINT64];
    } while (!terminou);

    empacotar_uint64(estado_operario->tentativas, tentativas_empacotadas);
    MPI_Send(tentativas_empacotadas, PALAVRAS_POR_UINT64, MPI_UNSIGNED, 0, TAG_TENTATIVAS, MPI_COMM_WORLD);
}

int buscar_com_mpi(int identificador_processo, int total_processos,
                   const ConfiguracaoBusca *configuracao,
                   ResultadoBusca *resultado,
                   double *tempo_busca_segundos)
{
    EstadoProcesso estado_local;
    uint64_t menor_indice_global = UINT64_MAX;
    uint64_t tentativas_totais = 0;
    double instante_inicio = 0.0;
    double instante_fim = 0.0;

    if (configuracao == NULL || !configuracao->valida || total_processos < 1 ||
        identificador_processo < 0 || identificador_processo >= total_processos ||
        configuracao->comprimento < 1 || configuracao->comprimento > COMPRIMENTO_MAX ||
        (identificador_processo == 0 && resultado == NULL)) {
        fprintf(stderr, "Erro: parâmetros inválidos na busca com MPI.\n");
        return -1;
    }

    calcular_faixa_processo(identificador_processo, total_processos, configuracao->tamanho_espaco,
                            &estado_local.inicio, &estado_local.fim);
    estado_local.proximo_indice = estado_local.inicio;
    estado_local.menor_indice_local = UINT64_MAX;
    estado_local.tentativas = 0;

    MPI_Barrier(MPI_COMM_WORLD);

    if (identificador_processo == 0) {
        instante_inicio = tempo_atual_segundos();
        executar_gerente(total_processos, configuracao, &estado_local,
                         &menor_indice_global, &tentativas_totais);
        instante_fim = tempo_atual_segundos();

        resultado->encontrada = 0;
        resultado->indice = 0;
        resultado->senha[0] = '\0';
        resultado->tentativas = tentativas_totais;
        if (menor_indice_global != UINT64_MAX) {

            resultado->encontrada = 1;
            resultado->indice = menor_indice_global;
            indice_para_senha(menor_indice_global, &configuracao->alfabeto,
                              configuracao->comprimento, resultado->senha);
        }
        if (tempo_busca_segundos != NULL) {
            *tempo_busca_segundos = instante_fim - instante_inicio;
        }
    } else {
        executar_operario(configuracao, &estado_local);
    }
    return 0;
}
