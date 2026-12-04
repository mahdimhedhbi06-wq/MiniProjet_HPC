#include "capture.h"

#include <stdlib.h>

#include "image.h"
#include "rle.h"
#include "utils.h"

#define LIGNES_PAR_BLOC 16

/* Dimensions de l'image d'un robot : largeur = image_n, hauteur = 1 à 4 fois image_n. */
static void dimensions(const Config *cfg, int id, int *largeur, int *hauteur)
{
    Alea a;
    alea_init(&a, (uint32_t)id * 7919u + 13u);
    *largeur = cfg->image_n;
    *hauteur = cfg->image_n * (1 + alea_entier(&a, 4));
}

/* Empreinte FNV-1a 64 bits d'un flux d'octets. */
static uint64_t empreinte_flux(const uint8_t *donnees, size_t taille)
{
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < taille; i++) {
        h ^= donnees[i];
        h *= 1099511628211ULL;
    }
    return h;
}

int capture_traiter(const Config *cfg, int id_robot,
                    uint64_t *octets_bruts, uint64_t *octets_comp, uint64_t *empreinte)
{
    int w, h;
    dimensions(cfg, id_robot, &w, &h);

    Image img;
    if (image_creer(&img, w, h) != 0)
        return -1;
    image_generer(&img, (uint32_t)cfg->graine * 1000003u + (uint32_t)id_robot);   /* "capture" */

    /* Un seul bloc par thread : le parallélisme se fait ENTRE les robots,
     * pas à l'intérieur d'une image (on évite ainsi un parallélisme imbriqué). */
    FluxRLE flux;
    int code = rle_compresser_seq(&img, LIGNES_PAR_BLOC, &flux);
    if (code == 0) {
        *octets_bruts = (uint64_t)w * (uint64_t)h;
        *octets_comp = flux.taille;
        *empreinte = empreinte_flux(flux.donnees, flux.taille);

        if (cfg->verifier) {
            Image retour;
            if (rle_decompresser_seq(&flux, &retour) != 0) {
                code = -1;
            } else {
                if (!image_egales(&img, &retour))
                    code = -1;
                image_detruire(&retour);
            }
        }
        rle_liberer(&flux);
    }
    image_detruire(&img);
    return code;
}

static int comparer_arrivee(const void *a, const void *b)
{
    const Robot *ra = *(const Robot *const *)a;
    const Robot *rb = *(const Robot *const *)b;
    if (ra->iteration_arrivee != rb->iteration_arrivee)
        return ra->iteration_arrivee < rb->iteration_arrivee ? -1 : 1;
    return ra->id < rb->id ? -1 : (ra->id > rb->id);
}

int capture_ordre_arrivee(const Robot *robots, int nb, int *ordre)
{
    const Robot **tri = malloc((size_t)nb * sizeof(*tri));
    if (tri == NULL)
        return -1;
    int m = 0;
    for (int i = 0; i < nb; i++)
        if (robots[i].etat == ARRIVE)
            tri[m++] = &robots[i];
    qsort(tri, (size_t)m, sizeof(*tri), comparer_arrivee);
    for (int k = 0; k < m; k++)
        ordre[k] = (int)(tri[k] - robots);
    free(tri);
    return m;
}

void capture_cumuler(BilanImages *b, int m, const uint64_t *bruts,
                     const uint64_t *comps, const uint64_t *empreintes)
{
    b->nb_images = m;
    b->octets_bruts = b->octets_comp = b->empreinte = 0;
    for (int k = 0; k < m; k++) {
        b->octets_bruts += bruts[k];
        b->octets_comp += comps[k];
        b->empreinte += empreintes[k];       /* somme : ne dépend pas de l'ordre */
    }
}

int capture_executer_seq(const Config *cfg, const Robot *robots, int nb, BilanImages *b)
{
    int *ordre = malloc((size_t)nb * sizeof(int));
    uint64_t *tab = malloc(3 * (size_t)nb * sizeof(uint64_t));
    if (ordre == NULL || tab == NULL) {
        free(ordre);
        free(tab);
        return -1;
    }
    int m = capture_ordre_arrivee(robots, nb, ordre);
    uint64_t *bruts = tab, *comps = tab + nb, *emp = tab + 2 * (size_t)nb;

    b->erreurs = 0;
    double debut = temps_actuel();
    for (int k = 0; k < m; k++)
        b->erreurs += capture_traiter(cfg, robots[ordre[k]].id, &bruts[k], &comps[k], &emp[k]) != 0;
    b->temps = temps_actuel() - debut;

    capture_cumuler(b, m, bruts, comps, emp);
    free(ordre);
    free(tab);
    return b->erreurs == 0 ? 0 : -1;
}
