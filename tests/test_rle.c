/*
 * Tests de la compression RLE (sequentiel + OpenMP).
 * La version MPI est testee par tests/test_rle_mpi.sh.
 * Lancer depuis la racine du projet :  make test
 */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "image.h"
#include "rle.h"
#include "utils.h"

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

static int memes_flux(const FluxRLE *a, const FluxRLE *b)
{
    return a->taille == b->taille && memcmp(a->donnees, b->donnees, a->taille) == 0;
}

/* ------------------------------------------------------------------ */

static void test_encoder_exemples(void)
{
    titre("Codage d'un bloc : exemples simples");
    uint8_t src1[] = {5, 5, 5, 7};
    uint8_t dst[16];
    size_t n = rle_encoder_bloc(src1, 4, dst);
    CHECK(n == 4);
    CHECK(dst[0] == 5 && dst[1] == 3 && dst[2] == 7 && dst[3] == 1);

    CHECK(rle_encoder_bloc(src1, 0, dst) == 0);       /* bloc vide */

    uint8_t un[] = {9};
    CHECK(rle_encoder_bloc(un, 1, dst) == 2 && dst[0] == 9 && dst[1] == 1);
}

static void test_sequence_longue_decoupee(void)
{
    titre("Sequence de 600 pixels identiques : decoupee en 255 + 255 + 90");
    uint8_t *src = malloc(600);
    uint8_t *dst = malloc(1200);
    memset(src, 42, 600);
    size_t n = rle_encoder_bloc(src, 600, dst);
    CHECK(n == 6);
    CHECK(dst[0] == 42 && dst[1] == 255 && dst[3] == 255 && dst[5] == 90);

    uint8_t *retour = malloc(600);
    CHECK(rle_decoder_bloc(dst, n, retour, 600) == 0);
    CHECK(memcmp(src, retour, 600) == 0);

    /* Pile 255 puis 256 : cas limites. */
    CHECK(rle_encoder_bloc(src, 255, dst) == 2 && dst[1] == 255);
    CHECK(rle_encoder_bloc(src, 256, dst) == 4 && dst[1] == 255 && dst[3] == 1);
    free(src); free(dst); free(retour);
}

static void test_decoder_donnees_invalides(void)
{
    titre("Decodage : donnees corrompues refusees");
    uint8_t out[10];
    uint8_t impair[] = {1, 2, 3};
    uint8_t zero[] = {1, 0};
    uint8_t trop[] = {1, 200, 2, 200};
    uint8_t court[] = {1, 3};
    CHECK(rle_decoder_bloc(impair, 3, out, 3) == -1);     /* longueur impaire */
    CHECK(rle_decoder_bloc(zero, 2, out, 1) == -1);       /* nombre = 0       */
    CHECK(rle_decoder_bloc(trop, 4, out, 10) == -1);      /* depasse          */
    CHECK(rle_decoder_bloc(court, 2, out, 5) == -1);      /* trop court       */
    CHECK(rle_decoder_bloc(court, 2, out, 3) == 0);
}

static void test_aller_retour_seq(void)
{
    titre("Aller-retour sequentiel : plusieurs tailles de bloc, hauteur non divisible");
    int blocs[] = {1, 2, 7, 16, 76, 77, 500};
    Image img;
    CHECK(image_creer(&img, 100, 77) == 0);
    image_generer(&img, 7);
    for (size_t k = 0; k < sizeof blocs / sizeof blocs[0]; k++) {
        FluxRLE f;
        Image retour;
        CHECK(rle_compresser_seq(&img, blocs[k], &f) == 0);
        CHECK(rle_decompresser_seq(&f, &retour) == 0);
        CHECK(image_egales(&img, &retour));
        image_detruire(&retour);
        rle_liberer(&f);
    }
    image_detruire(&img);
}

static void test_cas_particuliers(void)
{
    titre("Cas particuliers : 1 pixel, 1 ligne, 1 colonne, image uniforme");
    int dims[][2] = {{1, 1}, {50, 1}, {1, 50}, {255, 3}, {256, 1}};
    for (size_t k = 0; k < sizeof dims / sizeof dims[0]; k++) {
        Image img, retour;
        FluxRLE f;
        image_creer(&img, dims[k][0], dims[k][1]);
        memset(img.pixels, 200, (size_t)dims[k][0] * dims[k][1]);
        CHECK(rle_compresser_seq(&img, 1, &f) == 0);
        CHECK(rle_decompresser_seq(&f, &retour) == 0);
        CHECK(image_egales(&img, &retour));
        image_detruire(&retour);
        rle_liberer(&f);
        image_detruire(&img);
    }
}

