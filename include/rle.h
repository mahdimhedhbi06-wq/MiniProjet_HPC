#ifndef RLE_H
#define RLE_H

#include <stddef.h>
#include <stdint.h>

#include "image.h"

/*
 * ======================  FORMAT DU FLUX COMPRESSÉ  ======================
 *
 *  En-tête (tous les nombres sont des uint32 little-endian) :
 *      "RLE1"                 4 octets  (signature)
 *      largeur, hauteur       image d'origine
 *      lignes_par_bloc        hauteur d'un bloc, en lignes
 *      nb_blocs               = ceil(hauteur / lignes_par_bloc)
 *      puis, pour chaque bloc : taille_brute, taille_compressee
 *  Données : les blocs compressés, l'un après l'autre.
 *
 *  Un bloc = un groupe de lignes consécutives, vu comme UN flux d'octets
 *  (on ne coupe pas les séquences à chaque fin de ligne). Il est codé en
 *  couples (valeur, nombre) avec nombre dans [1, 255].
 *
 *  Frontières entre blocs : on n'essaie PAS de fusionner les séquences
 *  coupées. Le flux est donc un peu moins compact qu'avec un seul bloc, mais
 *  les blocs restent indépendants (pas de communication). La perte est
 *  mesurée par les programmes (voir rle_cli_bilan).
 *
 *  L'en-tête contient les tailles de chaque bloc : c'est ce qui permet de
 *  décompresser en parallèle (on sait où commence chaque bloc).
 * ========================================================================
 */

typedef struct {
    uint8_t *donnees;
    size_t taille;
} FluxRLE;

void rle_liberer(FluxRLE *flux);

/* Codage d'un bloc. 'dst' doit avoir au moins 2*n octets. Retourne la taille écrite. */
size_t rle_encoder_bloc(const uint8_t *src, size_t n, uint8_t *dst);

/* Décodage d'un bloc. Vérifie que le résultat fait exactement 'attendu' octets.
 * Retourne 0 si OK, -1 si les données sont invalides. */
int rle_decoder_bloc(const uint8_t *src, size_t n, uint8_t *dst, size_t attendu);

/* ---- Géométrie des blocs ---- */
int  rle_nb_blocs(int hauteur, int lignes_par_bloc);
int  rle_lignes_du_bloc(int hauteur, int lignes_par_bloc, int bloc);
/* Répartition contiguë de nb blocs sur p acteurs : le rang reçoit [*b0, *b1[. */
void rle_plage_blocs(int nb, int p, int rang, int *b0, int *b1);
/* Somme préfixe exclusive : offsets[i] = tailles[0]+...+tailles[i-1] ; offsets[nb] = total. */
void rle_prefixe(const uint32_t *tailles, int nb, size_t *offsets);

/* ---- En-tête ---- */
typedef struct {
    int largeur, hauteur, lignes_par_bloc, nb_blocs;
    uint32_t *brut;       /* nb_blocs tailles décompressées */
    uint32_t *comp;       /* nb_blocs tailles compressées   */
    size_t debut_donnees; /* position des données dans le flux */
} EnteteRLE;

size_t rle_taille_entete(int nb_blocs);
/* Alloue le flux (en-tête écrit, données non remplies) ; offsets[b] = début du
 * bloc b dans le flux. 'offsets' doit avoir nb éléments. 0 si OK, -1 sinon. */
int  rle_preparer_flux(int largeur, int hauteur, int lignes_par_bloc, int nb,
                       const uint32_t *brut, const uint32_t *comp,
                       FluxRLE *flux, size_t *offsets);
/* Lit et VÉRIFIE l'en-tête (signature, cohérence, tailles). 0 si OK, -1 sinon. */
int  rle_lire_entete(const FluxRLE *flux, EnteteRLE *e);
void rle_liberer_entete(EnteteRLE *e);

/* ---- Versions complètes ---- */
/* SÉQUENTIEL */
int rle_compresser_seq(const Image *img, int lignes_par_bloc, FluxRLE *sortie);
int rle_decompresser_seq(const FluxRLE *flux, Image *img);

/* OPENMP (rle_omp.c). Le schéma d'ordonnancement se règle avec omp_set_schedule(). */
int rle_compresser_omp(const Image *img, int lignes_par_bloc, FluxRLE *sortie);
int rle_decompresser_omp(const FluxRLE *flux, Image *img);

#endif
