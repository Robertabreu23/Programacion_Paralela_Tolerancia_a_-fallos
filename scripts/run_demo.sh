#!/usr/bin/env bash
# -----------------------------------------------------------------------------
# Demostración completa: ejecuta el job dos veces.
#   Corrida 1 -> corre hasta el fallo simulado (deja checkpoints en disco).
#   Corrida 2 -> detecta los checkpoints, hace rollback y termina el cómputo.
# -----------------------------------------------------------------------------
set -u
cd "$(dirname "$0")/.."

NP=${1:-3}   # Número de procesos (por defecto 3)

echo "########  Limpiando checkpoints previos  ########"
rm -f checkpoint_rank_*.dat

echo ""
echo "########  CORRIDA 1: ejecución normal hasta el FALLO  ########"
mpirun --oversubscribe -np "$NP" ./ft_checkpoint
echo "(La corrida 1 aborta por diseño: el rango 0 simula un fallo.)"

echo ""
echo "########  Checkpoints presentes tras el fallo  ########"
ls -la checkpoint_rank_*.dat

echo ""
echo "########  CORRIDA 2: ROLLBACK y recuperación  ########"
mpirun --oversubscribe -np "$NP" ./ft_checkpoint

echo ""
echo "########  FIN: el cómputo se completó tras recuperarse del fallo  ########"
