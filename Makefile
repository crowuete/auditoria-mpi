CC     = gcc
CFLAGS = -std=c99 -O2 -Wall -Wextra -pedantic

SRC = src
BIN = bin

MODULOS = $(SRC)/sha256.c $(SRC)/espaco_busca.c $(SRC)/entrada.c $(SRC)/busca_seq.c $(SRC)/tempo.c
CABECALHOS = $(wildcard $(SRC)/*.h)

.PHONY: all teste teste-mpi dados clean

MPICC    = mpicc
MPIRUN   = mpirun --oversubscribe
PROCESSOS_TESTE = 1 2 3 4 5 8 16

all: $(BIN)/forca_seq $(BIN)/teste_unitario $(BIN)/forca_mpi $(BIN)/teste_mpi

$(BIN):
	mkdir -p $(BIN)

$(BIN)/forca_seq: $(SRC)/main_seq.c $(MODULOS) $(CABECALHOS) | $(BIN)
	$(CC) $(CFLAGS) -o $@ $(SRC)/main_seq.c $(MODULOS)

$(BIN)/teste_unitario: testes/teste_unitario.c $(MODULOS) $(CABECALHOS) | $(BIN)
	$(CC) $(CFLAGS) -o $@ testes/teste_unitario.c $(MODULOS)

$(BIN)/forca_mpi: $(SRC)/main_mpi.c $(SRC)/busca_mpi.c $(MODULOS) $(CABECALHOS) | $(BIN)
	$(MPICC) $(CFLAGS) -o $@ $(SRC)/main_mpi.c $(SRC)/busca_mpi.c $(MODULOS)

$(BIN)/teste_mpi: testes/teste_mpi.c $(SRC)/busca_mpi.c $(MODULOS) $(CABECALHOS) | $(BIN)
	$(MPICC) $(CFLAGS) -DCANDIDATAS_POR_RODADA=50u -o $@ testes/teste_mpi.c $(SRC)/busca_mpi.c $(MODULOS)

teste-mpi: $(BIN)/teste_mpi $(BIN)/forca_mpi
	for np in $(PROCESSOS_TESTE); do $(MPIRUN) -np $$np ./$(BIN)/teste_mpi || exit 1; done
	$(MPIRUN) -np 4 ./$(BIN)/forca_mpi -e dados/vazamento.txt -u carla -n 5 -v
	$(MPIRUN) -np 3 ./$(BIN)/forca_mpi -e dados/vazamento.txt -u auditoria -n 4 -v

teste: $(BIN)/teste_unitario
	./$(BIN)/teste_unitario
	bash testes/comparar_com_sha256sum.sh 2000

dados:
	bash scripts/gerar_entrada.sh dados/vazamento.txt \
		ana java \
		bruno aaaaa \
		carla senha \
		diego zzzzz \
		elisa thread \
		gabriela uem26 \
		henrique cc2026 \
		iris UEM1 \
		auditoria '!fora-do-alfabeto!'

clean:
	rm -rf $(BIN)
