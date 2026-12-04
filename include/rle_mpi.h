#ifndef RLE_MPI_H
#define RLE_MPI_H

#include <mpi.h>

#include "rle.h"

/*
 * Compression RLE avec MPI. TOUS les processus doivent appeler la fonction.
 *   img    : lue seulement par le rang 0 (les autres peuvent passer une image vide)
 *   sortie : remplie seulement sur le rang 0
 * Retourne 0 si OK (une erreur de mémoire arrête tout avec MPI_Abort).
 */
int rle_compresser_mpi(const Image *img, int lignes_par_bloc, FluxRLE *sortie, MPI_Comm comm);

/*
 * Décompression RLE avec MPI. TOUS les processus appellent la fonction.
 *   flux : lu seulement par le rang 0
 *   img  : remplie seulement sur le rang 0
 * Retourne 0 si OK, -1 (sur tous les rangs) si le flux est invalide.
 */
int rle_decompresser_mpi(const FluxRLE *flux, Image *img, MPI_Comm comm);

#endif