static void test_bruit_pire_cas(void)
{
    titre("Bruit (aucune repetition) : taille = en-tete + 2 x pixels, aller-retour exact");
    Image img, retour;
    FluxRLE f;
    image_creer(&img, 64, 64);
    Alea a;
    alea_init(&a, 3);
    for (int i = 0; i < 64 * 64; i++) {
        /* deux pixels voisins sont toujours differents */
        img.pixels[i] = (uint8_t)((i % 2) ? 1 + alea_entier(&a, 100) : 150 + alea_entier(&a, 100));
    }
    CHECK(rle_compresser_seq(&img, 8, &f) == 0);
    CHECK(f.taille == rle_taille_entete(8) + 2 * 64 * 64);
    CHECK(rle_decompresser_seq(&f, &retour) == 0);
    CHECK(image_egales(&img, &retour));
    image_detruire(&retour);
    rle_liberer(&f);
    image_detruire(&img);
}

static void test_frontiere_de_blocs(void)
{
    titre("Frontiere de blocs : une sequence coupee donne un flux un peu plus grand, mais exact");
    Image img, retour;
    FluxRLE un, plusieurs;
    image_creer(&img, 100, 40);
    memset(img.pixels, 9, 100 * 40);              /* 4000 pixels identiques */
    CHECK(rle_compresser_seq(&img, 40, &un) == 0);
    CHECK(rle_compresser_seq(&img, 1, &plusieurs) == 0);
    /* 4000 = 15*255 + 175 -> 16 couples ; avec 40 blocs de 100 : 40 couples. */
    CHECK(un.taille == rle_taille_entete(1) + 2 * 16);
    CHECK(plusieurs.taille == rle_taille_entete(40) + 2 * 40);
    CHECK(rle_decompresser_seq(&plusieurs, &retour) == 0);
    CHECK(image_egales(&img, &retour));
    image_detruire(&retour);
    rle_liberer(&un);
    rle_liberer(&plusieurs);
    image_detruire(&img);
}

static void test_omp_identique_au_sequentiel(void)
{
    titre("OpenMP : flux identique au sequentiel (threads x blocs x ordonnancement)");
    Image img;
    image_creer(&img, 300, 211);
    image_generer(&img, 11);

    int blocs[] = {1, 4, 7, 50, 211};
    int threads[] = {1, 2, 3, 4, 8};
    omp_sched_t types[] = {omp_sched_static, omp_sched_dynamic, omp_sched_guided};
    int tout_ok = 1, retour_ok = 1;

    for (size_t b = 0; b < sizeof blocs / sizeof blocs[0]; b++) {
        FluxRLE ref;
        rle_compresser_seq(&img, blocs[b], &ref);
        for (size_t t = 0; t < sizeof threads / sizeof threads[0]; t++) {
            for (size_t s = 0; s < 3; s++) {
                omp_set_num_threads(threads[t]);
                omp_set_schedule(types[s], 0);
                FluxRLE f;
                Image retour;
                if (rle_compresser_omp(&img, blocs[b], &f) != 0 || !memes_flux(&f, &ref))
                    tout_ok = 0;
                if (rle_decompresser_omp(&f, &retour) != 0 || !image_egales(&img, &retour))
                    retour_ok = 0;
                else
                    image_detruire(&retour);
                rle_liberer(&f);
            }
        }
        rle_liberer(&ref);
    }
    CHECK(tout_ok);
    CHECK(retour_ok);
    image_detruire(&img);
}

static void test_flux_invalides(void)
{
    titre("Flux invalide (signature, troncature, corruption) : decompression refusee");
    Image img, retour;
    FluxRLE f;
    image_creer(&img, 50, 20);
    image_generer(&img, 5);
    rle_compresser_seq(&img, 5, &f);

    FluxRLE copie = {malloc(f.taille), f.taille};
    memcpy(copie.donnees, f.donnees, f.taille);
    copie.donnees[0] = 'X';                                   /* mauvaise signature */
    CHECK(rle_decompresser_seq(&copie, &retour) == -1);

    memcpy(copie.donnees, f.donnees, f.taille);
    copie.taille = f.taille - 1;                              /* flux tronque */
    CHECK(rle_decompresser_seq(&copie, &retour) == -1);
    CHECK(rle_decompresser_omp(&copie, &retour) == -1);

    copie.taille = 10;                                        /* en-tete incomplet */
    CHECK(rle_decompresser_seq(&copie, &retour) == -1);

    copie.taille = f.taille;
    memcpy(copie.donnees, f.donnees, f.taille);
    copie.donnees[copie.taille - 1] = 0;                      /* dernier nombre = 0 */
    CHECK(rle_decompresser_seq(&copie, &retour) == -1);
    CHECK(rle_decompresser_omp(&copie, &retour) == -1);

    free(copie.donnees);
    rle_liberer(&f);
    image_detruire(&img);
}

