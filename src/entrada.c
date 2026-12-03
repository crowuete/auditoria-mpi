#include "entrada.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define LINHA_MAX 512

static int valor_digito_hex(char digito)
{
    if (digito >= '0' && digito <= '9') return digito - '0';
    if (digito >= 'a' && digito <= 'f') return digito - 'a' + 10;
    if (digito >= 'A' && digito <= 'F') return digito - 'A' + 10;
    return -1;
}

static char *aparar_espacos(char *texto)
{
    char *fim;

    while (isspace((unsigned char)*texto)) {
        texto++;
    }
    fim = texto + strlen(texto);
    while (fim > texto && isspace((unsigned char)fim[-1])) {
        fim--;
    }
    *fim = '\0';
    return texto;
}

int hex_para_bytes(const char *hex, uint8_t *bytes, size_t tamanho)
{
    size_t i;

    if (strlen(hex) != 2 * tamanho) {
        return -1;
    }
    for (i = 0; i < tamanho; i++) {
        int alto = valor_digito_hex(hex[2 * i]);
        int baixo = valor_digito_hex(hex[2 * i + 1]);
        if (alto < 0 || baixo < 0) {
            return -1;
        }
        bytes[i] = (uint8_t)((alto << 4) | baixo);
    }
    return 0;
}

void bytes_para_hex(const uint8_t *bytes, size_t tamanho, char *hex)
{
    static const char DIGITOS[] = "0123456789abcdef";
    size_t i;

    for (i = 0; i < tamanho; i++) {
        hex[2 * i] = DIGITOS[bytes[i] >> 4];
        hex[2 * i + 1] = DIGITOS[bytes[i] & 0x0f];
    }
    hex[2 * tamanho] = '\0';
}

int carregar_credencial(const char *caminho, const char *usuario_desejado, Credencial *credencial)
{
    FILE *arquivo;
    char linha_lida[LINHA_MAX];
    int numero_linha = 0;

    arquivo = fopen(caminho, "r");
    if (arquivo == NULL) {
        fprintf(stderr, "Erro: não foi possível abrir '%s'.\n", caminho);
        return -1;
    }

    while (fgets(linha_lida, sizeof(linha_lida), arquivo) != NULL) {
        char *linha;
        char *separador;
        char *usuario;
        char *hash_hex;

        numero_linha++;
        linha = aparar_espacos(linha_lida);
        if (linha[0] == '\0' || linha[0] == '#') {
            continue;
        }

        separador = strrchr(linha, ':');
        if (separador == NULL) {
            fprintf(stderr, "Erro: linha %d de '%s' sem ':' (esperado usuario:hash).\n",
                    numero_linha, caminho);
            fclose(arquivo);
            return -1;
        }
        *separador = '\0';
        usuario = aparar_espacos(linha);
        hash_hex = aparar_espacos(separador + 1);

        if (usuario_desejado != NULL && strcmp(usuario, usuario_desejado) != 0) {
            continue;
        }

        if (strlen(usuario) == 0 || strlen(usuario) > USUARIO_MAX) {
            fprintf(stderr, "Erro: linha %d de '%s' com usuário vazio ou maior que %d caracteres.\n",
                    numero_linha, caminho, USUARIO_MAX);
            fclose(arquivo);
            return -1;
        }
        if (hex_para_bytes(hash_hex, credencial->hash_alvo, SHA256_TAM_RESUMO) != 0) {
            fprintf(stderr, "Erro: linha %d de '%s' não tem um hash SHA-256 válido "
                            "(64 dígitos hexadecimais).\n", numero_linha, caminho);
            fclose(arquivo);
            return -1;
        }
        strcpy(credencial->usuario, usuario);
        fclose(arquivo);
        return 0;
    }

    fclose(arquivo);
    if (usuario_desejado != NULL) {
        fprintf(stderr, "Erro: usuário '%s' não encontrado em '%s'.\n", usuario_desejado, caminho);
    } else {
        fprintf(stderr, "Erro: '%s' não contém nenhuma credencial.\n", caminho);
    }
    return -1;
}
