/*
 * Tests de correction de la simulation (version sequentielle).
 * Lancer depuis la racine du projet :  make test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "grid.h"
#include "robot.h"
#include "simulation.h"

static int nb_tests = 0;
static int nb_echecs = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        nb_tests++;                                                         \
        if (!(cond)) {                                                      \
            nb_echecs++;                                                    \
            printf("    ECHEC ligne %d : %s\n", __LINE__, #cond);           \
        }                                                                   \
    } while (0)

static void titre(const char *nom) { printf("[TEST] %s\n", nom); }

/* ---------- Outils pour construire des scenarios a la main ---------- */

static Config config_test(int n, int nb_robots, int nb_iter, int seuil)
{
    Config c;
    config_defaut(&c);
    c.n = n;
    c.nb_robots = nb_robots;
    c.nb_iterations = nb_iter;
    c.nb_obstacles = 0;
    c.seuil_blocage = seuil;
    c.affichage = 0;
    return c;
}

/* Place les robots sur la grille. */
static void placer(Grille *g, const Robot *r, int nb)
{
    for (int i = 0; i < nb; i++)
        grille_ecrire(g, r[i].x, r[i].y, OCCUPE);
}

/* Invariants : un seul robot par case, jamais sur un obstacle, grille coherente. */
static int invariants_ok(const Grille *g, const Robot *r, int nb)
{
    int n = g->n;
    int occupees = 0;
    for (int x = 0; x < n; x++)
        for (int y = 0; y < n; y++)
            if (grille_lire(g, x, y) == OCCUPE)
                occupees++;
    if (occupees != nb)
        return 0;
    for (int i = 0; i < nb; i++) {
        if (grille_lire(g, r[i].x, r[i].y) != OCCUPE)
            return 0;
        for (int j = i + 1; j < nb; j++)
            if (r[i].x == r[j].x && r[i].y == r[j].y)
                return 0;
    }
    return 1;
}

/* ---------- Tests ---------- */

static void test_un_robot_grille_vide(void)
{
    titre("Un robot, grille vide : arrive en distance de Manhattan");
    Config cfg = config_test(5, 1, 20, 3);
    Grille g;
    grille_creer(&g, 5);
    Robot r[1] = { robot_creer(1, 0, 0, 3, 2) };
    placer(&g, r, 1);

    Resultat res;
    CHECK(sim_executer(&cfg, &g, r, &res) == 0);
    CHECK(r[0].etat == ARRIVE);
    CHECK(r[0].x == 3 && r[0].y == 2);
    CHECK(res.iterations == 5);              /* |3-0| + |2-0| = 5 pas */
    CHECK(res.arrives == 1 && res.bloques == 0);
    grille_detruire(&g);
}

static void test_obstacle_contourne(void)
{
    titre("Un obstacle sur le chemin : le robot le contourne");
    Config cfg = config_test(5, 1, 30, 3);
    Grille g;
    grille_creer(&g, 5);
    grille_ecrire(&g, 0, 2, OBSTACLE);
    Robot r[1] = { robot_creer(1, 0, 0, 0, 4) };
    placer(&g, r, 1);

    Resultat res;
    CHECK(sim_executer(&cfg, &g, r, &res) == 0);
    CHECK(r[0].etat == ARRIVE);
    CHECK(grille_lire(&g, 0, 2) == OBSTACLE);   /* l'obstacle n'a pas bouge */
    grille_detruire(&g);
}

static void test_robot_ne_traverse_pas_obstacle(void)
{
    titre("Un robot n'entre jamais dans un obstacle ni hors de la grille");
    Grille g;
    grille_creer(&g, 3);
    grille_ecrire(&g, 0, 1, OBSTACLE);
    grille_ecrire(&g, 1, 0, OBSTACLE);
    Robot r = robot_creer(1, 0, 0, 2, 2);
    int nx, ny;
    sim_proposer_un(&g, &r, &nx, &ny);
    CHECK(nx == 0 && ny == 0);                  /* encerre : reste sur place */

    Robot coin = robot_creer(1, 2, 2, 0, 0);    /* coin bas-droit, vers le haut-gauche */
    grille_detruire(&g);
    grille_creer(&g, 3);
    sim_proposer_un(&g, &coin, &nx, &ny);
    CHECK(grille_dans_limites(&g, nx, ny));
    grille_detruire(&g);
}

