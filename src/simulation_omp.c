/*
 * Simulation avec OpenMP.
 *
 * Choix de conception :
 *  - Phase 1 (proposition)  : parallèle (#pragma omp for). Chaque robot lit la
 *    grille sans la modifier et écrit dans sa propre case de px/py : aucune
 *    écriture partagée, donc aucune synchronisation nécessaire.
 *  - Phase 2 (validation)   : SÉQUENTIELLE (#pragma omp single). Les règles font
 *    interagir les robots entre eux (qui gagne une case ? qui échange ?) et on
 *    répète jusqu'à stabilité : la paralléliser demanderait des verrous ou des
 *    opérations atomiques sur les cases, pour un travail qui reste en O(nb).
 *  - Phase 3 (mise à jour)  : séquentielle, dans le même 'single'. Elle est courte
 *    et écrit dans la grille partagée.
 *  - Une SEULE région parallèle englobe toute la boucle : on crée l'équipe de
 *    threads une fois, pas à chaque itération. Les barrières implicites de 'for'
 *    et de 'single' séparent les trois phases.
 */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>

#include "simulation_par.h"

int sim_executer_omp(const Config *cfg, Grille *g, Robot *robots, Resultat *res)
{
    int nb = cfg->nb_robots;
    int *px = malloc((size_t)nb * sizeof(int));
    int *py = malloc((size_t)nb * sizeof(int));
    Validation v;
    if (px == NULL || py == NULL || validation_creer(&v, cfg->n) != 0) {
        free(px);
        free(py);
        fprintf(stderr, "Erreur : mémoire insuffisante\n");
        return -1;
    }

    int afficher = cfg->affichage;
    int continuer = 1;
    int faites = 0;
    double debut = omp_get_wtime();

    if (afficher)
        sim_afficher(g, robots, nb, 0);

    #pragma omp parallel
    {
        for (int it = 0; it < cfg->nb_iterations; it++) {
            #pragma omp single
            {
                sim_compter(robots, nb, res);
                continuer = res->en_route > 0;
            }                                   /* barrière : tous voient 'continuer' */
            if (!continuer)
                break;                          /* tous les threads sortent ensemble */

            #pragma omp for schedule(static)
            for (int i = 0; i < nb; i++)
                sim_proposer_un(g, &robots[i], &px[i], &py[i]);
                                                /* barrière : toutes les propositions sont prêtes */

            #pragma omp single
            {
                sim_validation(robots, nb, px, py, &v);
                sim_appliquer(g, robots, nb, px, py, cfg->seuil_blocage, it + 1);
                faites++;
                if (afficher)
                    sim_afficher(g, robots, nb, it + 1);
            }                                   /* barrière : la grille est à jour */
        }
    }

    res->temps = omp_get_wtime() - debut;
    res->iterations = faites;
    sim_compter(robots, nb, res);

    validation_detruire(&v);
    free(px);
    free(py);
    return 0;
}