static void test_plage_blocs(void)
{
    titre("Repartition des blocs : contigue, complete, sans chevauchement");
    int tout_ok = 1;
    for (int nb = 0; nb <= 40; nb++) {
        for (int p = 1; p <= 9; p++) {
            int suivant = 0, min = 1 << 30, max = 0;
            for (int r = 0; r < p; r++) {
                int b0, b1;
                rle_plage_blocs(nb, p, r, &b0, &b1);
                if (b0 != suivant) tout_ok = 0;
                suivant = b1;
                if (b1 - b0 < min) min = b1 - b0;
                if (b1 - b0 > max) max = b1 - b0;
            }
            if (suivant != nb || max - min > 1) tout_ok = 0;
        }
    }
    CHECK(tout_ok);

    uint32_t tailles[] = {3, 0, 5, 2};
    size_t off[5];
    rle_prefixe(tailles, 4, off);
    CHECK(off[0] == 0 && off[1] == 3 && off[2] == 3 && off[3] == 8 && off[4] == 10);
}

static void test_pgm(void)
{
    titre("Fichiers PGM : ecriture puis lecture (P5), lecture P2 avec commentaire");
    Image img, lu;
    image_creer(&img, 37, 19);
    image_generer(&img, 2);
    CHECK(pgm_ecrire("build/test_image.pgm", &img) == 0);
    CHECK(pgm_lire("build/test_image.pgm", &lu) == 0);
    CHECK(image_egales(&img, &lu));
    image_detruire(&lu);
    image_detruire(&img);

    FILE *f = fopen("build/test_p2.pgm", "w");
    fprintf(f, "P2\n# commentaire\n3 2\n255\n0 10 20\n30 40 255\n");
    fclose(f);
    CHECK(pgm_lire("build/test_p2.pgm", &lu) == 0);
    CHECK(lu.largeur == 3 && lu.hauteur == 2);
    CHECK(lu.pixels[0] == 0 && lu.pixels[4] == 40 && lu.pixels[5] == 255);
    image_detruire(&lu);

    CHECK(pgm_lire("build/n_existe_pas.pgm", &lu) == -1);
    f = fopen("build/test_mauvais.pgm", "w");
    fprintf(f, "P9\n1 1\n255\n0\n");
    fclose(f);
    CHECK(pgm_lire("build/test_mauvais.pgm", &lu) == -1);
}

static void test_generateur(void)
{
    titre("Generateur d'images : reproductible, taux de compression varie");
    Image a, b, c;
    image_creer(&a, 512, 512);
    image_creer(&b, 512, 512);
    image_creer(&c, 512, 512);
    image_generer(&a, 42);
    image_generer(&b, 42);
    image_generer(&c, 43);
    CHECK(image_egales(&a, &b));
    CHECK(!image_egales(&a, &c));

    /* Les bandes de la 1re image n'ont pas toutes le meme taux de compression. */
    FluxRLE f;
    size_t min = (size_t)-1, max = 0;
    for (int bande = 0; bande < 16; bande++) {
        Image morceau;
        image_creer(&morceau, 512, 32);
        memcpy(morceau.pixels, a.pixels + (size_t)bande * 32 * 512, 32 * 512);
        rle_compresser_seq(&morceau, 32, &f);
        if (f.taille < min) min = f.taille;
        if (f.taille > max) max = f.taille;
        rle_liberer(&f);
        image_detruire(&morceau);
    }
    CHECK(max > 3 * min);
    image_detruire(&a);
    image_detruire(&b);
    image_detruire(&c);
}

int main(void)
{
    test_encoder_exemples();
    test_sequence_longue_decoupee();
    test_decoder_donnees_invalides();
    test_aller_retour_seq();
    test_cas_particuliers();
    test_bruit_pire_cas();
    test_frontiere_de_blocs();
    test_omp_identique_au_sequentiel();
    test_flux_invalides();
    test_plage_blocs();
    test_pgm();
    test_generateur();

    printf("\n%d verifications, %d echec(s)\n", nb_tests, nb_echecs);
    return nb_echecs == 0 ? 0 : 1;
}
