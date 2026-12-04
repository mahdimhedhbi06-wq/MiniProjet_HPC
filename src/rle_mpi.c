/*
 * RLE parallèle avec MPI.
 *
 * Les blocs sont répartis par groupes contigus entre les processus (pas un
 * processus par bloc) : le rang r reçoit les blocs [b0, b1[, donc un paquet
 * de lignes consécutives de l'image.
 *
 * COMPRESSION                                      fonction MPI utilisée
 *   1. le rang 0 annonce largeur / hauteur / bloc   MPI_Bcast
 *   2. le rang 0 distribue les lignes               MPI_Scatterv  (tailles différentes
 *                                                    quand nb_blocs % p != 0)
 *   3. chacun compresse ses blocs (calcul local, sans communication)
 *   4. le rang 0 apprend la taille de chaque bloc   MPI_Gatherv   (nb de blocs variable)
 *   5. le rang 0 calcule les positions (somme préfixe) et écrit l'en-tête
 *   6. le rang 0 récupère les octets compressés     MPI_Gatherv   (taille variable !
 *                                                    on connaît les tailles grâce à 4)
 *
 * DÉCOMPRESSION
 *   1. le rang 0 lit l'en-tête et l'annonce         MPI_Bcast (x3)
 *   2. le rang 0 distribue les octets compressés    MPI_Scatterv
 *   3. chacun décompresse ses blocs
 *   4. on vérifie que personne n'a rencontré d'erreur   MPI_Allreduce
 *   5. le rang 0 récupère les lignes décompressées  MPI_Gatherv
 */
#include "rle_mpi.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Arrête tout le programme MPI si 'cond' est vrai (évite un blocage : si un
 * seul processus quittait, les autres attendraient indéfiniment). */
static void abandonner_si(int cond, MPI_Comm comm, const char *message)
{
    if (cond) {
        fprintf(stderr, "Erreur RLE/MPI : %s\n", message);
        MPI_Abort(comm, 1);
    }
}

static void *reserver(size_t octets, MPI_Comm comm)
{
    void *p = malloc(octets > 0 ? octets : 1);
    abandonner_si(p == NULL, comm, "mémoire insuffisante");
    return p;
}

/* Les compteurs MPI sont des 'int' : on vérifie qu'on ne déborde pas. */
static int vers_int(size_t v, MPI_Comm comm)
{
    abandonner_si(v > (size_t)INT_MAX, comm, "données trop grandes pour un compteur MPI");
    return (int)v;
}

/* Nombre de lignes avant le bloc b (borné à la hauteur). */
static size_t lignes_avant(int h, int lpb, int b)
{
    size_t l = (size_t)b * (size_t)lpb;
    return l < (size_t)h ? l : (size_t)h;
}

/* ============================  Compression  ============================ */

