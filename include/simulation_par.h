#ifndef SIMULATION_PAR_H
#define SIMULATION_PAR_H

#include "simulation.h"

/* Simulation avec OpenMP (simulation_omp.c). Même résultat que sim_executer. */
int sim_executer_omp(const Config *cfg, Grille *g, Robot *robots, Resultat *res);

#ifdef USE_MPI
#include <mpi.h>
/*
 * Simulation avec MPI et robot-chef (simulation_mpi.c). TOUS les processus
 * l'appellent avec une copie identique de la grille et des robots ; à la fin
 * tous ont le même état final. Le résultat (res) est valable sur tous les rangs.
 */
int sim_executer_mpi(const Config *cfg, Grille *g, Robot *robots, Resultat *res, MPI_Comm comm);
#endif

#endif
