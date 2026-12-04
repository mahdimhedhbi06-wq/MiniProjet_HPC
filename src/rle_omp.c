/*
 * RLE parallèle avec OpenMP.
 *
 * Idée : les blocs sont indépendants, donc on les compresse en parallèle.
 * Problème : la taille compressée d'un bloc n'est connue qu'APRÈS l'avoir
 * compressé, donc on ne sait pas où l'écrire dans le flux final.
 * Solution en 3 temps :
 *   1. (parallèle)  chaque bloc est compressé dans SA zone de travail ;
 *   2. (séquentiel) somme préfixe des tailles -> position de chaque bloc
 *                   (nb blocs petit : cela ne coûte presque rien) ;
 *   3. (parallèle)  chaque bloc est copié à sa place dans le flux final.
 *
 * Le résultat est identique au séquentiel, quel que soit le nombre de threads.
 * L'ordonnancement se choisit à l'exécution : omp_set_schedule() ou OMP_SCHEDULE.
 */
#include <stdlib.h>
#include <string.h>

#include "rle.h"

int rle_compresser_omp(const Image *img, int lignes_par_bloc, FluxRLE *sortie)
{
    sortie->donnees = NULL;
    sortie->taille = 0;
    if (lignes_par_bloc < 1)
        return -1;
    int w = img->largeur, h = img->hauteur;
    int lpb = lignes_par_bloc < h ? lignes_par_bloc : h;
    int nb = rle_nb_blocs(h, lpb);

    size_t pas = 2 * (size_t)lpb * (size_t)w;
    uint8_t *travail = malloc((size_t)nb * pas);
    uint32_t *brut = malloc((size_t)nb * sizeof(uint32_t));
    uint32_t *comp = malloc((size_t)nb * sizeof(uint32_t));
    size_t *offsets = malloc((size_t)nb * sizeof(size_t));
    int code = -1;

    if (travail && brut && comp && offsets) {
        /* 1. Compression des blocs. schedule(runtime) : réglé depuis l'extérieur. */
        #pragma omp parallel for schedule(runtime)
        for (int b = 0; b < nb; b++) {
            size_t n = (size_t)rle_lignes_du_bloc(h, lpb, b) * (size_t)w;
            brut[b] = (uint32_t)n;
            comp[b] = (uint32_t)rle_encoder_bloc(img->pixels + (size_t)b * lpb * w,
                                                 n, travail + (size_t)b * pas);
        }

        /* 2. Positions dans le flux final (séquentiel) + en-tête. */
        if (rle_preparer_flux(w, h, lpb, nb, brut, comp, sortie, offsets) == 0) {
            /* 3. Copie parallèle : chaque bloc écrit dans une zone qui lui est propre,
             *    donc aucune synchronisation n'est nécessaire. */
            #pragma omp parallel for schedule(static)
            for (int b = 0; b < nb; b++)
                memcpy(sortie->donnees + offsets[b], travail + (size_t)b * pas, comp[b]);
            code = 0;
        }
    }
    free(travail);
    free(brut);
    free(comp);
    free(offsets);
    return code;
}

int rle_decompresser_omp(const FluxRLE *flux, Image *img)
{
    EnteteRLE e;
    if (rle_lire_entete(flux, &e) != 0)
        return -1;
    if (image_creer(img, e.largeur, e.hauteur) != 0) {
        rle_liberer_entete(&e);
        return -1;
    }

    size_t *offsets = malloc(((size_t)e.nb_blocs + 1) * sizeof(size_t));
    int erreur = 1;
    if (offsets) {
        rle_prefixe(e.comp, e.nb_blocs, offsets);
        erreur = 0;
        /* Les tailles brutes sont dans l'en-tête : chaque bloc sait où écrire. */
        #pragma omp parallel for schedule(runtime) reduction(|:erreur)
        for (int b = 0; b < e.nb_blocs; b++) {
            erreur |= rle_decoder_bloc(flux->donnees + e.debut_donnees + offsets[b], e.comp[b],
                                       img->pixels + (size_t)b * e.lignes_par_bloc * e.largeur,
                                       e.brut[b]) != 0;
        }
    }
    free(offsets);
    rle_liberer_entete(&e);
    if (erreur)
        image_detruire(img);
    return erreur ? -1 : 0;
}
