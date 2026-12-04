/*
 * Mesure la part de chaque phase de la simulation (version sequentielle) :
 * c'est elle qui borne l'acceleration possible (loi d'Amdahl).
 *   make profil    puis    ./build/profil_phases data/config_perf.txt
 */
#include <stdio.h>
#include <stdlib.h>
#include "simulation.h"
#include "utils.h"
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage : profil_phases config.txt\n"); return 1; }
    Config cfg; if (config_lire(argv[1], &cfg)) return 1;
    Grille g; grille_creer(&g, cfg.n);
    Robot *r = malloc(cfg.nb_robots * sizeof(Robot));
    sim_generer_scenario(&cfg, &g, r);
    int nb = cfg.nb_robots;
    int *px = malloc(nb*sizeof(int)), *py = malloc(nb*sizeof(int));
    Validation v; validation_creer(&v, cfg.n);
    double tp=0, tv=0, ta=0, tc=0; int it;
    for (it = 0; it < cfg.nb_iterations; it++) {
        double t0 = temps_actuel();
        Resultat res; sim_compter(r, nb, &res); if (!res.en_route) break;
        double t1 = temps_actuel();
        sim_phase_proposition(&g, r, nb, px, py);
        double t2 = temps_actuel();
        sim_validation(r, nb, px, py, &v);
        double t3 = temps_actuel();
        sim_appliquer(&g, r, nb, px, py, cfg.seuil_blocage, it+1);
        double t4 = temps_actuel();
        tc += t1-t0; tp += t2-t1; tv += t3-t2; ta += t4-t3;
    }
    double tot = tc+tp+tv+ta;
    printf("%s : %d iterations, total %.3f s\n", argv[1], it, tot);
    printf("  compter     %6.1f %%\n  proposition %6.1f %%  (%.3f s)\n  validation  %6.1f %%  (%.3f s)\n  mise a jour %6.1f %%  (%.3f s)\n",
           100*tc/tot, 100*tp/tot, tp, 100*tv/tot, tv, 100*ta/tot, ta);
    return 0;
}
