/*
 * Compression/décompression RLE avec MPI.
 * Lancer :  mpirun -np 4 ./rle_mpi [options]
 *
 * Seul le rang 0 génère l'image, affiche et vérifie les résultats.
 */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "image.h"
#include "rle.h"
#include "rle_cli.h"
#include "rle_mpi.h"

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rang, p;
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);
    MPI_Comm_size(MPI_COMM_WORLD, &p);

    OptionsRLE o;
    int r = rle_cli_lire(argc, argv, &o);       /* tous les rangs lisent les mêmes options */
    if (r != 0) {
        MPI_Finalize();
        return r > 0 ? 0 : 1;
    }

    Image img = {0};
    FluxRLE ref = {0};
    size_t taille_un_bloc = 0;
    int erreur = 0;
    if (rang == 0) {
        if (o.entree_pgm != NULL) {
            erreur = pgm_lire(o.entree_pgm, &img) != 0;
        } else {
            erreur = image_creer(&img, o.largeur, o.hauteur) != 0;
            if (!erreur)
                image_generer(&img, o.graine);
        }
        if (erreur) {
            fprintf(stderr, "Erreur : image impossible a obtenir\n");
        } else {
            if (o.sortie_pgm != NULL)
                pgm_ecrire(o.sortie_pgm, &img);
            FluxRLE un_bloc;
            erreur = rle_compresser_seq(&img, img.hauteur, &un_bloc) != 0 ||
                     rle_compresser_seq(&img, o.lignes_par_bloc, &ref) != 0;
            if (!erreur) {
                taille_un_bloc = un_bloc.taille;
                rle_liberer(&un_bloc);
            }
        }
    }
    MPI_Bcast(&erreur, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (erreur) {
        MPI_Finalize();
        return 1;
    }

    double *tc = malloc((size_t)o.repetitions * sizeof(double));
    double *td = malloc((size_t)o.repetitions * sizeof(double));
    if (tc == NULL || td == NULL)
        MPI_Abort(MPI_COMM_WORLD, 1);

    FluxRLE flux = {0};
    Image decomp = {0};
    int ok = 1;
    for (int k = 0; k < o.repetitions && ok; k++) {
        if (rang == 0) {
            rle_liberer(&flux);
            image_detruire(&decomp);
        }

        /* Les barrières font que le temps mesuré est celui du processus le plus lent. */
        MPI_Barrier(MPI_COMM_WORLD);
        double t0 = MPI_Wtime();
        ok = rle_compresser_mpi(&img, o.lignes_par_bloc, &flux, MPI_COMM_WORLD) == 0;
        MPI_Barrier(MPI_COMM_WORLD);
        tc[k] = MPI_Wtime() - t0;

        MPI_Barrier(MPI_COMM_WORLD);
        t0 = MPI_Wtime();
        ok = ok && rle_decompresser_mpi(&flux, &decomp, MPI_COMM_WORLD) == 0;
        MPI_Barrier(MPI_COMM_WORLD);
        td[k] = MPI_Wtime() - t0;
    }

    int code = 0;
    if (rang == 0) {
        if (!ok) {
            fprintf(stderr, "Erreur pendant la compression ou la decompression\n");
            code = 2;
        } else {
            int aller_retour = image_egales(&img, &decomp);
            int identique = flux.taille == ref.taille &&
                            memcmp(flux.donnees, ref.donnees, ref.taille) == 0;
            char detail[48];
            snprintf(detail, sizeof detail, "(%d processus) ", p);
            rle_cli_bilan(&o, "MPI", detail, img.largeur, img.hauteur, flux.taille,
                          taille_un_bloc, tc, td, o.repetitions, aller_retour, identique);
            if (!aller_retour || !identique)
                code = 2;
        }
        rle_liberer(&flux);
        rle_liberer(&ref);
        image_detruire(&decomp);
        image_detruire(&img);
    }
    free(tc);
    free(td);
    MPI_Finalize();
    return code;
}
