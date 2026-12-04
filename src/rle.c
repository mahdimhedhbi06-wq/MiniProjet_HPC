#include "rle.h"

#include <stdlib.h>
#include <string.h>

#define SIGNATURE        "RLE1"
#define ENTETE_FIXE      20      /* signature + largeur + hauteur + lignes/bloc + nb_blocs */
#define OCTETS_PAR_BLOC  8       /* taille brute + taille compressée */

void rle_liberer(FluxRLE *flux)
{
    free(flux->donnees);
    flux->donnees = NULL;
    flux->taille = 0;
}

/* ======================  Codage / décodage d'un bloc  ====================== */

size_t rle_encoder_bloc(const uint8_t *src, size_t n, uint8_t *dst)
{
    size_t sortie = 0;
    size_t i = 0;
    while (i < n) {
        uint8_t valeur = src[i];
        size_t j = i + 1;
        while (j < n && src[j] == valeur && j - i < 255)
            j++;
        dst[sortie++] = valeur;
        dst[sortie++] = (uint8_t)(j - i);       /* nombre de répétitions, 1..255 */
        i = j;
    }
    return sortie;
}

int rle_decoder_bloc(const uint8_t *src, size_t n, uint8_t *dst, size_t attendu)
{
    if (n % 2 != 0)
        return -1;
    size_t sortie = 0;
    for (size_t i = 0; i < n; i += 2) {
        size_t nombre = src[i + 1];
        if (nombre == 0 || sortie + nombre > attendu)
            return -1;                          /* données corrompues */
        memset(dst + sortie, src[i], nombre);
        sortie += nombre;
    }
    return sortie == attendu ? 0 : -1;
}

/* ===========================  Géométrie  =========================== */

int rle_nb_blocs(int hauteur, int lignes_par_bloc)
{
    return (hauteur + lignes_par_bloc - 1) / lignes_par_bloc;
}

int rle_lignes_du_bloc(int hauteur, int lignes_par_bloc, int bloc)
{
    int reste = hauteur - bloc * lignes_par_bloc;
    return reste < lignes_par_bloc ? reste : lignes_par_bloc;
}

void rle_plage_blocs(int nb, int p, int rang, int *b0, int *b1)
{
    int base = nb / p;
    int extra = nb % p;                         /* les 'extra' premiers rangs ont 1 bloc de plus */
    *b0 = rang * base + (rang < extra ? rang : extra);
    *b1 = *b0 + base + (rang < extra ? 1 : 0);
}

void rle_prefixe(const uint32_t *tailles, int nb, size_t *offsets)
{
    size_t somme = 0;
    for (int i = 0; i < nb; i++) {
        offsets[i] = somme;
        somme += tailles[i];
    }
    offsets[nb] = somme;
}

/* ============================  En-tête  ============================ */

static void ecrire_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t lire_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

size_t rle_taille_entete(int nb_blocs)
{
    return ENTETE_FIXE + (size_t)OCTETS_PAR_BLOC * (size_t)nb_blocs;
}

int rle_preparer_flux(int largeur, int hauteur, int lignes_par_bloc, int nb,
                      const uint32_t *brut, const uint32_t *comp,
                      FluxRLE *flux, size_t *offsets)
{
    size_t entete = rle_taille_entete(nb);
    size_t total = entete;
    for (int b = 0; b < nb; b++) {
        offsets[b] = total;
        total += comp[b];
    }

    flux->donnees = malloc(total);
    flux->taille = 0;
    if (flux->donnees == NULL)
        return -1;
    flux->taille = total;

    uint8_t *p = flux->donnees;
    memcpy(p, SIGNATURE, 4);
    ecrire_u32(p + 4, (uint32_t)largeur);
    ecrire_u32(p + 8, (uint32_t)hauteur);
    ecrire_u32(p + 12, (uint32_t)lignes_par_bloc);
    ecrire_u32(p + 16, (uint32_t)nb);
    for (int b = 0; b < nb; b++) {
        ecrire_u32(p + ENTETE_FIXE + (size_t)OCTETS_PAR_BLOC * b, brut[b]);
        ecrire_u32(p + ENTETE_FIXE + (size_t)OCTETS_PAR_BLOC * b + 4, comp[b]);
    }
    return 0;
}

void rle_liberer_entete(EnteteRLE *e)
{
    free(e->brut);
    free(e->comp);
    e->brut = e->comp = NULL;
}

