#ifndef SIM_CLI_H
#define SIM_CLI_H

#include "capture.h"
#include "config.h"
#include "simulation.h"

/* Options communes à main_seq, main_openmp et main_mpi. */
typedef struct {
    const char *config;        /* fichier de configuration                              */
    int silencieux;            /* --quiet : pas d'affichage (obligatoire pour mesurer)   */
    int sans_images;           /* --no-images : simulation seule                         */
    int verifier;              /* --verify : décompresse et compare chaque image         */
    int threads;               /* OpenMP : nombre de threads (0 = défaut)                */
    int sim_threads;           /* OpenMP : threads de la simulation seule (0 = idem threads) */
    char ordonnancement[16];   /* OpenMP : static | dynamic | guided                     */
    int chunk;                 /* OpenMP : taille de chunk (0 = défaut)                  */
} OptionsSim;

/* 'avec_openmp' : accepte aussi un entier seul (nombre de threads), --schedule, --chunk.
 * Retourne 0 si OK, 1 si l'aide a été affichée, -1 en cas d'erreur. */
int sim_cli_lire(int argc, char **argv, OptionsSim *o, int avec_openmp);

/* Lit la configuration et applique les options (affichage, images...). 0 si OK. */
int sim_cli_config(const OptionsSim *o, Config *cfg);

/* Crée la grille et les robots à partir de la configuration. 0 si OK. */
int sim_cli_monde(const Config *cfg, Grille *g, Robot **robots);

/* Affiche l'en-tête et le bilan final (format identique pour les 3 versions). */
void sim_cli_entete(const char *mode, const char *detail, const Config *cfg);
void sim_cli_bilan(const Config *cfg, const Robot *robots, const Resultat *res,
                   const BilanImages *img);

#endif