int rle_compresser_mpi(const Image *img, int lignes_par_bloc, FluxRLE *sortie, MPI_Comm comm)
{
    int rang, p;
    MPI_Comm_rank(comm, &rang);
    MPI_Comm_size(comm, &p);

    /* 1. Le rang 0 connaît l'image ; les autres ont besoin des dimensions. */
    int meta[3] = {0, 0, 0};
    if (rang == 0) {
        meta[0] = img->largeur;
        meta[1] = img->hauteur;
        meta[2] = lignes_par_bloc < img->hauteur ? lignes_par_bloc : img->hauteur;
        if (lignes_par_bloc < 1)
            meta[0] = 0;                       /* paramètre invalide, signalé à tous */
    }
    MPI_Bcast(meta, 3, MPI_INT, 0, comm);
    if (meta[0] == 0) {
        if (rang == 0) {
            sortie->donnees = NULL;
            sortie->taille = 0;
        }
        return -1;
    }
    int w = meta[0], h = meta[1], lpb = meta[2];
    int nb = rle_nb_blocs(h, lpb);
    size_t pas = 2 * (size_t)lpb * (size_t)w;

    /* Plan de répartition (calculé par tous, identique partout). */
    int *nb_pixels = reserver((size_t)p * sizeof(int), comm);   /* octets d'image par rang    */
    int *dep_pixels = reserver((size_t)p * sizeof(int), comm);
    int *nb_blocs_rang = reserver((size_t)p * sizeof(int), comm);
    int *dep_blocs = reserver((size_t)p * sizeof(int), comm);
    for (int r = 0; r < p; r++) {
        int b0, b1;
        rle_plage_blocs(nb, p, r, &b0, &b1);
        size_t l0 = lignes_avant(h, lpb, b0), l1 = lignes_avant(h, lpb, b1);
        nb_pixels[r] = vers_int((l1 - l0) * (size_t)w, comm);
        dep_pixels[r] = vers_int(l0 * (size_t)w, comm);
        nb_blocs_rang[r] = b1 - b0;
        dep_blocs[r] = b0;
    }
    int mon_b0, mon_b1;
    rle_plage_blocs(nb, p, rang, &mon_b0, &mon_b1);
    int nloc = mon_b1 - mon_b0;

    /* 2. Distribution des lignes. */
    uint8_t *pixels_loc = reserver((size_t)nb_pixels[rang], comm);
    MPI_Scatterv(rang == 0 ? img->pixels : NULL, nb_pixels, dep_pixels, MPI_UINT8_T,
                 pixels_loc, nb_pixels[rang], MPI_UINT8_T, 0, comm);

    /* 3. Compression locale de mes blocs. */
    uint8_t *travail = reserver((size_t)nloc * pas, comm);
    uint32_t *comp_loc = reserver((size_t)nloc * sizeof(uint32_t), comm);
    for (int k = 0; k < nloc; k++) {
        size_t n = (size_t)rle_lignes_du_bloc(h, lpb, mon_b0 + k) * (size_t)w;
        comp_loc[k] = (uint32_t)rle_encoder_bloc(pixels_loc + (size_t)k * lpb * w,
                                                 n, travail + (size_t)k * pas);
    }
    /* On tasse mes blocs les uns derrière les autres (on ne déplace que vers
     * la gauche, memmove est donc sans danger). */
    size_t total_loc = 0;
    for (int k = 0; k < nloc; k++) {
        memmove(travail + total_loc, travail + (size_t)k * pas, comp_loc[k]);
        total_loc += comp_loc[k];
    }
    int octets_loc = vers_int(total_loc, comm);

    /* 4. Le rang 0 collecte la taille compressée de TOUS les blocs. */
    uint32_t *comp_tous = rang == 0 ? reserver((size_t)nb * sizeof(uint32_t), comm) : NULL;
    MPI_Gatherv(comp_loc, nloc, MPI_UINT32_T,
                comp_tous, nb_blocs_rang, dep_blocs, MPI_UINT32_T, 0, comm);

    /* 5. Le rang 0 prépare le flux final et le plan de réception. */
    int *nb_octets = NULL, *dep_octets = NULL;
    if (rang == 0) {
        uint32_t *brut = reserver((size_t)nb * sizeof(uint32_t), comm);
        size_t *offsets = reserver((size_t)nb * sizeof(size_t), comm);
        for (int b = 0; b < nb; b++)
            brut[b] = (uint32_t)((size_t)rle_lignes_du_bloc(h, lpb, b) * (size_t)w);
        abandonner_si(rle_preparer_flux(w, h, lpb, nb, brut, comp_tous, sortie, offsets) != 0,
                      comm, "mémoire insuffisante (flux de sortie)");

        nb_octets = reserver((size_t)p * sizeof(int), comm);
        dep_octets = reserver((size_t)p * sizeof(int), comm);
        size_t cumul = 0;
        for (int r = 0; r < p; r++) {
            size_t somme = 0;
            for (int b = dep_blocs[r]; b < dep_blocs[r] + nb_blocs_rang[r]; b++)
                somme += comp_tous[b];
            nb_octets[r] = vers_int(somme, comm);
            dep_octets[r] = vers_int(cumul, comm);
            cumul += somme;
        }
        free(brut);
        free(offsets);
    }

    /* 6. Collecte des octets compressés (taille différente pour chaque rang). */
    uint8_t *zone_reception = rang == 0 ? sortie->donnees + rle_taille_entete(nb) : NULL;
    MPI_Gatherv(travail, octets_loc, MPI_BYTE,
                zone_reception, nb_octets, dep_octets, MPI_BYTE, 0, comm);

    free(nb_pixels); free(dep_pixels); free(nb_blocs_rang); free(dep_blocs);
    free(pixels_loc); free(travail); free(comp_loc);
    free(comp_tous); free(nb_octets); free(dep_octets);
    return 0;
}

/* ===========================  Décompression  =========================== */

