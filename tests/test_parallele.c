/*
 * Tests des versions OpenMP de la simulation et des captures d'images :
 * le resultat doit etre IDENTIQUE a la version sequentielle, quel que soit le
 * nombre de threads et l'ordonnancement.
 * (La version MPI est testee par tests/test_sim_mpi.sh.)
 * Lancer depuis la racine du projet :  make test
 */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "capture.h"
#include "simulation_par.h"

static int nb_tests = 0, nb_echecs = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        nb_tests++;                                                         \
        if (!(cond)) {                                                      \
            nb_echecs++;                                                    \
            printf("    ECHEC ligne %d : %s\n", __LINE__, #cond);           \
        }                                                                   \
    } while (0)

static void titre(const char *nom) { printf("[TEST] %s\n", nom); }

static Config config(int n, int robots, int obstacles, int iterations, unsigned graine)
{
    Config c;
    config_defaut(&c);
    c.n = n;
    c.nb_robots = robots;
    c.nb_obstacles = obstacles;
    c.nb_iterations = iterations;
    c.graine = graine;
    c.affichage = 0;
    c.images = 1;
    c.image_n = 16;
    c.verifier = 1;
    return c;
}

typedef struct { Grille g; Robot *r; } Monde;

static Monde monde(const Config *c)
{
    Monde m;
    grille_creer(&m.g, c->n);
    m.r = malloc((size_t)c->nb_robots * sizeof(Robot));
    sim_generer_scenario(c, &m.g, m.r);
    return m;
}

static void liberer(Monde *m) { grille_detruire(&m->g); free(m->r); }

static void test_simulation_omp_identique(void)
{
    titre("Simulation OpenMP == sequentielle (graines x configurations x nb de threads)");
    int tout_ok = 1;
    int threads[] = {1, 2, 3, 4, 8, 16};
    /* (n, robots, obstacles, iterations) : de tres peu a tres charge */
    int cas[][4] = {{20, 5, 15, 50}, {20, 60, 30, 150}, {30, 100, 50, 200}, {10, 3, 8, 30}};
    for (size_t c = 0; c < sizeof cas / sizeof cas[0]; c++) {
        for (unsigned graine = 1; graine <= 6; graine++) {
            Config cfg = config(cas[c][0], cas[c][1], cas[c][2], cas[c][3], graine);
            Monde ref = monde(&cfg);
            Resultat rr;
            sim_executer(&cfg, &ref.g, ref.r, &rr);
            uint64_t emp = sim_empreinte(ref.r, cfg.nb_robots);

            for (size_t t = 0; t < sizeof threads / sizeof threads[0]; t++) {
                Monde m = monde(&cfg);
                Resultat r;
                omp_set_num_threads(threads[t]);
                sim_executer_omp(&cfg, &m.g, m.r, &r);
                if (sim_empreinte(m.r, cfg.nb_robots) != emp || r.iterations != rr.iterations ||
                    r.arrives != rr.arrives || r.bloques != rr.bloques ||
                    memcmp(m.g.cases, ref.g.cases, (size_t)cfg.n * cfg.n) != 0) {
                    printf("    difference : cas %zu graine %u threads %d\n", c, graine, threads[t]);
                    tout_ok = 0;
                }
                liberer(&m);
            }
            liberer(&ref);
        }
    }
    CHECK(tout_ok);
}

