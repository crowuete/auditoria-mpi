#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/busca_seq.h"
#include "../src/entrada.h"
#include "../src/espaco_busca.h"
#include "../src/sha256.h"

static int testes_executados = 0;
static int testes_com_falha = 0;

static void verificar(int condicao, const char *descricao)
{
    testes_executados++;
    if (!condicao) {
        testes_com_falha++;
        printf("  FALHOU: %s\n", descricao);
    }
}

static void verificar_hash(const char *texto, size_t tamanho, const char *esperado_hex, const char *descricao)
{
    uint8_t resumo[SHA256_TAM_RESUMO];
    char resumo_hex[2 * SHA256_TAM_RESUMO + 1];

    sha256_calcular((const uint8_t *)texto, tamanho, resumo);
    bytes_para_hex(resumo, SHA256_TAM_RESUMO, resumo_hex);
    verificar(strcmp(resumo_hex, esperado_hex) == 0, descricao);
}

static void testar_sha256_vetores_oficiais(void)
{
    char *milhao_de_a;

    printf("SHA-256: vetores oficiais\n");
    verificar_hash("", 0,
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "mensagem vazia");
    verificar_hash("abc", 3,
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "\"abc\"");
    verificar_hash("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56,
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
        "448 bits (dois blocos)");
    verificar_hash("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmn"
                   "hijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu", 112,
        "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1",
        "896 bits");

    milhao_de_a = malloc(1000000);
    if (milhao_de_a != NULL) {
        memset(milhao_de_a, 'a', 1000000);
        verificar_hash(milhao_de_a, 1000000,
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
            "1 milhão de 'a'");
        free(milhao_de_a);
    }
}

static void testar_sha256_mensagem_curta(void)
{
    uint8_t mensagem[SHA256_MAX_CURTA];
    uint8_t resumo_geral[SHA256_TAM_RESUMO];
    uint8_t resumo_rapido[SHA256_TAM_RESUMO];
    int todos_iguais = 1;
    size_t tamanho;
    size_t i;

    printf("SHA-256: caminho rápido x caminho geral (tamanhos 0 a %d)\n", SHA256_MAX_CURTA);
    srand(2026);
    for (tamanho = 0; tamanho <= SHA256_MAX_CURTA; tamanho++) {
        for (i = 0; i < tamanho; i++) {
            mensagem[i] = (uint8_t)(rand() & 0xff);
        }
        sha256_calcular(mensagem, tamanho, resumo_geral);
        sha256_mensagem_curta(mensagem, tamanho, resumo_rapido);
        if (memcmp(resumo_geral, resumo_rapido, SHA256_TAM_RESUMO) != 0) {
            printf("  diferença no tamanho %zu\n", tamanho);
            todos_iguais = 0;
        }
    }
    verificar(todos_iguais, "sha256_mensagem_curta igual a sha256_calcular");
}

static void testar_espaco_busca(void)
{
    Alfabeto alfabeto;
    char senha[COMPRIMENTO_MAX + 1];
    char senha_anterior[COMPRIMENTO_MAX + 1];
    uint64_t tamanho_espaco;
    uint64_t indice;
    int ida_e_volta_ok = 1;
    int ordem_ok = 1;

    printf("Espaço de busca\n");
    verificar(alfabeto_definir(&alfabeto, "min") == 0 && alfabeto.tamanho == 26, "alfabeto min tem 26");
    verificar(alfabeto_definir(&alfabeto, "mindig") == 0 && alfabeto.tamanho == 36, "alfabeto mindig tem 36");
    verificar(alfabeto_definir(&alfabeto, "alnum") == 0 && alfabeto.tamanho == 62, "alfabeto alnum tem 62");
    printf("  (a mensagem de erro a seguir é esperada)\n");
    fflush(stdout);
    verificar(alfabeto_definir(&alfabeto, "abca") != 0, "alfabeto com repetição é rejeitado");

    verificar(calcular_tamanho_espaco(26, 7, &tamanho_espaco) == 0 && tamanho_espaco == UINT64_C(8031810176),
              "26^7 = 8031810176");
    verificar(calcular_tamanho_espaco(62, 10, &tamanho_espaco) == 0, "62^10 cabe em 64 bits");
    verificar(calcular_tamanho_espaco(62, 11, &tamanho_espaco) != 0, "62^11 é detectado como estouro");

    alfabeto_definir(&alfabeto, "min");
    indice_para_senha(0, &alfabeto, 4, senha);
    verificar(strcmp(senha, "aaaa") == 0, "índice 0 = \"aaaa\"");
    indice_para_senha(26 * 26 * 26 * 26 - 1, &alfabeto, 4, senha);
    verificar(strcmp(senha, "zzzz") == 0, "último índice = \"zzzz\"");
    indice_para_senha(27, &alfabeto, 4, senha);
    verificar(strcmp(senha, "aabb") == 0, "índice 27 = \"aabb\"");

    senha_anterior[0] = '\0';
    for (indice = 0; indice < 26 * 26 * 26; indice++) {
        indice_para_senha(indice, &alfabeto, 3, senha);
        if (senha_para_indice(senha, &alfabeto, 3) != indice) ida_e_volta_ok = 0;
        if (indice > 0 && strcmp(senha_anterior, senha) >= 0) ordem_ok = 0;
        strcpy(senha_anterior, senha);
    }
    verificar(ida_e_volta_ok, "senha_para_indice(indice_para_senha(i)) == i");
    verificar(ordem_ok, "índices em ordem alfabética estrita");
    verificar(senha_para_indice("ab9", &alfabeto, 3) == UINT64_MAX, "caractere fora do alfabeto é detectado");
}

