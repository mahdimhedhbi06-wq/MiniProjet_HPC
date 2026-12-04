#include "sim_cli.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void aide(const char *prog, int avec_openmp)
{
    printf("Usage : %s %s[options]\n", prog, avec_openmp ? "[threads] " : "");
    printf("  --config f     fichier de configuration (defaut data/config.txt)\n");
    printf("  --quiet        desactive l'affichage (obligatoire pour les mesures)\n");
    printf("  --no-images    simulation seule, sans capture/compression d'images\n");
    printf("  --verify       decompresse et compare chaque image (plus lent)\n");
    if (avec_openmp) {
        printf("  threads        nombre de threads OpenMP (entier seul, ex. : %s 8)\n", prog);
        printf("  --schedule s   static | dynamic | guided (defaut static)\n");
        printf("  --chunk n      taille de chunk (defaut : automatique)\n");
        printf("  --sim-threads n  threads pour la simulation seule (les images gardent 'threads')\n");
    }
}

static int entier(const char *texte, int *v)
{
    char *fin;
    long x = strtol(texte, &fin, 10);
    if (*texte == '\0' || *fin != '\0' || x < 0 || x > INT_MAX)
        return -1;
    *v = (int)x;
    return 0;
}

int sim_cli_lire(int argc, char **argv, OptionsSim *o, int avec_openmp)
{
    o->config = "data/config.txt";
    o->silencieux = 0;
    o->sans_images = 0;
    o->verifier = 0;
    o->threads = 0;
    o->sim_threads = 0;
    strcpy(o->ordonnancement, "static");
    o->chunk = 0;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "--help") == 0) {
            aide(argv[0], avec_openmp);
            return 1;
        } else if (strcmp(a, "--quiet") == 0) {
            o->silencieux = 1;
        } else if (strcmp(a, "--no-images") == 0) {
            o->sans_images = 1;
        } else if (strcmp(a, "--verify") == 0) {
            o->verifier = 1;
        } else if (strcmp(a, "--config") == 0 && i + 1 < argc) {
            o->config = argv[++i];
        } else if (avec_openmp && strcmp(a, "--schedule") == 0 && i + 1 < argc) {
            const char *s = argv[++i];
            if (strcmp(s, "static") && strcmp(s, "dynamic") && strcmp(s, "guided")) {
                fprintf(stderr, "Ordonnancement inconnu : %s\n", s);
                return -1;
            }
            strcpy(o->ordonnancement, s);
        } else if (avec_openmp && strcmp(a, "--sim-threads") == 0 && i + 1 < argc) {
            if (entier(argv[++i], &o->sim_threads) != 0) {
                fprintf(stderr, "Valeur invalide pour --sim-threads\n");
                return -1;
            }
        } else if (avec_openmp && strcmp(a, "--chunk") == 0 && i + 1 < argc) {
            if (entier(argv[++i], &o->chunk) != 0) {
                fprintf(stderr, "Valeur invalide pour --chunk\n");
                return -1;
            }
        } else if (avec_openmp && entier(a, &o->threads) == 0 && o->threads >= 1) {
            /* un entier seul = nombre de threads : ./main_openmp 8 */
        } else {
            fprintf(stderr, "Option inconnue : %s\n", a);
            aide(argv[0], avec_openmp);
            return -1;
        }
    }
    return 0;
}

int sim_cli_config(const OptionsSim *o, Config *cfg)
{
    if (config_lire(o->config, cfg) != 0)
        return -1;
    if (o->silencieux)
        cfg->affichage = 0;
    if (o->sans_images)
        cfg->images = 0;
    if (o->verifier)
        cfg->verifier = 1;
    if (cfg->affichage && cfg->n > 50) {
        fprintf(stderr, "Note : grille trop grande pour l'affichage, il est desactive.\n");
        cfg->affichage = 0;
    }
    return 0;
}

int sim_cli_monde(const Config *cfg, Grille *g, Robot **robots)
{
    *robots = malloc((size_t)cfg->nb_robots * sizeof(Robot));
    if (*robots == NULL || grille_creer(g, cfg->n) != 0) {
        fprintf(stderr, "Erreur : memoire insuffisante\n");
        free(*robots);
        *robots = NULL;
        return -1;
    }
    if (sim_generer_scenario(cfg, g, *robots) != 0) {
        fprintf(stderr, "Erreur : creation du scenario impossible\n");
        grille_detruire(g);
        free(*robots);
        *robots = NULL;
        return -1;
    }
    return 0;
}

void sim_cli_entete(const char *mode, const char *detail, const Config *cfg)
{
    printf("=== Simulation %s %s===\n", mode, detail);
    printf("N=%d  robots=%d  obstacles=%d  iterations max=%d  K=%d  graine=%u\n",
           cfg->n, cfg->nb_robots, cfg->nb_obstacles, cfg->nb_iterations,
           cfg->seuil_blocage, cfg->graine);
    if (cfg->images)
        printf("Images : largeur %d, hauteur 1 a 4 fois la largeur%s\n", cfg->image_n,
               cfg->verifier ? ", verification activee" : "");
    else
        printf("Images : desactivees\n");
}

void sim_cli_bilan(const Config *cfg, const Robot *robots, const Resultat *res,
                   const BilanImages *img)
{
    printf("\n=== Bilan simulation ===\n");
    printf("Iterations executees : %d\n", res->iterations);
    printf("Robots arrives       : %d\n", res->arrives);
    printf("Robots bloques       : %d\n", res->bloques);
    printf("Robots en route      : %d\n", res->en_route);
    printf("Empreinte simulation : %016llx\n",
           (unsigned long long)sim_empreinte(robots, cfg->nb_robots));
    printf("Temps simulation     : %.6f s\n", res->temps);

    if (cfg->images) {
        printf("\n=== Bilan images ===\n");
        printf("Images traitees      : %d\n", img->nb_images);
        printf("Octets bruts         : %llu\n", (unsigned long long)img->octets_bruts);
        printf("Octets compresses    : %llu (taux %.2f : 1)\n",
               (unsigned long long)img->octets_comp,
               img->octets_comp ? (double)img->octets_bruts / (double)img->octets_comp : 0.0);
        printf("Erreurs              : %d\n", img->erreurs);
        printf("Empreinte images     : %016llx\n", (unsigned long long)img->empreinte);
        printf("Temps images         : %.6f s\n", img->temps);
        printf("Temps total          : %.6f s\n", res->temps + img->temps);
    }
}