static void test_conflit_de_destination(void)
{
    titre("3 robots visent la meme case : le plus petit identifiant avance");
    Grille g;
    grille_creer(&g, 5);
    /* Les identifiants (3, 2, 7) ne suivent pas l'ordre du tableau expres. */
    Robot r[3] = {
        robot_creer(3, 0, 0, 0, 4),
        robot_creer(2, 0, 2, 0, 0),
        robot_creer(7, 1, 1, 0, 1)
    };
    placer(&g, r, 3);

    int px[3], py[3];
    Validation v;
    validation_creer(&v, 5);
    sim_phase_proposition(&g, r, 3, px, py);
    CHECK(px[0] == 0 && py[0] == 1);            /* les 3 visent (0,1) */
    CHECK(px[1] == 0 && py[1] == 1);
    CHECK(px[2] == 0 && py[2] == 1);

    sim_validation(r, 3, px, py, &v);
    CHECK(px[1] == 0 && py[1] == 1);            /* id 2 gagne */
    CHECK(px[0] == 0 && py[0] == 0);            /* id 3 reste */
    CHECK(px[2] == 1 && py[2] == 1);            /* id 7 reste */

    sim_appliquer(&g, r, 3, px, py, 5, 1);
    CHECK(invariants_ok(&g, r, 3));
    validation_detruire(&v);
    grille_detruire(&g);
}

static void test_echange_interdit(void)
{
    titre("Echange de positions interdit");
    Grille g;
    grille_creer(&g, 3);
    Robot r[2] = { robot_creer(1, 0, 0, 0, 1), robot_creer(2, 0, 1, 0, 0) };
    placer(&g, r, 2);

    int px[2] = {0, 0}, py[2] = {1, 0};         /* 1 -> (0,1), 2 -> (0,0) */
    Validation v;
    validation_creer(&v, 3);
    sim_validation(r, 2, px, py, &v);
    /* Le plus grand id (2) reste ; le robot 1 ne peut alors pas entrer dans
     * la case de 2 qui ne bouge pas : les deux restent. */
    CHECK(px[0] == 0 && py[0] == 0);
    CHECK(px[1] == 0 && py[1] == 1);
    validation_detruire(&v);
    grille_detruire(&g);
}

static void test_case_occupee_par_robot_immobile(void)
{
    titre("Case occupee par un robot qui ne part pas : mouvement refuse");
    Grille g;
    grille_creer(&g, 3);
    Robot r[2] = { robot_creer(1, 0, 0, 0, 2), robot_creer(2, 0, 1, 0, 1) };
    r[1].etat = ARRIVE;                         /* le robot 2 est arrive et reste */
    placer(&g, r, 2);

    int px[2] = {0, 0}, py[2] = {1, 1};         /* 1 veut entrer en (0,1) */
    Validation v;
    validation_creer(&v, 3);
    sim_validation(r, 2, px, py, &v);
    CHECK(px[0] == 0 && py[0] == 0);
    validation_detruire(&v);
    grille_detruire(&g);
}

static void test_convoi(void)
{
    titre("Convoi : un robot prend la case que l'autre libere (meme iteration)");
    Grille g;
    grille_creer(&g, 4);
    Robot r[2] = { robot_creer(1, 0, 0, 0, 3), robot_creer(2, 0, 1, 0, 3) };
    placer(&g, r, 2);

    int px[2] = {0, 0}, py[2] = {1, 2};         /* 1 -> (0,1) ; 2 -> (0,2) */
    Validation v;
    validation_creer(&v, 4);
    sim_validation(r, 2, px, py, &v);
    CHECK(px[0] == 0 && py[0] == 1);            /* les deux avancent */
    CHECK(px[1] == 0 && py[1] == 2);
    sim_appliquer(&g, r, 2, px, py, 5, 1);
    CHECK(invariants_ok(&g, r, 2));
    CHECK(r[0].y == 1 && r[1].y == 2);
    validation_detruire(&v);
    grille_detruire(&g);
}

static void test_robot_bloque(void)
{
    titre("Robot encercle : devient BLOQUE apres plus de K iterations");
    Config cfg = config_test(3, 1, 20, 3);
    Grille g;
    grille_creer(&g, 3);
    grille_ecrire(&g, 0, 1, OBSTACLE);
    grille_ecrire(&g, 1, 0, OBSTACLE);
    Robot r[1] = { robot_creer(1, 0, 0, 2, 2) };
    placer(&g, r, 1);

    Resultat res;
    CHECK(sim_executer(&cfg, &g, r, &res) == 0);
    CHECK(r[0].etat == BLOQUE);
    CHECK(res.bloques == 1 && res.arrives == 0);
    CHECK(res.iterations == 4);                 /* K=3 : bloque a la 4e iteration */
    grille_detruire(&g);
}