static void testar_hex(void)
{
    uint8_t bytes[4];
    char hex[9];

    printf("Conversão hexadecimal\n");
    verificar(hex_para_bytes("00fFa5", bytes, 3) == 0 && bytes[0] == 0x00 && bytes[1] == 0xff && bytes[2] == 0xa5,
              "hex_para_bytes aceita maiúsculas e minúsculas");
    verificar(hex_para_bytes("0g", bytes, 1) != 0, "dígito inválido é rejeitado");
    verificar(hex_para_bytes("abc", bytes, 2) != 0, "tamanho errado é rejeitado");
    bytes[0] = 0xde; bytes[1] = 0xad; bytes[2] = 0xbe; bytes[3] = 0xef;
    bytes_para_hex(bytes, 4, hex);
    verificar(strcmp(hex, "deadbeef") == 0, "bytes_para_hex");
}

static void testar_busca(void)
{
    Alfabeto alfabeto;
    ResultadoBusca resultado;
    uint8_t hash_alvo[SHA256_TAM_RESUMO];
    uint64_t indice_esperado;

    printf("Busca sequencial\n");
    alfabeto_definir(&alfabeto, "min");

    sha256_calcular((const uint8_t *)"pet", 3, hash_alvo);
    indice_esperado = senha_para_indice("pet", &alfabeto, 3);
    buscar_faixa_sequencial(hash_alvo, &alfabeto, 3, 0, 26 * 26 * 26, &resultado);
    verificar(resultado.encontrada == 1, "acha \"pet\" no espaço min^3");
    verificar(strcmp(resultado.senha, "pet") == 0, "senha devolvida é \"pet\"");
    verificar(resultado.indice == indice_esperado, "índice devolvido confere");
    verificar(resultado.tentativas == indice_esperado + 1, "tentativas = índice + 1");

    buscar_faixa_sequencial(hash_alvo, &alfabeto, 3, 0, indice_esperado, &resultado);
    verificar(resultado.encontrada == 0, "não acha quando a faixa termina antes da senha");
    verificar(resultado.tentativas == indice_esperado, "tentativas = tamanho da faixa");

    buscar_faixa_sequencial(hash_alvo, &alfabeto, 3, indice_esperado, 26 * 26 * 26, &resultado);
    verificar(resultado.encontrada == 1 && resultado.tentativas == 1, "acha na primeira tentativa da faixa");

    sha256_calcular((const uint8_t *)"P3t", 3, hash_alvo);
    buscar_faixa_sequencial(hash_alvo, &alfabeto, 3, 0, 26 * 26 * 26, &resultado);
    verificar(resultado.encontrada == 0 && resultado.tentativas == 26 * 26 * 26,
              "senha fora do espaço: varredura completa sem sucesso");
}

static int modo_hash_linhas(void)
{
    char linha[4096];
    uint8_t resumo[SHA256_TAM_RESUMO];
    char resumo_hex[2 * SHA256_TAM_RESUMO + 1];

    while (fgets(linha, sizeof(linha), stdin) != NULL) {
        size_t tamanho = strcspn(linha, "\n");
        linha[tamanho] = '\0';
        if (tamanho <= SHA256_MAX_CURTA) {
            sha256_mensagem_curta((const uint8_t *)linha, tamanho, resumo);
        } else {
            sha256_calcular((const uint8_t *)linha, tamanho, resumo);
        }
        bytes_para_hex(resumo, SHA256_TAM_RESUMO, resumo_hex);
        printf("%s\n", resumo_hex);
    }
    return EXIT_SUCCESS;
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "--hash") == 0) {
        return modo_hash_linhas();
    }

    testar_sha256_vetores_oficiais();
    testar_sha256_mensagem_curta();
    testar_espaco_busca();
    testar_hex();
    testar_busca();

    printf("\n%d verificações, %d falha(s)\n", testes_executados, testes_com_falha);
    return testes_com_falha == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
