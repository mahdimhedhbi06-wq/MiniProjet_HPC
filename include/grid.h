#ifndef GRID_H
#define GRID_H

#include <stdlib.h>

/* Contenu possible d'une cellule. */
typedef enum {
    LIBRE,
    OBSTACLE,
    OCCUPE      /* occupée par un robot */
} TypeCellule;

/*
 * Grille n x n stockée dans un tableau 1D (plus rapide et plus simple
 * à communiquer avec MPI qu'un tableau 2D de pointeurs).
 * La cellule (x, y) est cases[x * n + y] ; x = ligne, y = colonne.
 */
typedef struct {
    int n;
    unsigned char *cases;
} Grille;

int  grille_creer(Grille *g, int n);   /* 0 si OK, -1 si manque de mémoire */
void grille_detruire(Grille *g);

static inline int grille_dans_limites(const Grille *g, int x, int y)
{
    return x >= 0 && x < g->n && y >= 0 && y < g->n;
}

static inline TypeCellule grille_lire(const Grille *g, int x, int y)
{
    return (TypeCellule)g->cases[(size_t)x * g->n + y];
}

static inline void grille_ecrire(Grille *g, int x, int y, TypeCellule t)
{
    g->cases[(size_t)x * g->n + y] = (unsigned char)t;
}

#endif
