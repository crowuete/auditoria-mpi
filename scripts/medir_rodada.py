#!/usr/bin/env python3
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani (RA 135846)
#        Lucas de Oliveira Fratus (RA 134698)
#        Victor Gabriel Leite da Costa (RA 133070)
"""Efeito do tamanho da rodada (CANDIDATAS_POR_RODADA) na versao MPI.

Compila forca_mpi com quatro tamanhos de rodada e mede, com o mesmo numero de
processos: a busca exaustiva (alnum, n=4), a senha na primeira posicao
(bruno) e a senha a 70% do espaco (carla). Os tamanhos sao intercalados e a
ordem gira a cada repeticao. Gera --saida (CSV).
"""
import argparse
import csv
import pathlib
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
FONTES = ['src/main_mpi.c', 'src/busca_mpi.c', 'src/sha256.c', 'src/espaco_busca.c',
          'src/entrada.c', 'src/busca_seq.c', 'src/tempo.c']
RODADAS = [256, 4096, 65536, 1048576]
CASOS = [('exaustiva_alnum4', 'auditoria', 'alnum', 4),
         ('bruno', 'bruno', 'min', 5),
         ('carla', 'carla', 'min', 5)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--repeticoes', type=int, default=7)
    parser.add_argument('--processos', type=int, default=4)
    parser.add_argument('--saida', default='medicoes_rodada.csv')
    args = parser.parse_args()

    with tempfile.TemporaryDirectory() as pasta:
        binarios = {}
        for rodada in RODADAS:
            binarios[rodada] = str(pathlib.Path(pasta) / f'forca_mpi_{rodada}')
            subprocess.run(['mpicc', '-std=c99', '-O2', f'-DCANDIDATAS_POR_RODADA={rodada}u',
                            '-o', binarios[rodada]] + FONTES, cwd=ROOT, check=True)
        linhas = []
        for repeticao in range(1, args.repeticoes + 1):
            giro = (repeticao - 1) % len(RODADAS)
            for rodada in RODADAS[giro:] + RODADAS[:giro]:
                for caso, usuario, alfabeto, n in CASOS:
                    res = subprocess.run(
                        ['mpirun', '--oversubscribe', '-np', str(args.processos), binarios[rodada],
                         '-e', 'dados/vazamento.txt', '-u', usuario, '-a', alfabeto,
                         '-n', str(n), '-c'],
                        cwd=ROOT, check=True, capture_output=True, text=True)
                    campos = res.stdout.strip().split(',')
                    linhas.append(dict(rodada=rodada, processos=args.processos, caso=caso,
                                       repeticao=repeticao, tentativas=int(campos[6]),
                                       tempo_segundos=float(campos[9])))
                    print(f"rep={repeticao} rodada={rodada:8} {caso:17} "
                          f"{float(campos[9]):.4f}s tentativas={campos[6]}", flush=True)
    with (ROOT / args.saida).open('w', newline='', encoding='utf-8') as f:
        escritor = csv.DictWriter(f, fieldnames=list(linhas[0]))
        escritor.writeheader()
        escritor.writerows(linhas)
    print('Arquivo:', ROOT / args.saida)


if __name__ == '__main__':
    main()
