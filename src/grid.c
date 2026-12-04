#include "grid.h"

int grille_creer(Grille *g, int n)
{
    g->n = n;
    /* calloc remplit avec des zéros, et LIBRE vaut 0 : toute la grille est libre. */
    g->cases = calloc((size_t)n * (size_t)n, sizeof(unsigned char));
    return g->cases == NULL ? -1 : 0;
}

void grille_detruire(Grille *g)
{
    free(g->cases);
    g->cases = NULL;
    g->n = 0;
}
