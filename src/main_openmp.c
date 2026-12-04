/*
 * Version OpenMP : simulation (phase de proposition parallèle) + captures d'images
 * parallèles (ordonnancement réglable).
 *
 * Usage : ./main_openmp [threads] [--schedule static|dynamic|guided] [--chunk n]
 *                       [--config fichier] [--quiet] [--no-images] [--verify]
 * Exemple : ./main_openmp 8 --config data/config_perf.txt --quiet
 */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "sim_cli.h"
#include "simulation_par.h"

int main(int argc, char **argv)
{
    OptionsSim o;
    int r = sim_cli_lire(argc, argv, &o, 1);
    if (r != 0)
        return r > 0 ? 0 : 1;

    if (o.threads > 0)
        omp_set_num_threads(o.threads);
    omp_sched_t type = omp_sched_static;
    if (strcmp(o.ordonnancement, "dynamic") == 0) type = omp_sched_dynamic;
    if (strcmp(o.ordonnancement, "guided") == 0)  type = omp_sched_guided;
    omp_set_schedule(type, o.chunk);

    Config cfg;
    Grille grille;
    Robot *robots;
    if (sim_cli_config(&o, &cfg) != 0 || sim_cli_monde(&cfg, &grille, &robots) != 0)
        return 1;

    char detail[128];
    snprintf(detail, sizeof detail, "OpenMP (%d threads, images : schedule %s",
             omp_get_max_threads(), o.ordonnancement);
    if (o.chunk > 0)
        snprintf(detail + strlen(detail), sizeof detail - strlen(detail), ",%d", o.chunk);
    strcat(detail, ")");
    if (o.sim_threads > 0)
        snprintf(detail + strlen(detail), sizeof detail - strlen(detail), ", simulation : %d threads", o.sim_threads);
    strcat(detail, " ");
    sim_cli_entete("", detail, &cfg);

    Resultat res;
    BilanImages img = {0};
    int code = 0;
    /* La simulation peut utiliser moins de threads que les captures d'images : sa phase
     * parallèle est courte et les barrières coûtent cher quand il y a beaucoup de threads. */
    int threads_images = omp_get_max_threads();
    if (o.sim_threads > 0)
        omp_set_num_threads(o.sim_threads);
    int err_sim = sim_executer_omp(&cfg, &grille, robots, &res) != 0;
    omp_set_num_threads(threads_images);
    if (err_sim)
        code = 1;
    else if (cfg.images && capture_executer_omp(&cfg, robots, cfg.nb_robots, &img) != 0)
        code = 2;

    if (code != 1)
        sim_cli_bilan(&cfg, robots, &res, &img);

    grille_detruire(&grille);
    free(robots);
    return code;
}
