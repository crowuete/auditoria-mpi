#!/usr/bin/env python3
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani (RA 135846)
#        Lucas de Oliveira Fratus (RA 134698)
#        Victor Gabriel Leite da Costa (RA 133070)
"""Compara sequencial, pthreads e MPI na mesma maquina, na mesma sessao.

Parte 1 (busca exaustiva): usuario 'auditoria', quatro tamanhos de problema,
  sequencial e 1, 2, 4, 8 threads/processos. Gera --saida (CSV).
Parte 2 (senha presente): usuarios em posicoes conhecidas do espaco, com 4
  threads e 4 processos. Gera --saida-senha (CSV), com o total de tentativas.

As versoes sao intercaladas e a ordem gira a cada repeticao, para que a
carga da maquina nao favoreca sempre a mesma versao.
Requer: make (bin/forca_seq, bin/forca_par, bin/forca_mpi) e mpirun.
"""
import argparse
import csv
import pathlib
import statistics
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
CONFIGS = [("min", 4), ("mindig", 4), ("min", 5), ("alnum", 4)]
UNIDADES = [1, 2, 4, 8]
# (usuario, alfabeto, comprimento): bruno = indice 0, carla = 70%, diego = ultimo
CASOS_SENHA = [("bruno", "min", 5), ("carla", "min", 5), ("diego", "min", 5)]


def comando(versao, unidades, usuario, alfabeto, n):
    """Monta a linha de comando de uma execucao (saida CSV de uma linha)."""
    base = ['-e', 'dados/vazamento.txt', '-u', usuario, '-a', alfabeto, '-n', str(n), '-c']
    if versao == 'seq':
        return [str(ROOT / 'bin' / 'forca_seq')] + base
    if versao == 'threads':
        return [str(ROOT / 'bin' / 'forca_par')] + base + ['-t', str(unidades)]
    return ['mpirun', '--oversubscribe', '-np', str(unidades),
            str(ROOT / 'bin' / 'forca_mpi')] + base


def executar(versao, unidades, usuario, alfabeto, n):
    """Roda uma vez e devolve (tentativas, encontrada, indice, tempo)."""
    res = subprocess.run(comando(versao, unidades, usuario, alfabeto, n), cwd=ROOT,
                         check=True, capture_output=True, text=True)
    campos = res.stdout.strip().split(',')
    assert len(campos) == 10, res.stdout
    return int(campos[6]), int(campos[7]), int(campos[8]), float(campos[9]), int(campos[5])


def variantes():
    """Lista das variantes da parte 1, com o sequencial primeiro."""
    lista = [('seq', 1)]
    for versao in ('threads', 'mpi'):
        for u in UNIDADES:
            lista.append((versao, u))
    return lista


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--repeticoes', type=int, default=10)
    parser.add_argument('--saida', default='medicoes_comparacao.csv')
    parser.add_argument('--saida-senha', default='medicoes_senha_presente.csv')
    args = parser.parse_args()

    linhas = []
    for alfabeto, n in CONFIGS:
        for repeticao in range(1, args.repeticoes + 1):
            lista = variantes()
            giro = (repeticao - 1) % len(lista)
            lista = lista[giro:] + lista[:giro]
            for versao, unidades in lista:
                tentativas, achou, _, tempo, espaco = executar(versao, unidades, 'auditoria', alfabeto, n)
                assert achou == 0 and tentativas == espaco
                linhas.append(dict(versao=versao, unidades=unidades, alfabeto=alfabeto,
                                   comprimento=n, espaco=espaco, repeticao=repeticao,
                                   tempo_segundos=tempo))
                print(f"{alfabeto:7} n={n} rep={repeticao} {versao:7} {unidades} {tempo:.4f}s", flush=True)
    with (ROOT / args.saida).open('w', newline='', encoding='utf-8') as f:
        escritor = csv.DictWriter(f, fieldnames=list(linhas[0]))
        escritor.writeheader()
        escritor.writerows(linhas)

    linhas_senha = []
    for usuario, alfabeto, n in CASOS_SENHA:
        for repeticao in range(1, args.repeticoes + 1):
            lista = [('seq', 1), ('threads', 4), ('mpi', 4)]
            giro = (repeticao - 1) % len(lista)
            lista = lista[giro:] + lista[:giro]
            for versao, unidades in lista:
                tentativas, achou, indice, tempo, espaco = executar(versao, unidades, usuario, alfabeto, n)
                assert achou == 1
                linhas_senha.append(dict(versao=versao, unidades=unidades, usuario=usuario,
                                         espaco=espaco, indice=indice, tentativas=tentativas,
                                         repeticao=repeticao, tempo_segundos=tempo))
                print(f"{usuario:6} rep={repeticao} {versao:7} {unidades} {tempo:.4f}s "
                      f"tentativas={tentativas}", flush=True)
    with (ROOT / args.saida_senha).open('w', newline='', encoding='utf-8') as f:
        escritor = csv.DictWriter(f, fieldnames=list(linhas_senha[0]))
        escritor.writeheader()
        escritor.writerows(linhas_senha)

    print('\nMEDIANAS (parte 1):')
    for alfabeto, n in CONFIGS:
        for versao, unidades in variantes():
            vals = [r['tempo_segundos'] for r in linhas if r['alfabeto'] == alfabeto
                    and r['comprimento'] == n and r['versao'] == versao and r['unidades'] == unidades]
            print(f'{alfabeto:7} n={n} {versao:7} {unidades} mediana={statistics.median(vals):.6f}')


if __name__ == '__main__':
    main()
