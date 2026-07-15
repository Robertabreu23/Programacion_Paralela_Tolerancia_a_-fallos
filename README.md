# Tolerancia a Fallos en MPI — Checkpoint Coordinado y Rollback Recovery

Prototipo en C + MPI que toma **checkpoints coordinados** del estado de varios
procesos y, tras un **fallo simulado**, realiza **rollback recovery** para
reanudar el cómputo desde la última iteración consistente.

## Estructura

```
mpi-ft/
├── src/ft_checkpoint.c        Código fuente MPI (comentado línea por línea)
├── scripts/build.sh           Compila el prototipo
├── scripts/run_demo.sh        Demo: corre hasta el fallo y luego recupera
├── checkpoint_example/        Checkpoints binarios de ejemplo (iter=10)
└── README.md
```

## Requisitos

- Un compilador MPI (OpenMPI o MPICH): `mpicc`, `mpirun`.
  - Ubuntu/Debian: `sudo apt-get install -y openmpi-bin libopenmpi-dev`

## Compilar

```bash
bash scripts/build.sh
# equivale a:
mpicc -Wall -O2 -o ft_checkpoint src/ft_checkpoint.c
```

## Ejecutar y simular el fallo

El programa se ejecuta **dos veces**. La primera corrida aborta por diseño
(el rango 0 llama a `exit()` en la iteración 12, después del checkpoint de la
iteración 10). La segunda corrida detecta los checkpoints y recupera.

```bash
# Opción automática (recomendada):
bash scripts/run_demo.sh 3

# Opción manual:
mpirun --oversubscribe -np 3 ./ft_checkpoint   # Corrida 1: corre hasta el fallo
mpirun --oversubscribe -np 3 ./ft_checkpoint   # Corrida 2: rollback + completa
```

> En contenedores como root, añadir `--allow-run-as-root` a `mpirun`.

## Parámetros ajustables (en `src/ft_checkpoint.c`)

| Constante        | Significado                              | Valor |
|------------------|------------------------------------------|-------|
| `N`              | Tamaño del vector de trabajo             | 8     |
| `TOTAL_ITERS`    | Iteraciones totales                      | 20    |
| `CKPT_INTERVAL`  | Frecuencia de checkpoint                 | 5     |
| `FAIL_ITER`      | Iteración donde el rango 0 falla         | 12    |

## Cómo se garantiza la consistencia global

Antes de escribir cada checkpoint, **todos** los procesos ejecutan
`MPI_Barrier`. Así ninguno persiste una iteración más avanzada que otro: el
conjunto de checkpoints en disco corresponde siempre a la **misma** iteración
global (una *línea de recuperación* consistente). Al recuperar, todos los
procesos vuelven exactamente a esa línea.

## Limpieza

Al completar el cómputo con éxito, cada proceso elimina su propio archivo de
checkpoint. Para reiniciar la demo desde cero: `rm -f checkpoint_rank_*.dat`.
