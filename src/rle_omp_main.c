/* Compression/décompression RLE avec OpenMP. */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

    if (o.threads > 0)
        omp_set_num_threads(o.threads);
    omp_sched_t type = omp_sched_static;
    if (strcmp(o.ordonnancement, "dynamic") == 0) type = omp_sched_dynamic;
    if (strcmp(o.ordonnancement, "guided") == 0)  type = omp_sched_guided;
    omp_set_schedule(type, o.chunk);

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

    /* Références (hors chronométrage) : un seul bloc, et le flux séquentiel. */
    FluxRLE un_bloc, ref;
    if (rle_compresser_seq(&img, img.hauteur, &un_bloc) != 0 ||
        rle_compresser_seq(&img, o.lignes_par_bloc, &ref) != 0) {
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

        double t0 = omp_get_wtime();
        if (rle_compresser_omp(&img, o.lignes_par_bloc, &flux) != 0) { ok = 0; break; }
        tc[k] = omp_get_wtime() - t0;

        t0 = omp_get_wtime();
        if (rle_decompresser_omp(&flux, &decomp) != 0) { ok = 0; break; }
        td[k] = omp_get_wtime() - t0;
    }

    int aller_retour = ok && image_egales(&img, &decomp);
    int identique = ok && flux.taille == ref.taille &&
                    memcmp(flux.donnees, ref.donnees, ref.taille) == 0;
    if (ok) {
        char detail[96];
        snprintf(detail, sizeof detail, "(%d threads, schedule %s", omp_get_max_threads(),
                 o.ordonnancement);
        if (o.chunk > 0)
            snprintf(detail + strlen(detail), sizeof detail - strlen(detail), ",%d", o.chunk);
        strcat(detail, ") ");
        rle_cli_bilan(&o, "OpenMP", detail, img.largeur, img.hauteur, flux.taille,
                      taille_un_bloc, tc, td, o.repetitions, aller_retour, identique);
    }

    rle_liberer(&flux);
    rle_liberer(&ref);
    image_detruire(&decomp);
    image_detruire(&img);
    free(tc);
    free(td);
    return (ok && aller_retour && identique) ? 0 : 2;
}
