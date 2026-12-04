#ifndef CAPTURE_H
#define CAPTURE_H

#include <stdint.h>

#include "config.h"
#include "robot.h"

/*
 * INTÉGRATION robots + RLE.
 * Quand un robot atteint sa cible, il capture une image (générée avec une graine
 * qui dépend de son identifiant) et la compresse en RLE.
 *
 * Pourquoi traiter les images APRÈS la simulation ?
 *   La capture d'un robot n'influence en rien le déplacement des autres : il n'y
 *   a aucune dépendance de données. On obtient donc exactement le même résultat
 *   en traitant les images à la fin, et on expose beaucoup de parallélisme d'un
 *   seul coup (des centaines d'images indépendantes). Traiter chaque arrivée
 *   séparément donnerait des paquets de 0 à 2 images par itération : trop petits
 *   pour amortir le coût de synchronisation des threads.
 *
 * Charge irrégulière : les robots arrivent à des itérations différentes, et la
 * hauteur de leur image (1 à 4 fois la largeur) ainsi que sa complexité
 * dépendent de leur identifiant : les images n'ont pas toutes le même coût.
 */
typedef struct {
    int nb_images;
    uint64_t octets_bruts;
    uint64_t octets_comp;
    uint64_t empreinte;     /* somme des empreintes des flux : indépendante de l'ordre */
    int erreurs;
    double temps;
} BilanImages;

/* Capture + compression de l'image du robot 'id_robot' (un seul thread).
 * Retourne 0 si OK, -1 en cas d'erreur (mémoire ou, si cfg->verifier, image
 * décompressée différente de l'original). */
int capture_traiter(const Config *cfg, int id_robot,
                    uint64_t *octets_bruts, uint64_t *octets_comp, uint64_t *empreinte);

/* Indices des robots arrivés, triés par (itération d'arrivée, identifiant).
 * 'ordre' doit pouvoir contenir nb éléments. Retourne le nombre de robots arrivés. */
int capture_ordre_arrivee(const Robot *robots, int nb, int *ordre);

/* Additionne les résultats individuels dans un bilan. */
void capture_cumuler(BilanImages *b, int m, const uint64_t *bruts,
                     const uint64_t *comps, const uint64_t *empreintes);

/* Versions séquentielle et OpenMP (capture_omp.c ; l'ordonnancement se règle
 * avec omp_set_schedule). Retournent 0 si OK. */
int capture_executer_seq(const Config *cfg, const Robot *robots, int nb, BilanImages *b);
int capture_executer_omp(const Config *cfg, const Robot *robots, int nb, BilanImages *b);

#endif