static void test_limite_iterations(void)
{
    titre("NB_ITERATIONS limite la simulation");
    Config cfg = config_test(10, 1, 3, 5);
    Grille g;
    grille_creer(&g, 10);
    Robot r[1] = { robot_creer(1, 0, 0, 9, 9) };
    placer(&g, r, 1);

    Resultat res;
    CHECK(sim_executer(&cfg, &g, r, &res) == 0);
    CHECK(res.iterations == 3);
    CHECK(res.en_route == 1);
    grille_detruire(&g);
}

/* Lance un scenario aleatoire en verifiant les invariants a chaque iteration. */
static int simuler_avec_invariants(const Config *cfg, Robot *robots_out)
{
    Grille g;
    Robot *r = malloc((size_t)cfg->nb_robots * sizeof(Robot));
    int *px = malloc((size_t)cfg->nb_robots * sizeof(int));
    int *py = malloc((size_t)cfg->nb_robots * sizeof(int));
    Validation v;
    grille_creer(&g, cfg->n);
    validation_creer(&v, cfg->n);
    sim_generer_scenario(cfg, &g, r);

    int ok = 1;
    for (int it = 0; it < cfg->nb_iterations; it++) {
        sim_phase_proposition(&g, r, cfg->nb_robots, px, py);
        sim_validation(r, cfg->nb_robots, px, py, &v);
        sim_appliquer(&g, r, cfg->nb_robots, px, py, cfg->seuil_blocage, it + 1);

        /* Les obstacles ne doivent jamais etre occupes : on compte les cases OCCUPE. */
        int occupees = 0;
        for (int x = 0; x < cfg->n; x++)
            for (int y = 0; y < cfg->n; y++)
                if (grille_lire(&g, x, y) == OCCUPE)
                    occupees++;
        if (occupees != cfg->nb_robots) { ok = 0; break; }
        for (int i = 0; i < cfg->nb_robots && ok; i++) {
            if (grille_lire(&g, r[i].x, r[i].y) != OCCUPE) ok = 0;
            for (int j = i + 1; j < cfg->nb_robots; j++)
                if (r[i].x == r[j].x && r[i].y == r[j].y) ok = 0;
        }
        if (!ok) break;
    }
    if (robots_out)
        memcpy(robots_out, r, (size_t)cfg->nb_robots * sizeof(Robot));

    validation_detruire(&v);
    grille_detruire(&g);
    free(r); free(px); free(py);
    return ok;
}

static void test_plusieurs_robots_invariants(void)
{
    titre("Plusieurs robots (20 graines) : jamais 2 robots sur une case");
    int tout_ok = 1;
    for (unsigned int graine = 1; graine <= 20; graine++) {
        Config cfg = config_test(15, 30, 200, 5);
        cfg.nb_obstacles = 20;
        cfg.graine = graine;
        if (!simuler_avec_invariants(&cfg, NULL)) {
            printf("    invariant viole avec la graine %u\n", graine);
            tout_ok = 0;
        }
    }
    CHECK(tout_ok);
}

static void test_determinisme(void)
{
    titre("Determinisme : meme graine => memes positions finales");
    Config cfg = config_test(20, 10, 100, 5);
    cfg.nb_obstacles = 15;
    cfg.graine = 42;
    Robot a[10], b[10];
    CHECK(simuler_avec_invariants(&cfg, a));
    CHECK(simuler_avec_invariants(&cfg, b));
    CHECK(memcmp(a, b, sizeof a) == 0);
}

static void test_config(void)
{
    titre("Configuration : lecture et validation");
    Config cfg;
    CHECK(config_lire("data/config.txt", &cfg) == 0);
    CHECK(cfg.n == 20 && cfg.nb_robots == 5 && cfg.nb_iterations == 50);
    CHECK(cfg.nb_obstacles == 15 && cfg.seuil_blocage == 5 && cfg.graine == 42);

    CHECK(config_lire("data/inexistant.txt", &cfg) == -1);

    config_defaut(&cfg);
    cfg.n = 1;
    CHECK(config_valider(&cfg) == -1);          /* grille trop petite */
    config_defaut(&cfg);
    cfg.nb_robots = 1000;                       /* pas assez de place dans 20x20 */
    CHECK(config_valider(&cfg) == -1);
}

int main(void)
{
    test_un_robot_grille_vide();
    test_obstacle_contourne();
    test_robot_ne_traverse_pas_obstacle();
    test_conflit_de_destination();
    test_echange_interdit();
    test_case_occupee_par_robot_immobile();
    test_convoi();
    test_robot_bloque();
    test_limite_iterations();
    test_plusieurs_robots_invariants();
    test_determinisme();
    test_config();

    printf("\n%d verifications, %d echec(s)\n", nb_tests, nb_echecs);
    return nb_echecs == 0 ? 0 : 1;
}
