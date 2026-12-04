#ifndef CONFIG_H
#define CONFIG_H

/* Paramètres de la simulation (lus dans data/config.txt). */
typedef struct {
    int n;               /* taille de la grille : n x n            */
    int nb_robots;       /* nombre de robots                       */
    int nb_iterations;   /* nombre maximal d'itérations            */
    int nb_obstacles;    /* nombre d'obstacles                     */
    int seuil_blocage;   /* K : itérations immobiles avant BLOQUE  */
    unsigned int graine; /* graine du générateur aléatoire         */
    int affichage;       /* 1 = afficher la grille, 0 = silencieux */

    /* Intégration robots + images (clés optionnelles) */
    int images;          /* 1 = chaque robot arrivé capture et compresse une image */
    int image_n;         /* côté de base d'une image (largeur) en pixels            */
    int verifier;        /* 1 = décompresser et comparer chaque image (plus lent)   */
} Config;

/* Valeurs par défaut (celles de l'énoncé). */
void config_defaut(Config *cfg);

/* Lit un fichier "CLE=VALEUR". Retourne 0 si OK, -1 sinon (message sur stderr). */
int config_lire(const char *chemin, Config *cfg);

/* Vérifie que les valeurs sont cohérentes. Retourne 0 si OK, -1 sinon. */
int config_valider(const Config *cfg);

#endif
