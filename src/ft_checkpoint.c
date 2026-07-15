/* =============================================================================
 * ft_checkpoint.c
 * -----------------------------------------------------------------------------
 * Tolerancia a fallos en MPI: Checkpointing coordinado + Rollback Recovery.
 *
 * Qué demuestra este programa:
 *   1. Inicializa MPI con MPI_Init.
 *   2. Cada proceso realiza un cómputo simple (suma acumulada de un vector).
 *   3. Periódicamente toma un CHECKPOINT COORDINADO: todos los procesos se
 *      sincronizan con MPI_Barrier ANTES de escribir su estado local a disco,
 *      garantizando consistencia global (todos guardan la misma iteración).
 *   4. En una iteración predefinida, el proceso de rango 0 SIMULA UN FALLO
 *      abortando el programa con exit(). Al re-ejecutar, cada proceso detecta
 *      su archivo de checkpoint y hace ROLLBACK: recupera el estado y continúa
 *      desde la última iteración consistente en lugar de empezar de cero.
 *
 * Compilar:  mpicc -Wall -O2 -o ft_checkpoint src/ft_checkpoint.c
 * Ejecutar:  mpirun -np 3 ./ft_checkpoint
 * (Ejecutar dos veces: la 1ra corre hasta el fallo; la 2da recupera y termina.)
 * ===========================================================================*/

#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N              8      /* Tamaño del vector de trabajo                 */
#define TOTAL_ITERS    20     /* Iteraciones totales del cómputo              */
#define CKPT_INTERVAL  5      /* Cada cuántas iteraciones se hace checkpoint  */
#define FAIL_ITER      12     /* Iteración en la que el rango 0 simula fallo  */

/* -----------------------------------------------------------------------------
 * Estado crítico del proceso. Es EXACTAMENTE lo que se guarda y se recupera.
 * Contiene la iteración alcanzada, el acumulador y el vector de trabajo.
 * ---------------------------------------------------------------------------*/
typedef struct {
    int    iter;         /* Última iteración completada por este proceso      */
    double accumulator;  /* Resultado parcial acumulado                       */
    double vec[N];       /* Vector de datos sobre el que se opera             */
} state_t;

/* Devuelve el nombre del archivo de checkpoint propio de cada rango.
 * Cada proceso tiene su PROPIO archivo local (checkpoint no compartido). */
static void ckpt_filename(int rank, char *buf, size_t n) {
    snprintf(buf, n, "checkpoint_rank_%d.dat", rank);
}

/* -----------------------------------------------------------------------------
 * save_checkpoint: escribe el estado crítico a un archivo binario local.
 * Se llama SOLO después de un MPI_Barrier para que el checkpoint sea coordinado.
 * ---------------------------------------------------------------------------*/
static void save_checkpoint(int rank, const state_t *st) {
    char fname[64];
    ckpt_filename(rank, fname, sizeof(fname));

    FILE *f = fopen(fname, "wb");
    if (!f) {
        fprintf(stderr, "[rank %d] ERROR: no se pudo abrir %s\n", rank, fname);
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    fwrite(st, sizeof(state_t), 1, f);  /* Persistir la estructura completa */
    fclose(f);
    printf("[rank %d]  >> CHECKPOINT guardado en iter=%d (acc=%.1f)\n",
           rank, st->iter, st->accumulator);
    fflush(stdout);
}

/* -----------------------------------------------------------------------------
 * load_checkpoint: intenta recuperar el estado desde disco.
 * Devuelve 1 si había checkpoint (rollback), 0 si se arranca desde cero.
 * ---------------------------------------------------------------------------*/
static int load_checkpoint(int rank, state_t *st) {
    char fname[64];
    ckpt_filename(rank, fname, sizeof(fname));

    FILE *f = fopen(fname, "rb");
    if (!f) return 0;                    /* No existe -> primera ejecución    */

    size_t r = fread(st, sizeof(state_t), 1, f);
    fclose(f);
    if (r != 1) return 0;                /* Archivo corrupto -> desde cero    */

    printf("[rank %d]  << ROLLBACK: recuperado iter=%d (acc=%.1f)\n",
           rank, st->iter, st->accumulator);
    fflush(stdout);
    return 1;
}

int main(int argc, char **argv) {
    int rank, size;

    /* --- 1. Inicialización MPI --- */
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (size < 3 && rank == 0) {
        fprintf(stderr, "Este programa requiere al menos 3 procesos "
                        "(mpirun -np 3). Actual: %d\n", size);
    }

    state_t st;

    /* --- 2. Rollback: ¿existe checkpoint previo? --- */
    int recovered = load_checkpoint(rank, &st);

    if (!recovered) {
        /* No hay checkpoint: inicializar estado desde cero */
        st.iter = 0;
        st.accumulator = 0.0;
        for (int i = 0; i < N; i++)
            st.vec[i] = (double)(rank * 100 + i);  /* Datos por rango */
        printf("[rank %d]  Inicio desde CERO (sin checkpoint previo)\n", rank);
        fflush(stdout);
    }

    /* Sincronizar antes de comenzar el bucle: arranque coordinado */
    MPI_Barrier(MPI_COMM_WORLD);

    /* --- 3. Bucle de cómputo con checkpoints coordinados --- */
    for (int it = st.iter + 1; it <= TOTAL_ITERS; it++) {

        /* Cómputo simple: sumar el vector al acumulador (suma de vectores) */
        for (int i = 0; i < N; i++)
            st.accumulator += st.vec[i];
        st.iter = it;

        /* --- Checkpoint COORDINADO --- */
        if (it % CKPT_INTERVAL == 0) {
            /* Todos los procesos se detienen aquí hasta que TODOS lleguen.
             * Esto garantiza que el checkpoint global es consistente:
             * nadie guarda una iteración más avanzada que otro.            */
            MPI_Barrier(MPI_COMM_WORLD);
            save_checkpoint(rank, &st);
            MPI_Barrier(MPI_COMM_WORLD);  /* Barrera de salida del checkpoint */
        }

        /* --- 4. Simulación de fallo --- */
        if (it == FAIL_ITER && rank == 0 && !recovered) {
            printf("\n[rank %d]  !!! FALLO SIMULADO en iter=%d "
                   "-> abortando proceso (exit) !!!\n\n", rank, it);
            fflush(stdout);
            exit(42);   /* Aborta abruptamente; mpirun derriba el job entero */
        }
    }

    /* --- 5. Finalización correcta --- */
    printf("[rank %d]  COMPLETADO: iter=%d, resultado final acc=%.1f\n",
           rank, st.iter, st.accumulator);
    fflush(stdout);

    /* Limpieza: al terminar bien, eliminar el checkpoint propio */
    MPI_Barrier(MPI_COMM_WORLD);
    if (st.iter >= TOTAL_ITERS) {
        char fname[64];
        ckpt_filename(rank, fname, sizeof(fname));
        remove(fname);
    }

    MPI_Finalize();
    return 0;
}
