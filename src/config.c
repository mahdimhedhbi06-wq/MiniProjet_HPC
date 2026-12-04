#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void config_defaut(Config *cfg)
{
    cfg->n             = 20;
    cfg->nb_robots     = 5;
    cfg->nb_iterations = 50;
    cfg->nb_obstacles  = 15;
    cfg->seuil_blocage = 5;
    cfg->graine        = 42;
    cfg->affichage     = 1;
    cfg->images        = 1;
    cfg->image_n       = 64;
    cfg->verifier      = 0;
}

/* Enlève les espaces au début et à la fin d'une chaîne (modifie la chaîne). */
static char *supprimer_espaces(char *s)
{
    while (isspace((unsigned char)*s))
        s++;
    char *fin = s + strlen(s);
    while (fin > s && isspace((unsigned char)fin[-1]))
        fin--;
    *fin = '\0';
    return s;
}

/* Convertit un texte en entier positif ou nul. Retourne 0 si OK. */
static int convertir(const char *texte, long *valeur)
{
    char *fin;
    errno = 0;
    long v = strtol(texte, &fin, 10);
    if (errno != 0 || fin == texte || *fin != '\0' || v < 0 || v > INT_MAX)
        return -1;
    *valeur = v;
    return 0;
}

int config_lire(const char *chemin, Config *cfg)
{
    FILE *f = fopen(chemin, "r");
    if (f == NULL) {
        fprintf(stderr, "Erreur : impossible d'ouvrir '%s' : %s\n",
                chemin, strerror(errno));
        return -1;
    }

    config_defaut(cfg);

    char ligne[256];
    int numero = 0;
    while (fgets(ligne, sizeof ligne, f) != NULL) {
        numero++;
        char *l = supprimer_espaces(ligne);
        if (*l == '\0' || *l == '#')
            continue;                        /* ligne vide ou commentaire */

        char *egal = strchr(l, '=');
        if (egal == NULL) {
            fprintf(stderr, "Erreur %s ligne %d : format attendu CLE=VALEUR\n",
                    chemin, numero);
            fclose(f);
            return -1;
        }
        *egal = '\0';
        const char *cle = supprimer_espaces(l);
        const char *txt = supprimer_espaces(egal + 1);

        long v;
        if (convertir(txt, &v) != 0) {
            fprintf(stderr, "Erreur %s ligne %d : valeur invalide '%s' pour %s\n",
                    chemin, numero, txt, cle);
            fclose(f);
            return -1;
        }

        if      (strcmp(cle, "N") == 0)             cfg->n = (int)v;
        else if (strcmp(cle, "NB_ROBOTS") == 0)     cfg->nb_robots = (int)v;
        else if (strcmp(cle, "NB_ITERATIONS") == 0) cfg->nb_iterations = (int)v;
        else if (strcmp(cle, "NB_OBSTACLES") == 0)  cfg->nb_obstacles = (int)v;
        else if (strcmp(cle, "SEUIL_BLOCAGE") == 0) cfg->seuil_blocage = (int)v;
        else if (strcmp(cle, "GRAINE") == 0)        cfg->graine = (unsigned int)v;
        else if (strcmp(cle, "AFFICHAGE") == 0)     cfg->affichage = (int)v;
        else if (strcmp(cle, "IMAGES") == 0)        cfg->images = (int)v;
        else if (strcmp(cle, "IMAGE_N") == 0)       cfg->image_n = (int)v;
        else if (strcmp(cle, "VERIF") == 0)         cfg->verifier = (int)v;
        else {
            fprintf(stderr, "Erreur %s ligne %d : clé inconnue '%s'\n",
                    chemin, numero, cle);
            fclose(f);
            return -1;
        }
    }

    fclose(f);
    return config_valider(cfg);
}

int config_valider(const Config *cfg)
{
    if (cfg->n < 2 || cfg->n > 10000) {
        fprintf(stderr, "Erreur config : N doit être entre 2 et 10000 (reçu %d)\n", cfg->n);
        return -1;
    }
    if (cfg->nb_robots < 1) {
        fprintf(stderr, "Erreur config : NB_ROBOTS doit être >= 1\n");
        return -1;
    }
    if (cfg->nb_iterations < 1) {
        fprintf(stderr, "Erreur config : NB_ITERATIONS doit être >= 1\n");
        return -1;
    }
    if (cfg->seuil_blocage < 1) {
        fprintf(stderr, "Erreur config : SEUIL_BLOCAGE doit être >= 1\n");
        return -1;
    }
    if (cfg->affichage != 0 && cfg->affichage != 1) {
        fprintf(stderr, "Erreur config : AFFICHAGE doit valoir 0 ou 1\n");
        return -1;
    }

    if ((cfg->images != 0 && cfg->images != 1) || (cfg->verifier != 0 && cfg->verifier != 1)) {
        fprintf(stderr, "Erreur config : IMAGES et VERIF doivent valoir 0 ou 1\n");
        return -1;
    }
    if (cfg->image_n < 1 || cfg->image_n > 2048) {
        fprintf(stderr, "Erreur config : IMAGE_N doit être entre 1 et 2048\n");
        return -1;
    }

    /* Il faut une case pour chaque obstacle, chaque départ et chaque cible.
     * On limite à 50 % de la grille pour que le tirage aléatoire reste rapide. */
    long long cases_utilisees = (long long)cfg->nb_obstacles + 2LL * cfg->nb_robots;
    long long cases_max = (long long)cfg->n * cfg->n / 2;
    if (cases_utilisees > cases_max) {
        fprintf(stderr,
                "Erreur config : trop d'éléments pour la grille "
                "(obstacles + 2 x robots = %lld, maximum %lld)\n",
                cases_utilisees, cases_max);
        return -1;
    }
    return 0;
}