int rle_decompresser_mpi(const FluxRLE *flux, Image *img, MPI_Comm comm)
{
    int rang, p;
    MPI_Comm_rank(comm, &rang);
    MPI_Comm_size(comm, &p);

    /* 1. Le rang 0 lit et vérifie l'en-tête, puis l'annonce à tous. */
    EnteteRLE e = {0};
    int meta[5] = {0, 0, 0, 0, 0};            /* statut, largeur, hauteur, lignes/bloc, nb blocs */
    if (rang == 0) {
        img->largeur = img->hauteur = 0;
        img->pixels = NULL;
        if (rle_lire_entete(flux, &e) == 0) {
            meta[1] = e.largeur;
            meta[2] = e.hauteur;
            meta[3] = e.lignes_par_bloc;
            meta[4] = e.nb_blocs;
        } else {
            meta[0] = 1;                       /* flux invalide */
        }
    }
    MPI_Bcast(meta, 5, MPI_INT, 0, comm);
    if (meta[0] != 0)
        return -1;                             /* tous les rangs sortent ensemble */
    int w = meta[1], h = meta[2], lpb = meta[3], nb = meta[4];

    uint32_t *brut = reserver((size_t)nb * sizeof(uint32_t), comm);
    uint32_t *comp = reserver((size_t)nb * sizeof(uint32_t), comm);
    if (rang == 0) {
        memcpy(brut, e.brut, (size_t)nb * sizeof(uint32_t));
        memcpy(comp, e.comp, (size_t)nb * sizeof(uint32_t));
        rle_liberer_entete(&e);
        abandonner_si(image_creer(img, w, h) != 0, comm, "mémoire insuffisante (image)");
    }
    MPI_Bcast(brut, nb, MPI_UINT32_T, 0, comm);
    MPI_Bcast(comp, nb, MPI_UINT32_T, 0, comm);

    /* Plan de répartition. */
    int *nb_comp = reserver((size_t)p * sizeof(int), comm);   /* octets compressés par rang */
    int *dep_comp = reserver((size_t)p * sizeof(int), comm);
    int *nb_pixels = reserver((size_t)p * sizeof(int), comm);
    int *dep_pixels = reserver((size_t)p * sizeof(int), comm);
    size_t cumul = 0;
    for (int r = 0; r < p; r++) {
        int b0, b1;
        rle_plage_blocs(nb, p, r, &b0, &b1);
        size_t somme = 0;
        for (int b = b0; b < b1; b++)
            somme += comp[b];
        nb_comp[r] = vers_int(somme, comm);
        dep_comp[r] = vers_int(cumul, comm);
        cumul += somme;

        size_t l0 = lignes_avant(h, lpb, b0), l1 = lignes_avant(h, lpb, b1);
        nb_pixels[r] = vers_int((l1 - l0) * (size_t)w, comm);
        dep_pixels[r] = vers_int(l0 * (size_t)w, comm);
    }
    int mon_b0, mon_b1;
    rle_plage_blocs(nb, p, rang, &mon_b0, &mon_b1);

    /* 2. Distribution des octets compressés. */
    uint8_t *comp_loc = reserver((size_t)nb_comp[rang], comm);
    MPI_Scatterv(rang == 0 ? flux->donnees + rle_taille_entete(nb) : NULL,
                 nb_comp, dep_comp, MPI_BYTE,
                 comp_loc, nb_comp[rang], MPI_BYTE, 0, comm);

    /* 3. Décompression locale. */
    uint8_t *pixels_loc = reserver((size_t)nb_pixels[rang], comm);
    int erreur = 0;
    size_t pos = 0;
    for (int b = mon_b0; b < mon_b1 && !erreur; b++) {
        erreur = rle_decoder_bloc(comp_loc + pos, comp[b],
                                  pixels_loc + (size_t)(b - mon_b0) * lpb * w, brut[b]) != 0;
        pos += comp[b];
    }

    /* 4. Si un seul processus a vu une erreur, tout le monde le sait. */
    int erreur_globale = 0;
    MPI_Allreduce(&erreur, &erreur_globale, 1, MPI_INT, MPI_MAX, comm);

    /* 5. Le rang 0 reconstitue l'image. */
    if (!erreur_globale) {
        MPI_Gatherv(pixels_loc, nb_pixels[rang], MPI_UINT8_T,
                    rang == 0 ? img->pixels : NULL, nb_pixels, dep_pixels, MPI_UINT8_T, 0, comm);
    } else if (rang == 0) {
        image_detruire(img);
    }

    free(brut); free(comp); free(nb_comp); free(dep_comp);
    free(nb_pixels); free(dep_pixels); free(comp_loc); free(pixels_loc);
    return erreur_globale ? -1 : 0;
}
