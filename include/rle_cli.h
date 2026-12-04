#ifndef RLE_CLI_H
#define RLE_CLI_H

#include <stddef.h>

/* Options communes aux programmes rle_seq, rle_openmp et rle_mpi. */
typedef struct {
    int largeur;
    int hauteur;
    int lignes_par_bloc;
    unsigned int graine;
    int repetitions;          /* nombre d'exécutions mesurées (>= 5 pour un rapport) */
    int threads;              /* OpenMP : 0 = valeur par défaut                      */
    char ordonnancement[16];  /* OpenMP : static, dynamic ou guided                  */
    int chunk;                /* OpenMP : taille de chunk, 0 = défaut                */
    const char *entree_pgm;   /* si non NULL : lire cette image au lieu d'en générer */
    const char *sortie_pgm;   /* si non NULL : enregistrer l'image utilisée          */
} OptionsRLE;

/* Retourne 0 si OK, 1 si l'aide a été affichée, -1 si erreur. */
int rle_cli_lire(int argc, char **argv, OptionsRLE *o);

/* Affiche le bilan. 'identique_seq' vaut -1 s'il n'y a pas de comparaison. */
void rle_cli_bilan(const OptionsRLE *o, const char *mode, const char *detail,
                   int largeur, int hauteur, size_t taille_comp, size_t taille_un_bloc,
                   const double *t_comp, const double *t_decomp, int n,
                   int aller_retour_ok, int identique_seq);

#endif
