/*
 * Version MPI : simulation avec robot-chef (bonus) + captures d'images réparties
 * entre les processus.
 *
 * Usage : mpirun -np 4 ./main_mpi [--config fichier] [--quiet] [--no-images] [--verify]
 *
 * Le rang 0 lit la configuration et la diffuse (MPI_Bcast) ; ensuite chaque
 * processus crée le même scénario (même graine) : pas besoin d'envoyer la grille.
 * La compression RLE par blocs avec MPI_Scatterv / MPI_Gatherv est dans rle_mpi.c
 * (programme ./rle_mpi).
 */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

#define USE_MPI
#include "capture_mpi.h"
#include "sim_cli.h"
#include "simulation_par.h"

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rang, p;
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);
    MPI_Comm_size(MPI_COMM_WORLD, &p);

    OptionsSim o;
    int r = sim_cli_lire(argc, argv, &o, 0);       /* tous les rangs lisent les mêmes options */
    if (r != 0) {
        MPI_Finalize();
        return r > 0 ? 0 : 1;
    }

    /* Le rang 0 lit et valide la configuration, puis la diffuse. */
    Config cfg;
    int erreur = 0;
    if (rang == 0)
        erreur = sim_cli_config(&o, &cfg) != 0;
    MPI_Bcast(&erreur, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (erreur) {
        MPI_Finalize();
        return 1;
    }
    MPI_Bcast(&cfg, (int)sizeof cfg, MPI_BYTE, 0, MPI_COMM_WORLD);

    Grille grille;
    Robot *robots;
    if (sim_cli_monde(&cfg, &grille, &robots) != 0)
        MPI_Abort(MPI_COMM_WORLD, 1);

    if (rang == 0) {
        char detail[48];
        snprintf(detail, sizeof detail, "MPI (%d processus, robot-chef = rang 0) ", p);
        sim_cli_entete("", detail, &cfg);
    }

    Resultat res;
    BilanImages img = {0};
    int code = 0;
    sim_executer_mpi(&cfg, &grille, robots, &res, MPI_COMM_WORLD);
    if (cfg.images) {
        capture_executer_mpi(&cfg, robots, cfg.nb_robots, &img, MPI_COMM_WORLD);
        if (img.erreurs != 0)
            code = 2;
    }

    if (rang == 0)
        sim_cli_bilan(&cfg, robots, &res, &img);

    grille_detruire(&grille);
    free(robots);
    MPI_Finalize();
    return code;
}
