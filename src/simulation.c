#include "simulation.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils.h"

/* ======================================================================
 *  Tableaux de travail de la validation
 * ====================================================================== */

int validation_creer(Validation *v, int n)
{
    size_t taille = (size_t)n * (size_t)n;
    v->n = n;
    v->occupant = malloc(taille * sizeof(int));
    v->gagnant  = malloc(taille * sizeof(int));
    if (v->occupant == NULL || v->gagnant == NULL) {
        free(v->occupant);
        free(v->gagnant);
        v->occupant = v->gagnant = NULL;
        return -1;
    }
    /* memset avec 0xFF met chaque octet à 255, donc chaque int vaut -1. */
    memset(v->occupant, 0xFF, taille * sizeof(int));
    memset(v->gagnant,  0xFF, taille * sizeof(int));
    return 0;
}

void validation_detruire(Validation *v)
{
    free(v->occupant);
    free(v->gagnant);
    v->occupant = v->gagnant = NULL;
}

/* ======================================================================
 *  Création du scénario (obstacles, départs, cibles)
 * ====================================================================== */

/* Tire une case non encore réservée, la réserve et la retourne. */
static void tirer_case_libre(Alea *a, unsigned char *reserve, int n, int *x, int *y)
{
    int tx, ty;
    do {
        tx = alea_entier(a, n);
        ty = alea_entier(a, n);
    } while (reserve[(size_t)tx * n + ty]);
    reserve[(size_t)tx * n + ty] = 1;
    *x = tx;
    *y = ty;
}

int sim_generer_scenario(const Config *cfg, Grille *g, Robot *robots)
{
    int n = cfg->n;
    unsigned char *reserve = calloc((size_t)n * (size_t)n, 1);
    if (reserve == NULL)
        return -1;

    Alea a;
    alea_init(&a, cfg->graine);

    /* 1. Obstacles. */
    for (int k = 0; k < cfg->nb_obstacles; k++) {
        int x, y;
        tirer_case_libre(&a, reserve, n, &x, &y);
        grille_ecrire(g, x, y, OBSTACLE);
    }

    /* 2. Positions de départ. */
    for (int i = 0; i < cfg->nb_robots; i++) {
        int x, y;
        tirer_case_libre(&a, reserve, n, &x, &y);
        robots[i] = robot_creer(i + 1, x, y, x, y);
        grille_ecrire(g, x, y, OCCUPE);
    }

    /* 3. Cibles (toutes distinctes, et différentes de tous les départs). */
    for (int i = 0; i < cfg->nb_robots; i++) {
        tirer_case_libre(&a, reserve, n, &robots[i].cible_x, &robots[i].cible_y);
    }

    free(reserve);
    return 0;
}

/* ======================================================================
 *  PHASE 1 : proposition
 * ====================================================================== */

/*
 * Le robot choisit une case voisine. Les 4 directions sont notées :
 *     score = 10 x (distance à la cible après le pas)
 *           + 5 si on retourne sur la case précédente
 *           + 1 si le pas n'est pas sur l'axe où la cible est la plus loin
 * Le plus petit score gagne (donc : se rapprocher d'abord).
 *
 * On choisit en priorité une case LIBRE. Si aucune n'est libre, on essaie
 * une case occupée mais qui rapproche de la cible (le robot qui l'occupe
 * va peut-être partir ; la phase de validation tranchera).
 * Obstacles et bords sont toujours refusés.
 */
void sim_proposer_un(const Grille *g, const Robot *r, int *nx, int *ny)
{
    static const int DX[4] = {-1, 1, 0, 0};
    static const int DY[4] = {0, 0, -1, 1};

    *nx = r->x;
    *ny = r->y;
    if (r->etat != EN_ROUTE)
        return;

    int ecart_x = abs(r->cible_x - r->x);
    int ecart_y = abs(r->cible_y - r->y);
    int dist_actuelle = ecart_x + ecart_y;
    int axe_prioritaire = (ecart_x >= ecart_y) ? 0 : 1;   /* 0 = lignes, 1 = colonnes */

    int score_libre = INT_MAX, d_libre = -1;
    int score_occupe = INT_MAX, d_occupe = -1;

    for (int d = 0; d < 4; d++) {
        int cx = r->x + DX[d];
        int cy = r->y + DY[d];

        if (!grille_dans_limites(g, cx, cy))
            continue;
        TypeCellule t = grille_lire(g, cx, cy);
        if (t == OBSTACLE)
            continue;

        int dist = abs(r->cible_x - cx) + abs(r->cible_y - cy);
        int axe_du_pas = (d < 2) ? 0 : 1;
        int score = dist * 10;
        if (cx == r->prec_x && cy == r->prec_y)
            score += 5;
        if (axe_du_pas != axe_prioritaire)
            score += 1;

        if (t == LIBRE) {
            if (score < score_libre) { score_libre = score; d_libre = d; }
        } else if (dist < dist_actuelle) {
            if (score < score_occupe) { score_occupe = score; d_occupe = d; }
        }
    }

    int d = (d_libre >= 0) ? d_libre : d_occupe;
    if (d >= 0) {
        *nx = r->x + DX[d];
        *ny = r->y + DY[d];
    }
}

