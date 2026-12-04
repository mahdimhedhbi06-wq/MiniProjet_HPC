#ifndef CAPTURE_MPI_H
#define CAPTURE_MPI_H

#include <mpi.h>

#include "capture.h"

/*
 * Version MPI : TOUS les processus appellent la fonction avec le même tableau de
 * robots (chaque processus a une copie complète de l'état, voir simulation_mpi.c).
 * Le processus de rang r traite les images k = r, r+P, r+2P, ... (répartition
 * cyclique : chaque processus reçoit un mélange d'arrivées précoces et tardives,
 * donc d'images de coûts variés). Le bilan complet n'est valable que sur le rang 0.
 */
int capture_executer_mpi(const Config *cfg, const Robot *robots, int nb,
                         BilanImages *b, MPI_Comm comm);

#endif
