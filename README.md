# Auditoria de senhas por força bruta sobre SHA-256

Trabalho de Programação Paralela, UEM / Departamento de Informática.

Grupo: Caetano Vendrame Mantovani (RA 135846), Lucas de Oliveira Fratus (RA 134698), Victor Gabriel Leite da Costa (RA 133070).

Dado o hash SHA-256 de uma senha, um alfabeto e um comprimento, o programa percorre as |A|^n senhas possíveis, calcula o hash de cada uma e para quando encontra a que gera o hash alvo.

## Estrutura

| Arquivo | O que faz |
|---|---|
| `src/sha256.c/.h` | SHA-256 (FIPS 180-4). Reentrante: sem variáveis globais modificáveis. Tem um caminho rápido para mensagens de até 55 bytes (um bloco só). |
| `src/espaco_busca.c/.h` | Alfabetos (`min`, `mindig`, `alnum` ou lista literal), cálculo de \|A\|^n com detecção de estouro, conversão índice ↔ senha. |
| `src/entrada.c/.h` | Leitura do arquivo `usuario:hash_hex` e conversão hexadecimal. |
| `src/busca_seq.c/.h` | `buscar_faixa_sequencial`: testa os índices de uma faixa `[inicio, fim)` e para no primeiro acerto. |
| `src/tempo.c/.h` | Tempo de parede com `clock_gettime(CLOCK_MONOTONIC)`. |
| `src/main_seq.c` | Programa sequencial: linha de comando, cronometragem, saída legível ou CSV. |
| `src/busca_mpi.c/.h` | Busca com MPI: faixas estáticas por processo, rodadas com parada antecipada, troca de mensagens com `MPI_Send`/`MPI_Recv` e `MPI_Barrier`. |
| `src/main_mpi.c` | Programa MPI: o processo 0 lê a entrada, distribui a configuração, coleta, imprime e verifica (`-v`). |
| `testes/teste_mpi.c` | Compara a versão MPI com a sequencial em 115 cenários, para qualquer número de processos. |
| `testes/teste_unitario.c` | 31 verificações: vetores oficiais do SHA-256, ida e volta índice ↔ senha, ordem alfabética, estouro, busca com senha presente e ausente. |
| `testes/comparar_com_sha256sum.sh` | Compara o nosso SHA-256 com o `sha256sum` do sistema em 2000 textos aleatórios de 0 a 120 caracteres. |
| `scripts/gerar_entrada.sh` | Gera arquivos de credenciais usando o `sha256sum` do sistema. |

## Compilar e testar

```bash
make
make teste
make teste-mpi
make dados
```

Flags: `-std=c99 -O2 -Wall -Wextra -pedantic`.

## Executar

```bash
./bin/forca_seq -e dados/vazamento.txt -u carla -n 5
./bin/forca_seq -e dados/vazamento.txt -u gabriela -a mindig -n 5
./bin/forca_seq -e dados/vazamento.txt -u auditoria -n 6 -c
```

| Opção | Significado |
|---|---|
| `-e` | arquivo de credenciais (obrigatório) |
| `-n` | comprimento das senhas candidatas, 1 a 16 (obrigatório) |
| `-a` | alfabeto: `min` (26), `mindig` (36), `alnum` (62) ou lista literal; padrão `min` |
| `-u` | usuário a auditar; padrão: primeira credencial do arquivo |
| `-c` | imprime só uma linha CSV |

O CSV contém versão, usuário, tamanho do alfabeto, comprimento, quantidade de processos (1 na execução sequencial), espaço, tentativas, resultado, índice e tempo.

## Dados de exemplo (`dados/vazamento.txt`)

| Usuário | Senha | Rodar com | Índice | Posição no espaço |
|---|---|---|---|---|
| ana | java | `-n 4` | 158730 | 35% |
| bruno | aaaaa | `-n 5` | 0 | início (melhor caso) |
| carla | senha | `-n 5` | 8304842 | 70% |
| diego | zzzzz | `-n 5` | 11881375 | último (pior caso) |
| elisa | thread | `-n 6` | 229246475 | 74% |
| gabriela | uem26 | `-a mindig -n 5` | 33795536 | 56% |
| henrique | cc2026 | `-a mindig -n 6` | 125632688 | 6% |
| iris | UEM1 | `-a alnum -n 4` | 11080817 | 75% |
| auditoria | (fora de qualquer alfabeto) | qualquer | nunca encontrada | varredura completa |

O usuário `auditoria` é o modo exaustivo do relatório: como a senha não existe no espaço, o programa sempre testa as |A|^n candidatas, e o número de tentativas fica igual em qualquer configuração. Use ele para os gráficos de speedup.

Para criar senhas em outras posições: `scripts/gerar_entrada.sh dados/outro.txt usuario senha [usuario senha ...]`.


## Versão MPI (OpenMPI)

Pré-requisito: OpenMPI (`mpicc` e `mpirun`). No Debian/Ubuntu: `sudo apt install openmpi-bin libopenmpi-dev`.

```bash
make
make teste-mpi

mpirun --oversubscribe -np 4 ./bin/forca_mpi -e dados/vazamento.txt -u carla -n 5 -v
mpirun --oversubscribe -np 4 ./bin/forca_mpi -e dados/vazamento.txt -u auditoria -n 5 -c
```

`--oversubscribe` só é necessário quando há mais processos que núcleos. As opções `-e`, `-n`, `-a`, `-u`, `-v` e `-c` têm o mesmo significado nas versões sequencial e MPI.

Como funciona:

- Só as funções de MPI vistas em aula são usadas: `MPI_Init`, `MPI_Finalize`, `MPI_Comm_rank`, `MPI_Comm_size`, `MPI_Send`, `MPI_Recv` e `MPI_Barrier`.
- O processo 0 (gerente) lê os argumentos e o arquivo, envia alfabeto, hash alvo, comprimento e tamanho do espaço aos demais e também pesquisa uma faixa.
- O espaço `[0, N)` é dividido em faixas contíguas entre os processos.
- Não há memória compartilhada, então a parada antecipada acontece por rodadas de `CANDIDATAS_POR_RODADA` candidatas (65536 por padrão). Ao fim de cada rodada, cada processo informa ao gerente seu menor acerto e seu próximo índice; o gerente devolve o menor acerto global e diz se a busca acabou.
- A cronometragem começa depois de um `MPI_Barrier` e termina quando o gerente recebe o último resultado. Usa o mesmo `clock_gettime` das outras versões.
- `-v` roda a busca sequencial no gerente, fora da região cronometrada, e compara acerto, índice e senha (e o total de tentativas, quando a senha não existe).

Medições: `python3 scripts/medir_desempenho_mpi.py --repeticoes 3` (grava `medicoes_comparativas_mpi.csv`).
