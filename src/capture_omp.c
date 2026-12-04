/*
 * Capture + compression des images avec OpenMP.
 *
 * La boucle porte sur les robots arrivés, dans l'ordre d'arrivée. Chaque robot
 * écrit ses résultats dans SA case des tableaux : aucune synchronisation.
 * schedule(runtime) : l'ordonnancement (static / dynamic / guided) se choisit à
 * l'exécution, ce qui permet de comparer les stratégies sans recompiler.
 */
#include <omp.h>
#include <stdlib.h>

#include "capture.h"

int capture_executer_omp(const Config *cfg, const Robot *robots, int nb, BilanImages *b)
{
    int *ordre = malloc((size_t)nb * sizeof(int));
    uint64_t *tab = malloc(3 * (size_t)nb * sizeof(uint64_t));
    if (ordre == NULL || tab == NULL) {
        free(ordre);
        free(tab);
        return -1;
    }
    int m = capture_ordre_arrivee(robots, nb, ordre);
    uint64_t *bruts = tab, *comps = tab + nb, *emp = tab + 2 * (size_t)nb;

    int erreurs = 0;
    double debut = omp_get_wtime();
    #pragma omp parallel for schedule(runtime) reduction(+:erreurs)
    for (int k = 0; k < m; k++)
        erreurs += capture_traiter(cfg, robots[ordre[k]].id, &bruts[k], &comps[k], &emp[k]) != 0;
    b->temps = omp_get_wtime() - debut;
    b->erreurs = erreurs;

    capture_cumuler(b, m, bruts, comps, emp);
    free(ordre);
    free(tab);
    return erreurs == 0 ? 0 : -1;
}
