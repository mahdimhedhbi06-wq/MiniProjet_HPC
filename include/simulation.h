#ifndef SIMULATION_H
#define SIMULATION_H

#include <stdint.h>

#include "config.h"
#include "grid.h"
#include "robot.h"

/* Bilan d'une exécution. */
typedef struct {
    int iterations;   /* itérations réellement exécutées */
    int arrives;
    int bloques;
    int en_route;
    double temps;     /* durée en secondes               */
} Resultat;

/*
 * Tableaux de travail de la phase de validation (taille n*n, remplis de -1).
 *   occupant[c] : indice du robot qui est sur la case c, ou -1
 *   gagnant[c]  : indice du robot qui gagne la case c, ou -1
 * Ils sont remis à -1 à la fin de chaque validation.
 */
typedef struct {
    int n;
    int *occupant;
    int *gagnant;
} Validation;

int  validation_creer(Validation *v, int n);
void validation_detruire(Validation *v);

/* Construit un scénario reproductible (obstacles, départs, cibles) avec cfg->graine.
 * 'robots' doit pouvoir contenir cfg->nb_robots éléments. Retourne 0 ou -1. */
int sim_generer_scenario(const Config *cfg, Grille *g, Robot *robots);

/* PHASE 1 - PROPOSITION. La grille est lue SEULEMENT : sans danger en parallèle. */
void sim_proposer_un(const Grille *g, const Robot *r, int *nx, int *ny);
void sim_phase_proposition(const Grille *g, const Robot *robots, int nb,
                           int *px, int *py);
/* Idem pour les robots [debut, fin[ seulement (utilisé par MPI : chaque processus
 * s'occupe de son groupe de robots). */
void sim_phase_proposition_plage(const Grille *g, const Robot *robots, int debut, int fin,
                                 int *px, int *py);

/* PHASE 2 - VALIDATION. Annule les propositions qui violent les règles
 * (modifie px et py). Doit rester séquentielle (un seul coordinateur). */
void sim_validation(const Robot *robots, int nb, int *px, int *py, Validation *v);

/* PHASE 3 - MISE À JOUR SYNCHRONISÉE de la grille et des robots. */
void sim_appliquer(Grille *g, Robot *robots, int nb,
                   const int *px, const int *py, int seuil_blocage, int iteration);

/* Compte les robots par état et remplit arrives / bloques / en_route. */
void sim_compter(const Robot *robots, int nb, Resultat *res);

/* Boucle complète. Retourne 0 si OK, -1 en cas d'erreur de mémoire. */
int sim_executer(const Config *cfg, Grille *g, Robot *robots, Resultat *res);

/* Empreinte (FNV-1a 64 bits) de l'état final des robots : deux exécutions qui
 * donnent la même empreinte ont exactement les mêmes positions, états et
 * itérations d'arrivée. Sert à comparer séquentiel / OpenMP / MPI. */
uint64_t sim_empreinte(const Robot *robots, int nb);

/* Affichage (petites instances seulement). */
void sim_afficher(const Grille *g, const Robot *robots, int nb, int iteration);
void sim_afficher_robots(const Robot *robots, int nb);

#endif