static void test_ordre_arrivee(void)
{
    titre("Ordre d'arrivee : trie par (iteration d'arrivee, identifiant)");
    Config cfg = config(20, 30, 20, 100, 3);
    Monde m = monde(&cfg);
    Resultat r;
    sim_executer(&cfg, &m.g, m.r, &r);
    int *ordre = malloc((size_t)cfg.nb_robots * sizeof(int));
    int k = capture_ordre_arrivee(m.r, cfg.nb_robots, ordre);
    CHECK(k == r.arrives && k > 0);
    int trie = 1;
    for (int i = 1; i < k; i++) {
        const Robot *a = &m.r[ordre[i - 1]], *b = &m.r[ordre[i]];
        if (a->iteration_arrivee > b->iteration_arrivee ||
            (a->iteration_arrivee == b->iteration_arrivee && a->id > b->id))
            trie = 0;
    }
    CHECK(trie);
    for (int i = 0; i < k; i++)
        CHECK(m.r[ordre[i]].etat == ARRIVE && m.r[ordre[i]].iteration_arrivee >= 1);
    free(ordre);
    liberer(&m);
}

static void test_capture_deterministe(void)
{
    titre("Capture d'un robot : deterministe, verifiee (aller-retour), differente d'un robot a l'autre");
    Config cfg = config(20, 5, 5, 10, 42);
    uint64_t b1, c1, e1, b2, c2, e2, b3, c3, e3;
    CHECK(capture_traiter(&cfg, 7, &b1, &c1, &e1) == 0);
    CHECK(capture_traiter(&cfg, 7, &b2, &c2, &e2) == 0);
    CHECK(capture_traiter(&cfg, 8, &b3, &c3, &e3) == 0);
    CHECK(b1 == b2 && c1 == c2 && e1 == e2);
    CHECK(e1 != e3);
    CHECK(c1 > 0 && b1 >= (uint64_t)cfg.image_n * cfg.image_n);
}

static void test_captures_omp_identiques(void)
{
    titre("Captures OpenMP == sequentielles (threads x ordonnancements, avec verification)");
    Config cfg = config(30, 80, 40, 200, 9);
    Monde m = monde(&cfg);
    Resultat r;
    sim_executer(&cfg, &m.g, m.r, &r);

    BilanImages ref;
    CHECK(capture_executer_seq(&cfg, m.r, cfg.nb_robots, &ref) == 0);
    CHECK(ref.nb_images == r.arrives && ref.erreurs == 0);

    int threads[] = {1, 2, 3, 4, 8};
    omp_sched_t types[] = {omp_sched_static, omp_sched_dynamic, omp_sched_guided};
    int tout_ok = 1;
    for (size_t t = 0; t < 5; t++)
        for (size_t s = 0; s < 3; s++)
            for (int chunk = 0; chunk <= 2; chunk += 2) {
                BilanImages b;
                omp_set_num_threads(threads[t]);
                omp_set_schedule(types[s], chunk);
                if (capture_executer_omp(&cfg, m.r, cfg.nb_robots, &b) != 0 ||
                    b.nb_images != ref.nb_images || b.octets_bruts != ref.octets_bruts ||
                    b.octets_comp != ref.octets_comp || b.empreinte != ref.empreinte || b.erreurs != 0) {
                    printf("    difference : threads %d schedule %zu chunk %d\n", threads[t], s, chunk);
                    tout_ok = 0;
                }
            }
    CHECK(tout_ok);
    liberer(&m);
}

static void test_config_images(void)
{
    titre("Configuration : cles IMAGES / IMAGE_N / VERIF");
    Config c;
    config_defaut(&c);
    CHECK(c.images == 1 && c.image_n == 64 && c.verifier == 0);
    CHECK(config_lire("tests/config_dense.txt", &c) == 0);
    CHECK(c.image_n == 16 && c.verifier == 1 && c.nb_robots == 60);
    config_defaut(&c);
    c.image_n = 0;
    CHECK(config_valider(&c) == -1);
    config_defaut(&c);
    c.images = 2;
    CHECK(config_valider(&c) == -1);
}

int main(void)
{
    test_simulation_omp_identique();
    test_ordre_arrivee();
    test_capture_deterministe();
    test_captures_omp_identiques();
    test_config_images();
    printf("\n%d verifications, %d echec(s)\n", nb_tests, nb_echecs);
    return nb_echecs == 0 ? 0 : 1;
}
