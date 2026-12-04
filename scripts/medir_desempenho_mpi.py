#!/usr/bin/env python3
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani (RA 135846)
#        Lucas de Oliveira Fratus (RA 134698)
#        Victor Gabriel Leite da Costa (RA 133070)
"""Medicoes sequencial x MPI: um CSV por execucao; entradas sinteticas.

Mesmas configuracoes do script das threads. O numero de threads passa a ser
o numero de processos do mpirun (-np).
"""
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
    parser.add_argument('--saida', default='medicoes_comparativas_mpi.csv')
    args = parser.parse_args()
    resultado = ROOT / args.saida
    linhas = []

    for nome, n in CONFIGS:
        for repeticao in range(1, args.repeticoes + 1):
            # Rotacao para distribuir efeitos de ordem entre as configuracoes.
            processos = [1, 2, 4, 8]
            processos = processos[(repeticao-1) % len(processos):] + processos[:(repeticao-1) % len(processos)]
            for qtd_processos in [0] + processos:
                if qtd_processos == 0:
                    comando = [str(ROOT / 'bin' / 'forca_seq')]
                else:
                    comando = ['mpirun', '--oversubscribe', '-np', str(qtd_processos),
                               str(ROOT / 'bin' / 'forca_mpi')]
                comando += ['-e', 'dados/vazamento.txt', '-u', 'auditoria',
                            '-a', nome, '-n', str(n), '-c']
                res = subprocess.run(comando, cwd=ROOT, check=True, capture_output=True, text=True)
                campos = res.stdout.strip().split(',')
                assert len(campos) == 10, res.stdout
                versao, usuario, tam_alfa, tamanho, procs_programa, espaco, tentativas, achou, indice, tempo = campos
                assert usuario == 'auditoria' and achou == '0' and espaco == tentativas, campos
                linha = dict(versao=versao, alfabeto=nome, comprimento=n,
                             processos=procs_programa if qtd_processos else 0,
                             espaco=int(espaco), tentativas=int(tentativas),
                             repeticao=repeticao, tempo_segundos=float(tempo))
                linhas.append(linha)
                print(f"{nome:7} n={n} rep={repeticao} "
                      f"{'seq' if qtd_processos == 0 else 'mpi '+str(qtd_processos):6} "
                      f"{float(tempo):.4f}s", flush=True)

    with resultado.open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=list(linhas[0]))
        writer.writeheader()
        writer.writerows(linhas)
    print('\nMEDIANAS:')
    for nome, n in CONFIGS:
        for processos in (0, 1, 2, 4, 8):
            vals = [r['tempo_segundos'] for r in linhas if r['alfabeto'] == nome
                    and r['comprimento'] == n and int(r['processos']) == processos]
            print(f'{nome:7} n={n} processos={processos} mediana={statistics.median(vals):.6f}')
    print('Arquivo:', resultado)


if __name__ == '__main__':
    main()