void sim_phase_proposition_plage(const Grille *g, const Robot *robots, int debut, int fin,
                                 int *px, int *py)
{
    for (int i = debut; i < fin; i++)
        sim_proposer_un(g, &robots[i], &px[i], &py[i]);
}

void sim_phase_proposition(const Grille *g, const Robot *robots, int nb,
                           int *px, int *py)
{
    /* Chaque itération est indépendante et ne fait que LIRE la grille :
     * c'est cette boucle que simulation_omp.c et simulation_mpi.c se partagent. */
    sim_phase_proposition_plage(g, robots, 0, nb, px, py);
}

/* ======================================================================
 *  PHASE 2 : validation (le coordinateur applique les règles)
 * ====================================================================== */

static int se_deplace(const Robot *robots, const int *px, const int *py, int i)
{
    return px[i] != robots[i].x || py[i] != robots[i].y;
}

/* Annuler un mouvement = proposer de rester sur place. */
static void annuler(const Robot *robots, int *px, int *py, int i)
{
    px[i] = robots[i].x;
    py[i] = robots[i].y;
}

void sim_validation(const Robot *robots, int nb, int *px, int *py, Validation *v)
{
    int n = v->n;

    /* Qui est où ? (positions actuelles) */
    for (int i = 0; i < nb; i++)
        v->occupant[(size_t)robots[i].x * n + robots[i].y] = i;

    /* On répète les règles jusqu'à ce qu'il n'y ait plus aucun changement :
     * annuler un mouvement peut en invalider un autre. Chaque passage qui
     * change quelque chose annule au moins un robot, donc la boucle se termine. */
    int change;
    do {
        change = 0;

        /* Règle 2 : échange interdit. Le plus grand identifiant reste sur place. */
        for (int i = 0; i < nb; i++) {
            if (!se_deplace(robots, px, py, i))
                continue;
            int j = v->occupant[(size_t)px[i] * n + py[i]];
            if (j >= 0 && j != i && se_deplace(robots, px, py, j) &&
                px[j] == robots[i].x && py[j] == robots[i].y &&
                robots[i].id > robots[j].id) {
                annuler(robots, px, py, i);
                change = 1;
            }
        }

        /* Règle 3 : on n'entre pas dans une case dont l'occupant ne part pas. */
        for (int i = 0; i < nb; i++) {
            if (!se_deplace(robots, px, py, i))
                continue;
            int j = v->occupant[(size_t)px[i] * n + py[i]];
            if (j >= 0 && !se_deplace(robots, px, py, j)) {
                annuler(robots, px, py, i);
                change = 1;
            }
        }

        /* Règle 1 : conflit de destination. Le plus petit identifiant gagne. */
        for (int i = 0; i < nb; i++) {
            if (!se_deplace(robots, px, py, i))
                continue;
            size_t c = (size_t)px[i] * n + py[i];
            int g = v->gagnant[c];
            if (g < 0 || robots[i].id < robots[g].id)
                v->gagnant[c] = i;
        }
        for (int i = 0; i < nb; i++) {
            if (!se_deplace(robots, px, py, i))
                continue;
            if (v->gagnant[(size_t)px[i] * n + py[i]] != i) {
                annuler(robots, px, py, i);
                change = 1;
            }
        }
        /* Remise à -1. Chaque case marquée a un gagnant qui se déplace encore
         * (il n'a pas été annulé ci-dessus), donc ses propositions suffisent. */
        for (int i = 0; i < nb; i++) {
            if (se_deplace(robots, px, py, i))
                v->gagnant[(size_t)px[i] * n + py[i]] = -1;
        }
    } while (change);

    for (int i = 0; i < nb; i++)
        v->occupant[(size_t)robots[i].x * n + robots[i].y] = -1;
}

/* ======================================================================
 *  PHASE 3 : mise à jour synchronisée
 * ====================================================================== */

void sim_appliquer(Grille *g, Robot *robots, int nb,
                   const int *px, const int *py, int seuil_blocage, int iteration)
{
    /* D'abord on libère toutes les anciennes cases, ensuite on occupe les
     * nouvelles : sinon un robot qui prend la case qu'un autre vient de
     * quitter l'effacerait par erreur. */
    for (int i = 0; i < nb; i++) {
        if (se_deplace(robots, px, py, i))
            grille_ecrire(g, robots[i].x, robots[i].y, LIBRE);
    }

    for (int i = 0; i < nb; i++) {
        Robot *r = &robots[i];

        if (se_deplace(robots, px, py, i)) {
            r->prec_x = r->x;
            r->prec_y = r->y;
            r->x = px[i];
            r->y = py[i];
            grille_ecrire(g, r->x, r->y, OCCUPE);
            r->iterations_sans_mouvement = 0;
        } else if (r->etat == EN_ROUTE) {
            r->iterations_sans_mouvement++;
            if (r->iterations_sans_mouvement > seuil_blocage)
                r->etat = BLOQUE;
        }

        if (r->etat == EN_ROUTE && r->x == r->cible_x && r->y == r->cible_y) {
            r->etat = ARRIVE;
            r->iteration_arrivee = iteration;
        }
    }
}

