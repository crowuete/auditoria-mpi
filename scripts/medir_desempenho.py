#!/usr/bin/env python3
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani (RA 135846)
#        Lucas de Oliveira Fratus (RA 134698)
#        Victor Gabriel Leite da Costa (RA 133070)
"""Medicoes sequenciais/paralelas: um CSV por execucao; entradas sinteticas."""
import argparse
import csv
import pathlib
import statistics
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
CONFIGS = [
    ("min", 4),
    ("mindig", 4),
    ("min", 5),
    ("alnum", 4),
]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--repeticoes', type=int, default=3)
    parser.add_argument('--saida', default='medicoes_comparativas.csv')
    args = parser.parse_args()
    resultado = ROOT / args.saida
    linhas = []

    for nome, n in CONFIGS:
        for repeticao in range(1, args.repeticoes + 1):
            # Rotacao para distribuir efeitos de ordem entre as configuracoes.
            threads = [1, 2, 4, 8]
            threads = threads[(repeticao-1) % len(threads):] + threads[:(repeticao-1) % len(threads)]
            for qtd_threads in [0] + threads:
                programa = ROOT / 'bin' / ('forca_seq' if qtd_threads == 0 else 'forca_par')
                comando = [str(programa), '-e', 'dados/vazamento.txt', '-u', 'auditoria',
                           '-a', nome, '-n', str(n), '-c']
                if qtd_threads:
                    comando += ['-t', str(qtd_threads)]
                res = subprocess.run(comando, cwd=ROOT, check=True, capture_output=True, text=True)
                campos = res.stdout.strip().split(',')
                assert len(campos) == 10, res.stdout
                versao, usuario, tam_alfa, tamanho, threads_programa, espaco, tentativas, achou, indice, tempo = campos
                assert usuario == 'auditoria' and achou == '0' and espaco == tentativas, campos
                linha = dict(versao=versao, alfabeto=nome, comprimento=n,
                             threads=threads_programa if qtd_threads else 0,
                             espaco=int(espaco), tentativas=int(tentativas),
                             repeticao=repeticao, tempo_segundos=float(tempo))
                linhas.append(linha)
                print(f"{nome:7} n={n} rep={repeticao} "
                      f"{'seq' if qtd_threads == 0 else 'par '+str(qtd_threads):6} "
                      f"{float(tempo):.4f}s", flush=True)

    with resultado.open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=list(linhas[0]))
        writer.writeheader()
        writer.writerows(linhas)
    print('\nMEDIANAS:')
    for nome, n in CONFIGS:
        for threads in (0, 1, 2, 4, 8):
            vals = [r['tempo_segundos'] for r in linhas if r['alfabeto'] == nome
                    and r['comprimento'] == n and int(r['threads']) == threads]
            print(f'{nome:7} n={n} threads={threads} mediana={statistics.median(vals):.6f}')
    print('Arquivo:', resultado)


if __name__ == '__main__':
    main()
