#include "rle_cli.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "image.h"
#include "rle.h"
#include "utils.h"

static void aide(const char *prog)
{
    printf("Usage : %s [options]\n", prog);
    printf("  --width N       largeur de l'image            (defaut 4096)\n");
    printf("  --height N      hauteur de l'image            (defaut 4096)\n");
    printf("  --block N       lignes par bloc               (defaut 16)\n");
    printf("  --seed N        graine du generateur d'image  (defaut 42)\n");
    printf("  --runs N        nombre d'executions mesurees  (defaut 5)\n");
    printf("  --threads N     OpenMP : nombre de threads    (defaut : auto)\n");
    printf("  --schedule S    OpenMP : static | dynamic | guided (defaut static)\n");
    printf("  --chunk N       OpenMP : taille de chunk      (defaut : auto)\n");
    printf("  --input f.pgm   lire une image PGM au lieu d'en generer\n");
    printf("  --save f.pgm    enregistrer l'image utilisee au format PGM\n");
}

static int lire_entier(const char *texte, int *v)
{
    char *fin;
    long x = strtol(texte, &fin, 10);
    if (*texte == '\0' || *fin != '\0' || x < 0 || x > INT_MAX)
        return -1;
    *v = (int)x;
    return 0;
}

int rle_cli_lire(int argc, char **argv, OptionsRLE *o)
{
    o->largeur = 4096;
    o->hauteur = 4096;
    o->lignes_par_bloc = 16;
    o->graine = 42;
    o->repetitions = 5;
    o->threads = 0;
    strcpy(o->ordonnancement, "static");
    o->chunk = 0;
    o->entree_pgm = NULL;
    o->sortie_pgm = NULL;

    for (int i = 1; i < argc; i++) {
        const char *opt = argv[i];
        if (strcmp(opt, "--help") == 0) {
            aide(argv[0]);
            return 1;
        }
        if (i + 1 >= argc) {
            fprintf(stderr, "Option inconnue ou valeur manquante : %s\n", opt);
            return -1;
        }
        const char *val = argv[++i];
        int v = 0;
        int ok = 1;
        if      (strcmp(opt, "--width") == 0)    { ok = lire_entier(val, &o->largeur) == 0; }
        else if (strcmp(opt, "--height") == 0)   { ok = lire_entier(val, &o->hauteur) == 0; }
        else if (strcmp(opt, "--block") == 0)    { ok = lire_entier(val, &o->lignes_par_bloc) == 0; }
        else if (strcmp(opt, "--seed") == 0)     { ok = lire_entier(val, &v) == 0; o->graine = (unsigned)v; }
        else if (strcmp(opt, "--runs") == 0)     { ok = lire_entier(val, &o->repetitions) == 0; }
        else if (strcmp(opt, "--threads") == 0)  { ok = lire_entier(val, &o->threads) == 0; }
        else if (strcmp(opt, "--chunk") == 0)    { ok = lire_entier(val, &o->chunk) == 0; }
        else if (strcmp(opt, "--schedule") == 0) {
            ok = strcmp(val, "static") == 0 || strcmp(val, "dynamic") == 0 || strcmp(val, "guided") == 0;
            if (ok)
                strcpy(o->ordonnancement, val);
        }
        else if (strcmp(opt, "--input") == 0)    { o->entree_pgm = val; }
        else if (strcmp(opt, "--save") == 0)     { o->sortie_pgm = val; }
        else {
            fprintf(stderr, "Option inconnue : %s\n", opt);
            return -1;
        }
        if (!ok) {
            fprintf(stderr, "Valeur invalide pour %s : %s\n", opt, val);
            return -1;
        }
    }

    if (o->largeur < 1 || o->largeur > IMAGE_DIM_MAX ||
        o->hauteur < 1 || o->hauteur > IMAGE_DIM_MAX) {
        fprintf(stderr, "Les dimensions doivent etre entre 1 et %d\n", IMAGE_DIM_MAX);
        return -1;
    }
    if (o->lignes_par_bloc < 1 || o->repetitions < 1) {
        fprintf(stderr, "--block et --runs doivent etre >= 1\n");
        return -1;
    }
    return 0;
}

void rle_cli_bilan(const OptionsRLE *o, const char *mode, const char *detail,
                   int largeur, int hauteur, size_t taille_comp, size_t taille_un_bloc,
                   const double *t_comp, const double *t_decomp, int n,
                   int aller_retour_ok, int identique_seq)
{
    double mc, sc, md, sd;
    stats_calculer(t_comp, n, &mc, &sc);
    stats_calculer(t_decomp, n, &md, &sd);

    size_t brut = (size_t)largeur * (size_t)hauteur;
    int lpb = o->lignes_par_bloc < hauteur ? o->lignes_par_bloc : hauteur;

    printf("=== RLE %s %s===\n", mode, detail);
    printf("Image              : %d x %d (%zu octets), blocs de %d lignes -> %d blocs\n",
           largeur, hauteur, brut, lpb, rle_nb_blocs(hauteur, lpb));
    printf("Taille compressee  : %zu octets (taux %.2f : 1)\n",
           taille_comp, (double)brut / (double)taille_comp);
    printf("Avec un seul bloc  : %zu octets -> perte aux frontieres : %+.3f %%\n",
           taille_un_bloc,
           100.0 * ((double)taille_comp - (double)taille_un_bloc) / (double)taille_un_bloc);
    printf("Compression        : %.6f s +/- %.6f  (moyenne sur %d executions)\n", mc, sc, n);
    printf("Decompression      : %.6f s +/- %.6f\n", md, sd);
    printf("Aller-retour       : %s\n", aller_retour_ok ? "OK (identique a l'original)" : "ECHEC");
    if (identique_seq >= 0)
        printf("Flux = sequentiel  : %s\n", identique_seq ? "OK (identique octet par octet)" : "ECHEC");
}
