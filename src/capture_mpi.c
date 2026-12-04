#include "capture_mpi.h"

#include <stdio.h>
#include <stdlib.h>

int capture_executer_mpi(const Config *cfg, const Robot *robots, int nb,
                         BilanImages *b, MPI_Comm comm)
{
    int rang, p;
    MPI_Comm_rank(comm, &rang);
    MPI_Comm_size(comm, &p);

    int *ordre = malloc((size_t)nb * sizeof(int));
    if (ordre == NULL) {
        fprintf(stderr, "Erreur capture MPI : mémoire insuffisante\n");
        MPI_Abort(comm, 1);
    }
    int m = capture_ordre_arrivee(robots, nb, ordre);

    /* Mes images : k = rang, rang + p, rang + 2p, ... Pas de communication
     * pendant le calcul : chaque processus connaît déjà les robots arrivés. */
    uint64_t local[4] = {0, 0, 0, 0};          /* octets bruts, compressés, empreinte, erreurs */
    MPI_Barrier(comm);
    double debut = MPI_Wtime();
    for (int k = rang; k < m; k += p) {
        uint64_t brut, comp, emp;
        if (capture_traiter(cfg, robots[ordre[k]].id, &brut, &comp, &emp) == 0) {
            local[0] += brut;
            local[1] += comp;
            local[2] += emp;
        } else {
            local[3]++;
        }
    }

    /* Le rang 0 additionne les résultats partiels de tous les processus. */
    uint64_t total[4] = {0, 0, 0, 0};
    MPI_Reduce(local, total, 4, MPI_UINT64_T, MPI_SUM, 0, comm);
    MPI_Barrier(comm);
    b->temps = MPI_Wtime() - debut;

    b->nb_images = m;
    b->octets_bruts = total[0];
    b->octets_comp = total[1];
    b->empreinte = total[2];
    b->erreurs = (int)total[3];
    free(ordre);
    return 0;
}
