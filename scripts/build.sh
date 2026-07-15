#!/usr/bin/env bash
# Compila el prototipo de tolerancia a fallos MPI.
set -e
cd "$(dirname "$0")/.."
mpicc -Wall -O2 -o ft_checkpoint src/ft_checkpoint.c
echo "[build] Compilado -> ./ft_checkpoint"
