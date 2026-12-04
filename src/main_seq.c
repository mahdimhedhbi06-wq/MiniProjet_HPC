/*
 * Version SEQUENTIELLE : simulation des robots + capture/compression des images.
 * Sert de référence : les versions parallèles doivent donner le même résultat.
 *
 * Usage : ./main_seq [--config fichier] [--quiet] [--no-images] [--verify]
 */
#include <stdio.h>
#include <stdlib.h>

#include "capture.h"
#include "sim_cli.h"

int main(int argc, char **argv)
{
    OptionsSim o;
    int r = sim_cli_lire(argc, argv, &o, 0);
    if (r != 0)
        return r > 0 ? 0 : 1;

    Config cfg;
    Grille grille;
    Robot *robots;
    if (sim_cli_config(&o, &cfg) != 0 || sim_cli_monde(&cfg, &grille, &robots) != 0)
        return 1;

    sim_cli_entete("sequentielle", "", &cfg);
    if (cfg.affichage && cfg.nb_robots <= 20) {
        printf("\nRobots au depart :\n");
        sim_afficher_robots(robots, cfg.nb_robots);
    }

    Resultat res;
    BilanImages img = {0};
    int code = 0;
    if (sim_executer(&cfg, &grille, robots, &res) != 0)
        code = 1;
    else if (cfg.images && capture_executer_seq(&cfg, robots, cfg.nb_robots, &img) != 0)
        code = 2;                                  /* erreur de capture ou de verification */

    if (code != 1)
        sim_cli_bilan(&cfg, robots, &res, &img);

    grille_detruire(&grille);
    free(robots);
    return code;
}
