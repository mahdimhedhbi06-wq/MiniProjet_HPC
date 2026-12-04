#ifndef IMAGE_H
#define IMAGE_H

#include <stdint.h>

/* Image en niveaux de gris : 1 octet par pixel, rangée ligne par ligne. */
typedef struct {
    int largeur;
    int hauteur;
    uint8_t *pixels;     /* largeur * hauteur octets */
} Image;

#define IMAGE_DIM_MAX 32768

int  image_creer(Image *img, int largeur, int hauteur);   /* 0 si OK, -1 sinon */
void image_detruire(Image *img);

/* Remplit l'image de zones uniformes de longueurs variables (reproductible).
 * Les lignes sont groupées en bandes de "complexité" différente : certaines
 * se compressent très bien, d'autres mal. */
void image_generer(Image *img, uint32_t graine);

/* 1 si les deux images sont identiques octet par octet, 0 sinon. */
int image_egales(const Image *a, const Image *b);

/* Fichiers PGM (P5 binaire écrit ; P2 texte et P5 lus). 0 si OK, -1 sinon. */
int pgm_ecrire(const char *chemin, const Image *img);
int pgm_lire(const char *chemin, Image *img);

#endif