int rle_lire_entete(const FluxRLE *flux, EnteteRLE *e)
{
    e->brut = e->comp = NULL;
    if (flux->donnees == NULL || flux->taille < ENTETE_FIXE ||
        memcmp(flux->donnees, SIGNATURE, 4) != 0)
        return -1;

    const uint8_t *p = flux->donnees;
    uint32_t w = lire_u32(p + 4), h = lire_u32(p + 8);
    uint32_t lpb = lire_u32(p + 12), nb = lire_u32(p + 16);

    if (w < 1 || h < 1 || w > IMAGE_DIM_MAX || h > IMAGE_DIM_MAX ||
        lpb < 1 || lpb > h || nb != (uint32_t)rle_nb_blocs((int)h, (int)lpb))
        return -1;
    if (flux->taille < rle_taille_entete((int)nb))
        return -1;

    e->largeur = (int)w;
    e->hauteur = (int)h;
    e->lignes_par_bloc = (int)lpb;
    e->nb_blocs = (int)nb;
    e->debut_donnees = rle_taille_entete((int)nb);
    e->brut = malloc(nb * sizeof(uint32_t));
    e->comp = malloc(nb * sizeof(uint32_t));
    if (e->brut == NULL || e->comp == NULL) {
        rle_liberer_entete(e);
        return -1;
    }

    size_t somme_comp = 0;
    for (uint32_t b = 0; b < nb; b++) {
        e->brut[b] = lire_u32(p + ENTETE_FIXE + (size_t)OCTETS_PAR_BLOC * b);
        e->comp[b] = lire_u32(p + ENTETE_FIXE + (size_t)OCTETS_PAR_BLOC * b + 4);
        size_t attendu = (size_t)rle_lignes_du_bloc((int)h, (int)lpb, (int)b) * w;
        if (e->brut[b] != attendu) {
            rle_liberer_entete(e);
            return -1;
        }
        somme_comp += e->comp[b];
    }
    if (e->debut_donnees + somme_comp != flux->taille) {
        rle_liberer_entete(e);
        return -1;
    }
    return 0;
}

/* ==========================  Séquentiel  ========================== */

int rle_compresser_seq(const Image *img, int lignes_par_bloc, FluxRLE *sortie)
{
    sortie->donnees = NULL;
    sortie->taille = 0;
    if (lignes_par_bloc < 1)
        return -1;
    int w = img->largeur, h = img->hauteur;
    int lpb = lignes_par_bloc < h ? lignes_par_bloc : h;
    int nb = rle_nb_blocs(h, lpb);

    /* Chaque bloc est d'abord compressé dans sa propre zone de travail
     * (au pire 2 octets par pixel), puis tout est assemblé. */
    size_t pas = 2 * (size_t)lpb * (size_t)w;
    uint8_t *travail = malloc((size_t)nb * pas);
    uint32_t *brut = calloc((size_t)nb, sizeof(uint32_t));
    uint32_t *comp = calloc((size_t)nb, sizeof(uint32_t));
    size_t *offsets = malloc((size_t)nb * sizeof(size_t));
    int code = -1;

    if (travail && brut && comp && offsets) {
        for (int b = 0; b < nb; b++) {
            size_t n = (size_t)rle_lignes_du_bloc(h, lpb, b) * (size_t)w;
            brut[b] = (uint32_t)n;
            comp[b] = (uint32_t)rle_encoder_bloc(img->pixels + (size_t)b * lpb * w,
                                                 n, travail + (size_t)b * pas);
        }
        if (rle_preparer_flux(w, h, lpb, nb, brut, comp, sortie, offsets) == 0) {
            for (int b = 0; b < nb; b++)
                memcpy(sortie->donnees + offsets[b], travail + (size_t)b * pas, comp[b]);
            code = 0;
        }
    }
    free(travail);
    free(brut);
    free(comp);
    free(offsets);
    return code;
}

int rle_decompresser_seq(const FluxRLE *flux, Image *img)
{
    EnteteRLE e;
    if (rle_lire_entete(flux, &e) != 0)
        return -1;
    if (image_creer(img, e.largeur, e.hauteur) != 0) {
        rle_liberer_entete(&e);
        return -1;
    }

    size_t *offsets = malloc(((size_t)e.nb_blocs + 1) * sizeof(size_t));
    int code = -1;
    if (offsets) {
        rle_prefixe(e.comp, e.nb_blocs, offsets);
        code = 0;
        for (int b = 0; b < e.nb_blocs && code == 0; b++) {
            code = rle_decoder_bloc(flux->donnees + e.debut_donnees + offsets[b], e.comp[b],
                                    img->pixels + (size_t)b * e.lignes_par_bloc * e.largeur,
                                    e.brut[b]);
        }
    }
    free(offsets);
    rle_liberer_entete(&e);
    if (code != 0)
        image_detruire(img);
    return code;
}