/* ======================================================================
 *  Boucle principale et statistiques
 * ====================================================================== */

void sim_compter(const Robot *robots, int nb, Resultat *res)
{
    res->arrives = res->bloques = res->en_route = 0;
    for (int i = 0; i < nb; i++) {
        switch (robots[i].etat) {
        case ARRIVE:   res->arrives++;  break;
        case BLOQUE:   res->bloques++;  break;
        case EN_ROUTE: res->en_route++; break;
        }
    }
}

int sim_executer(const Config *cfg, Grille *g, Robot *robots, Resultat *res)
{
    int nb = cfg->nb_robots;
    int *px = malloc((size_t)nb * sizeof(int));
    int *py = malloc((size_t)nb * sizeof(int));
    Validation v;
    if (px == NULL || py == NULL || validation_creer(&v, cfg->n) != 0) {
        free(px);
        free(py);
        fprintf(stderr, "Erreur : mémoire insuffisante\n");
        return -1;
    }

    int afficher = cfg->affichage;
    double debut = temps_actuel();

    if (afficher)
        sim_afficher(g, robots, nb, 0);

    int it;
    for (it = 0; it < cfg->nb_iterations; it++) {
        sim_compter(robots, nb, res);
        if (res->en_route == 0)          /* tous arrivés ou bloqués : fini */
            break;

        sim_phase_proposition(g, robots, nb, px, py);
        sim_validation(robots, nb, px, py, &v);
        sim_appliquer(g, robots, nb, px, py, cfg->seuil_blocage, it + 1);

        if (afficher)
            sim_afficher(g, robots, nb, it + 1);
    }

    res->temps = temps_actuel() - debut;
    res->iterations = it;
    sim_compter(robots, nb, res);

    validation_detruire(&v);
    free(px);
    free(py);
    return 0;
}

uint64_t sim_empreinte(const Robot *robots, int nb)
{
    uint64_t h = 1469598103934665603ULL;           /* FNV-1a */
    for (int i = 0; i < nb; i++) {
        const int champs[5] = {robots[i].id, robots[i].x, robots[i].y,
                               (int)robots[i].etat, robots[i].iteration_arrivee};
        for (int k = 0; k < 5; k++) {
            uint32_t v = (uint32_t)champs[k];
            for (int octet = 0; octet < 4; octet++) {
                h ^= (v >> (8 * octet)) & 0xFF;
                h *= 1099511628211ULL;
            }
        }
    }
    return h;
}

/* ======================================================================
 *  Affichage
 * ====================================================================== */

/* Robots 1 à 9 : le chiffre. Au-delà : une lettre. */
static char symbole_robot(int id)
{
    if (id >= 1 && id <= 9)
        return (char)('0' + id);
    if (id >= 10)
        return (char)('A' + (id - 10) % 26);
    return '?';
}

void sim_afficher(const Grille *g, const Robot *robots, int nb, int iteration)
{
    int n = g->n;
    char *img = malloc((size_t)n * (size_t)n);
    if (img == NULL)
        return;

    for (int x = 0; x < n; x++) {
        for (int y = 0; y < n; y++) {
            TypeCellule t = grille_lire(g, x, y);
            img[(size_t)x * n + y] = (t == OBSTACLE) ? '#' : (t == OCCUPE ? 'R' : '.');
        }
    }
    /* '*' = cible d'un robot encore en route. */
    for (int i = 0; i < nb; i++) {
        if (robots[i].etat == EN_ROUTE && img[(size_t)robots[i].cible_x * n + robots[i].cible_y] == '.')
            img[(size_t)robots[i].cible_x * n + robots[i].cible_y] = '*';
    }
    for (int i = 0; i < nb; i++)
        img[(size_t)robots[i].x * n + robots[i].y] = symbole_robot(robots[i].id);

    printf("\n--- Iteration %d ---\n", iteration);
    for (int x = 0; x < n; x++) {
        for (int y = 0; y < n; y++)
            printf("%c ", img[(size_t)x * n + y]);
        printf("\n");
    }
    if (nb <= 20)
        sim_afficher_robots(robots, nb);

    free(img);
}

void sim_afficher_robots(const Robot *robots, int nb)
{
    for (int i = 0; i < nb; i++) {
        printf("Robot %d : (%d,%d) -> (%d,%d)  [%s]\n",
               robots[i].id, robots[i].x, robots[i].y,
               robots[i].cible_x, robots[i].cible_y,
               robot_etat_texte(robots[i].etat));
    }
}
