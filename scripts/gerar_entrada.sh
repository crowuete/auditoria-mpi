#!/usr/bin/env bash
set -euo pipefail

if (($# < 3 || ($# - 1) % 2 != 0)); then
    echo "Uso: $0 <arquivo_saida> <usuario1> <senha1> [<usuario2> <senha2> ...]" >&2
    exit 1
fi

SAIDA="$1"
shift

{
    while (($# > 0)); do
        usuario="$1"
        senha="$2"
        shift 2
        printf '%s:%s\n' "$usuario" "$(printf '%s' "$senha" | sha256sum | cut -d' ' -f1)"
    done
} >"$SAIDA"

echo "Gerado $SAIDA"
