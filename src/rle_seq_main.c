/* Compression/décompression RLE SÉQUENTIELLE (référence pour les mesures). */
#include <stdio.h>
#include <stdlib.h>

#include "image.h"
#include "rle.h"
#include "rle_cli.h"
#include "utils.h"

int main(int argc, char **argv)
{
    OptionsRLE o;
    int r = rle_cli_lire(argc, argv, &o);
    if (r != 0)
        return r > 0 ? 0 : 1;

    Image img;
    if (o.entree_pgm != NULL) {
        if (pgm_lire(o.entree_pgm, &img) != 0) {
            fprintf(stderr, "Erreur : lecture de '%s' impossible\n", o.entree_pgm);
            return 1;
        }
    } else {
        if (image_creer(&img, o.largeur, o.hauteur) != 0) {
            fprintf(stderr, "Erreur : memoire insuffisante\n");
            return 1;
        }
        image_generer(&img, o.graine);
    }
    if (o.sortie_pgm != NULL && pgm_ecrire(o.sortie_pgm, &img) != 0)
        fprintf(stderr, "Avertissement : ecriture de '%s' impossible\n", o.sortie_pgm);

    /* Référence "un seul bloc" : mesure la perte due au découpage (hors chronométrage). */
    FluxRLE un_bloc;
    if (rle_compresser_seq(&img, img.hauteur, &un_bloc) != 0) {
        fprintf(stderr, "Erreur de compression\n");
        return 1;
    }
    size_t taille_un_bloc = un_bloc.taille;
    rle_liberer(&un_bloc);

    double *tc = malloc((size_t)o.repetitions * sizeof(double));
    double *td = malloc((size_t)o.repetitions * sizeof(double));
    if (tc == NULL || td == NULL)
        return 1;

    FluxRLE flux = {0};
    Image decomp = {0};
    int ok = 1;
    for (int k = 0; k < o.repetitions; k++) {
        rle_liberer(&flux);
        image_detruire(&decomp);

        double t0 = temps_actuel();
        if (rle_compresser_seq(&img, o.lignes_par_bloc, &flux) != 0) { ok = 0; break; }
        tc[k] = temps_actuel() - t0;

        t0 = temps_actuel();
        if (rle_decompresser_seq(&flux, &decomp) != 0) { ok = 0; break; }
        td[k] = temps_actuel() - t0;
    }

    int aller_retour = ok && image_egales(&img, &decomp);
    if (ok)
        rle_cli_bilan(&o, "sequentiel", "", img.largeur, img.hauteur, flux.taille,
                      taille_un_bloc, tc, td, o.repetitions, aller_retour, -1);

    rle_liberer(&flux);
    image_detruire(&decomp);
    image_detruire(&img);
    free(tc);
    free(td);
    return (ok && aller_retour) ? 0 : 2;
}
