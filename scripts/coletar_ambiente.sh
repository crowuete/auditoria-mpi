#!/usr/bin/env bash
# Trabalho de Programação Paralela - UEM / DIN
# Grupo: Caetano Vendrame Mantovani, Lucas de Oliveira Fratus, Victor Gabriel Leite da Costa
#
# Registra o ambiente em que as medicoes foram feitas (para a secao de
# metodologia do relatorio). Uso: bash scripts/coletar_ambiente.sh > ambiente.txt
echo "== data";            date -Iseconds
echo "== sistema";         uname -a; (grep PRETTY_NAME /etc/os-release 2>/dev/null || true)
echo "== processador";     lscpu | grep -E "Model name|^CPU\(s\)|Thread\(s\) per core|Core\(s\) per socket|Socket|CPU max MHz|CPU MHz|Hypervisor|L2|L3" || true
echo "== memoria";         free -h | head -2
echo "== compilador";      gcc --version | head -1
echo "== mpi";             mpirun --version | head -1
echo "== python";          python3 --version
