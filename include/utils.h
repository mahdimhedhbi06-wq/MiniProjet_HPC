#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>

/*
 * Générateur pseudo-aléatoire (xorshift32).
 * On n'utilise PAS rand() : son résultat dépend de la machine.
 * Avec ce générateur, la même graine donne toujours le même scénario,
 * donc les versions séquentielle, OpenMP et MPI partent du même point.
 */
typedef struct {
    uint32_t etat;
} Alea;

void     alea_init(Alea *a, uint32_t graine);
uint32_t alea_suivant(Alea *a);
int      alea_entier(Alea *a, int borne);   /* entier dans [0, borne[ */

/* Temps écoulé en secondes (horloge monotone), pour mesurer les durées. */
double temps_actuel(void);

/* Moyenne et écart-type (échantillon, n-1) d'une série de n mesures. */
void stats_calculer(const double *valeurs, int n, double *moyenne, double *ecart_type);

#endif
