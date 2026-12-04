#include "image.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils.h"

int image_creer(Image *img, int largeur, int hauteur)
{
    img->largeur = img->hauteur = 0;
    img->pixels = NULL;
    if (largeur < 1 || hauteur < 1 || largeur > IMAGE_DIM_MAX || hauteur > IMAGE_DIM_MAX)
        return -1;
    img->pixels = malloc((size_t)largeur * (size_t)hauteur);
    if (img->pixels == NULL)
        return -1;
    img->largeur = largeur;
    img->hauteur = hauteur;
    return 0;
}

void image_detruire(Image *img)
{
    free(img->pixels);
    img->pixels = NULL;
    img->largeur = img->hauteur = 0;
}

void image_generer(Image *img, uint32_t graine)
{
    /* Longueur moyenne des zones uniformes dans une bande : 3, 30, 300 ou 3000. */
    static const int MOYENNES[4] = {3, 30, 300, 3000};
    enum { NB_BANDES_MAX = 16 };

    Alea a;
    alea_init(&a, graine);

    int w = img->largeur, h = img->hauteur;
    size_t total = (size_t)w * (size_t)h;

    int nb_bandes = h < NB_BANDES_MAX ? h : NB_BANDES_MAX;
    int lignes_par_bande = (h + nb_bandes - 1) / nb_bandes;
    int classe[NB_BANDES_MAX];
    for (int b = 0; b < nb_bandes; b++)
        classe[b] = alea_entier(&a, 4);

    size_t pos = 0;
    while (pos < total) {
        int bande = (int)(pos / (size_t)w) / lignes_par_bande;
        int moyenne = MOYENNES[classe[bande]];
        size_t longueur = 1 + (size_t)alea_entier(&a, 2 * moyenne);
        uint8_t valeur = (uint8_t)alea_entier(&a, 256);
        if (longueur > total - pos)
            longueur = total - pos;
        memset(img->pixels + pos, valeur, longueur);
        pos += longueur;
    }
}

int image_egales(const Image *a, const Image *b)
{
    if (a->largeur != b->largeur || a->hauteur != b->hauteur)
        return 0;
    return memcmp(a->pixels, b->pixels, (size_t)a->largeur * (size_t)a->hauteur) == 0;
}

/* ---------------------------- PGM ---------------------------- */

int pgm_ecrire(const char *chemin, const Image *img)
{
    FILE *f = fopen(chemin, "wb");
    if (f == NULL)
        return -1;
    size_t n = (size_t)img->largeur * (size_t)img->hauteur;
    int ok = fprintf(f, "P5\n%d %d\n255\n", img->largeur, img->hauteur) > 0 &&
             fwrite(img->pixels, 1, n, f) == n;
    if (fclose(f) != 0)
        ok = 0;
    return ok ? 0 : -1;
}

/* Lit un entier de l'en-tête en sautant espaces et commentaires (# ...).
 * Consomme le caractère qui suit le nombre : pour un P5, c'est l'unique
 * espace qui sépare l'en-tête des données. Retourne -1 en cas d'erreur. */
static long pgm_entier(FILE *f)
{
    int c = fgetc(f);
    for (;;) {
        while (c != EOF && isspace(c))
            c = fgetc(f);
        if (c != '#')
            break;
        while (c != EOF && c != '\n')
            c = fgetc(f);
    }
    if (c == EOF || !isdigit(c))
        return -1;
    long v = 0;
    while (c != EOF && isdigit(c)) {
        v = v * 10 + (c - '0');
        if (v > 1000000)
            return -1;
        c = fgetc(f);
    }
    return v;
}

int pgm_lire(const char *chemin, Image *img)
{
    img->largeur = img->hauteur = 0;
    img->pixels = NULL;

    FILE *f = fopen(chemin, "rb");
    if (f == NULL)
        return -1;

    int p = fgetc(f), type = fgetc(f);
    if (p != 'P' || (type != '5' && type != '2')) {
        fclose(f);
        return -1;
    }
    long w = pgm_entier(f), h = pgm_entier(f), maxval = pgm_entier(f);
    if (w < 1 || h < 1 || maxval < 1 || maxval > 255 ||
        image_creer(img, (int)w, (int)h) != 0) {
        fclose(f);
        return -1;
    }

    size_t n = (size_t)w * (size_t)h;
    int ok = 1;
    if (type == '5') {
        ok = fread(img->pixels, 1, n, f) == n;
    } else {
        for (size_t i = 0; i < n && ok; i++) {
            int v;
            ok = fscanf(f, "%d", &v) == 1 && v >= 0 && v <= maxval;
            img->pixels[i] = (uint8_t)v;
        }
    }
    fclose(f);
    if (!ok)
        image_detruire(img);
    return ok ? 0 : -1;
}
