#!/usr/bin/env bash
set -euo pipefail

QUANTIDADE="${1:-2000}"
BINARIO="$(dirname "$0")/../bin/teste_unitario"
TEMP="$(mktemp -d)"
trap 'rm -rf "$TEMP"' EXIT

ALFABETO='abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%&*()_+=.,;:?'
for ((i = 0; i < QUANTIDADE; i++)); do
    tamanho=$((RANDOM % 121))
    texto=''
    for ((j = 0; j < tamanho; j++)); do
        indice=$((RANDOM % ${#ALFABETO}))
        texto+="${ALFABETO:indice:1}"
    done
    printf '%s\n' "$texto"
done >"$TEMP/textos.txt"

"$BINARIO" --hash <"$TEMP/textos.txt" >"$TEMP/nosso.txt"

i=0
while IFS= read -r texto; do
    printf -v nome '%08d' "$i"
    printf '%s' "$texto" >"$TEMP/referencia-$nome"
    i=$((i + 1))
done <"$TEMP/textos.txt"

sha256sum "$TEMP"/referencia-* | cut -d' ' -f1 >"$TEMP/referencia.txt"

if cmp -s "$TEMP/nosso.txt" "$TEMP/referencia.txt"; then
    echo "OK: $QUANTIDADE hashes idênticos ao sha256sum"
else
    echo "FALHA: diferenças entre o nosso SHA-256 e o sha256sum"
    paste "$TEMP/textos.txt" "$TEMP/nosso.txt" "$TEMP/referencia.txt" | awk -F'\t' '$2 != $3' | head
    exit 1
fi
