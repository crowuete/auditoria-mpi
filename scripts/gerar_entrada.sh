#!/usr/bin/env bash
# gerar_entrada.sh
#
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani (RA 135846)
#        Lucas de Oliveira Fratus (RA 134698)
#        Victor Gabriel Leite da Costa (RA 133070)
#
# Gera um arquivo de credenciais no formato usuario:hash_sha256_hex a partir
# de pares usuário/senha. O hash é calculado pelo sha256sum do sistema, que é
# independente do nosso código: assim o arquivo também serve para validar a
# nossa implementação.
#
# Uso: scripts/gerar_entrada.sh <arquivo_saida> <usuario1> <senha1> [<usuario2> <senha2> ...]
set -euo pipefail

if (($# < 3 || ($# - 1) % 2 != 0)); then
    echo "Uso: $0 <arquivo_saida> <usuario1> <senha1> [<usuario2> <senha2> ...]" >&2
    exit 1
fi

SAIDA="$1"
shift

{
    echo "# Tabela de credenciais vazadas (simulada) - usuario:sha256(senha)"
    while (($# > 0)); do
        usuario="$1"
        senha="$2"
        shift 2
        printf '%s:%s\n' "$usuario" "$(printf '%s' "$senha" | sha256sum | cut -d' ' -f1)"
    done
} >"$SAIDA"

echo "Gerado $SAIDA"
