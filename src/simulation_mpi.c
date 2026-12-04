/*
 * Simulation avec MPI : le robot-chef (rang 0).
 *
 * Chaque processus possède une copie complète de la grille et des robots
 * (déterministe : tous créent le même scénario avec la même graine). Les robots
 * sont répartis en groupes contigus : le processus r s'occupe des robots [a, b[.
 *
 * Une itération (pipeline de l'énoncé) :
 *   1. calcul local      chaque processus propose des cases pour SES robots
 *   2. collecte          MPI_Gatherv : le chef reçoit toutes les propositions
 *   3. validation        le chef applique les règles (conflits, échanges...)
 *   4. diffusion         MPI_Bcast : le chef envoie les positions validées
 *   5. mise à jour       chacun applique la même mise à jour sur sa copie
 *                        (calcul identique et déterministe : pas besoin d'échange)
 *
 * MPI_Gatherv (et non Gather) car le nombre de robots n'est pas toujours un
 * multiple du nombre de processus : les groupes n'ont pas tous la même taille.
 * Le rang 0 fait à la fois partie des "calculateurs" et le chef.
 */
#include <stdio.h>
#include <stdlib.h>

#define USE_MPI
#include "rle.h"                 /* rle_plage_blocs : répartition contiguë équilibrée */
#include "simulation_par.h"

static void abandonner_si(int cond, MPI_Comm comm, const char *message)
{
    if (cond) {
        fprintf(stderr, "Erreur simulation MPI : %s\n", message);
        MPI_Abort(comm, 1);
    }
}

int sim_executer_mpi(const Config *cfg, Grille *g, Robot *robots, Resultat *res, MPI_Comm comm)
{
    int rang, p;
    MPI_Comm_rank(comm, &rang);
    MPI_Comm_size(comm, &p);
    int nb = cfg->nb_robots;

    /* Mon groupe de robots, et le plan de la collecte (2 entiers par robot : x et y). */
    int *nb_ent = malloc((size_t)p * sizeof(int));
    int *dep_ent = malloc((size_t)p * sizeof(int));
    int a = 0, b = 0;
    for (int r = 0; r < p; r++) {
        int ra, rb;
        rle_plage_blocs(nb, p, r, &ra, &rb);
        nb_ent[r] = 2 * (rb - ra);
        dep_ent[r] = 2 * ra;
        if (r == rang) { a = ra; b = rb; }
    }

    int *px = malloc((size_t)nb * sizeof(int));
    int *py = malloc((size_t)nb * sizeof(int));
    int *mes_props = malloc((size_t)(2 * (b - a) + 1) * sizeof(int));
    int *toutes = malloc((size_t)(2 * nb) * sizeof(int));
    abandonner_si(!nb_ent || !dep_ent || !px || !py || !mes_props || !toutes, comm, "mémoire insuffisante");

    Validation v = {0, NULL, NULL};
    if (rang == 0)                              /* seul le chef valide : seul lui a besoin des tableaux */
        abandonner_si(validation_creer(&v, cfg->n) != 0, comm, "mémoire insuffisante (validation)");

    int afficher = cfg->affichage && rang == 0;
    if (afficher)
        sim_afficher(g, robots, nb, 0);

    MPI_Barrier(comm);
    double debut = MPI_Wtime();

    int it;
    for (it = 0; it < cfg->nb_iterations; it++) {
        sim_compter(robots, nb, res);
        if (res->en_route == 0)                 /* même état partout : tous s'arrêtent ensemble */
            break;

        /* 1. Calcul local : propositions pour MES robots seulement. */
        sim_phase_proposition_plage(g, robots, a, b, px, py);
        for (int i = a; i < b; i++) {
            mes_props[2 * (i - a)] = px[i];
            mes_props[2 * (i - a) + 1] = py[i];
        }

        /* 2. Collecte chez le chef. */
        MPI_Gatherv(mes_props, 2 * (b - a), MPI_INT,
                    toutes, nb_ent, dep_ent, MPI_INT, 0, comm);

        /* 3. Validation par le chef. */
        if (rang == 0) {
            for (int i = 0; i < nb; i++) {
                px[i] = toutes[2 * i];
                py[i] = toutes[2 * i + 1];
            }
            sim_validation(robots, nb, px, py, &v);
            for (int i = 0; i < nb; i++) {
                toutes[2 * i] = px[i];
                toutes[2 * i + 1] = py[i];
            }
        }

        /* 4. Diffusion des positions validées à tous. */
        MPI_Bcast(toutes, 2 * nb, MPI_INT, 0, comm);
        for (int i = 0; i < nb; i++) {
            px[i] = toutes[2 * i];
            py[i] = toutes[2 * i + 1];
        }

        /* 5. Mise à jour identique sur chaque copie. */
        sim_appliquer(g, robots, nb, px, py, cfg->seuil_blocage, it + 1);
        if (afficher)
            sim_afficher(g, robots, nb, it + 1);
    }

    MPI_Barrier(comm);
    res->temps = MPI_Wtime() - debut;
    res->iterations = it;
    sim_compter(robots, nb, res);

    if (rang == 0)
        validation_detruire(&v);
    free(nb_ent); free(dep_ent); free(px); free(py); free(mes_props); free(toutes);
    return 0;
}
