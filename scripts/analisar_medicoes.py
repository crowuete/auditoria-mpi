#!/usr/bin/env python3
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani (RA 135846)
#        Lucas de Oliveira Fratus (RA 134698)
#        Victor Gabriel Leite da Costa (RA 133070)
"""Resume os CSVs de medicao nas tabelas e numeros usados no relatorio.

Uso:
  python3 scripts/analisar_medicoes.py --comparacao medicoes_comparacao.csv \
      --senha medicoes_senha_presente.csv --rodada medicoes_rodada.csv

Cada opcao aceita varios arquivos (por exemplo, duas series de repeticoes).
Requer scipy apenas para o teste U de Mann-Whitney (pip install scipy).
"""
import argparse
import csv
import statistics as st
from collections import defaultdict

CONFIGS = [('min', 4), ('mindig', 4), ('min', 5), ('alnum', 4)]
UNIDADES = [1, 2, 4, 8]


def ler(arquivos):
    linhas = []
    for arquivo in arquivos:
        with open(arquivo, encoding='utf-8') as f:
            linhas += list(csv.DictReader(f))
    return linhas


def br(valor, casas=3):
    """Formata com virgula decimal, como no relatorio."""
    return f'{valor:.{casas}f}'.replace('.', ',')


def milhar(valor):
    return f'{int(valor):,}'.replace(',', '.')


def analisar_comparacao(linhas):
    tempos = defaultdict(list)
    espacos = {}
    for r in linhas:
        chave = (r['alfabeto'], int(r['comprimento']), r['versao'], int(r['unidades']))
        tempos[chave].append(float(r['tempo_segundos']))
        espacos[(r['alfabeto'], int(r['comprimento']))] = int(r['espaco'])
    repeticoes = {len(v) for v in tempos.values()}
    print(f'## Busca exaustiva: repeticoes por variante = {sorted(repeticoes)}\n')

    print('### Tabela de medianas (s)')
    print('| Espaco | Seq | 1 thr | 2 thr | 4 thr | 8 thr | 1 proc | 2 proc | 4 proc | 8 proc |')
    print('| --- |' + ' --- |' * 9)
    for a, n in CONFIGS:
        seq = st.median(tempos[(a, n, 'seq', 1)])
        celulas = [br(seq)]
        for v in ('threads', 'mpi'):
            for u in UNIDADES:
                celulas.append(br(st.median(tempos[(a, n, v, u)])))
        print(f'| {a}, n={n} ({milhar(espacos[(a, n)])}) | ' + ' | '.join(celulas) + ' |')

    print('\n### Aceleracao S e eficiencia E (a partir das medianas)')
    print('| Espaco | Versao | p | mediana (s) | S | E | min (s) | max (s) |')
    print('| --- | --- | --- | --- | --- | --- | --- | --- |')
    for a, n in CONFIGS:
        seq = st.median(tempos[(a, n, 'seq', 1)])
        for v in ('threads', 'mpi'):
            for u in UNIDADES:
                vals = tempos[(a, n, v, u)]
                m = st.median(vals)
                print(f'| {a}, n={n} | {v} | {u} | {br(m)} | {br(seq / m, 2)} | '
                      f'{br(seq / m / u, 2)} | {br(min(vals))} | {br(max(vals))} |')

    print('\n### Variacao da versao sequencial (menor, maior, % da mediana)')
    for a, n in CONFIGS:
        vals = tempos[(a, n, 'seq', 1)]
        m = st.median(vals)
        print(f'{a}, n={n}: {br(min(vals))} a {br(max(vals))} s, {(max(vals) - min(vals)) / m * 100:.0f}%')

    print('\n### Razao T(threads)/T(MPI) e teste U de Mann-Whitney')
    try:
        from scipy.stats import mannwhitneyu
    except ImportError:
        mannwhitneyu = None
        print('(scipy nao instalado: teste U omitido)')
    razoes, favor_mpi, significativos, menor_p = [], 0, 0, 1.0
    print('| Espaco | p | razao | p-valor |')
    print('| --- | --- | --- | --- |')
    for a, n in CONFIGS:
        for u in UNIDADES:
            thr, mpi = tempos[(a, n, 'threads', u)], tempos[(a, n, 'mpi', u)]
            razao = st.median(thr) / st.median(mpi)
            razoes.append(razao)
            favor_mpi += razao > 1
            pvalor = mannwhitneyu(thr, mpi).pvalue if mannwhitneyu else float('nan')
            if mannwhitneyu:
                significativos += pvalor < 0.05
                menor_p = min(menor_p, pvalor)
            print(f'| {a}, n={n} | {u} | {br(razao, 3)} | {br(pvalor, 3)} |')
    print(f'\nrazao: minima {br(min(razoes), 2)}, maxima {br(max(razoes), 2)}, '
          f'media {br(sum(razoes) / len(razoes), 2)}; MPI com menor mediana em '
          f'{favor_mpi} de {len(razoes)}; significativas a 5%: {significativos}; menor p = {br(menor_p, 3)}')


def analisar_senha(linhas):
    dados = defaultdict(list)
    for r in linhas:
        dados[(r['usuario'], r['versao'])].append((float(r['tempo_segundos']), int(r['tentativas']),
                                                    int(r['indice']), int(r['unidades'])))
    print('\n## Senha presente (mediana de tempo e de tentativas)')
    print('| Usuario (indice) | Versao | Tempo (s) | Tentativas (mediana) | min | max |')
    print('| --- | --- | --- | --- | --- | --- |')
    for usuario in ('bruno', 'carla', 'diego'):
        for versao in ('seq', 'threads', 'mpi'):
            v = dados[(usuario, versao)]
            print(f'| {usuario} ({milhar(v[0][2])}) | {versao} {v[0][3]} | '
                  f'{br(st.median(x[0] for x in v), 6)} | {milhar(st.median(x[1] for x in v))} | '
                  f'{milhar(min(x[1] for x in v))} | {milhar(max(x[1] for x in v))} |')


def analisar_rodada(linhas):
    dados = defaultdict(list)
    for r in linhas:
        dados[(int(r['rodada']), r['caso'])].append((float(r['tempo_segundos']), int(r['tentativas'])))
    print('\n## Tamanho da rodada (mediana)')
    print('| Rodada | exaustiva alnum4 (s) | bruno tentativas | bruno (ms) | carla tentativas |')
    print('| --- | --- | --- | --- | --- |')
    for rodada in sorted({k[0] for k in dados}):
        ex = dados[(rodada, 'exaustiva_alnum4')]
        br_ = dados[(rodada, 'bruno')]
        ca = dados[(rodada, 'carla')]
        print(f'| {milhar(rodada)} | {br(st.median(x[0] for x in ex))} | {milhar(br_[0][1])} | '
              f'{br(st.median(x[0] for x in br_) * 1000, 1)} | {milhar(ca[0][1])} |')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--comparacao', nargs='+')
    parser.add_argument('--senha', nargs='+')
    parser.add_argument('--rodada', nargs='+')
    args = parser.parse_args()
    if args.comparacao:
        analisar_comparacao(ler(args.comparacao))
    if args.senha:
        analisar_senha(ler(args.senha))
    if args.rodada:
        analisar_rodada(ler(args.rodada))


if __name__ == '__main__':
    main()
