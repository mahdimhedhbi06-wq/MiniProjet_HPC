#include "utils.h"

#include <math.h>
#include <time.h>

void alea_init(Alea *a, uint32_t graine)
{
    /* On mélange la graine pour que 0, 1, 2... donnent des suites différentes,
     * et on évite l'état 0 (xorshift reste bloqué sur 0). */
    a->etat = graine * 2654435761u + 0x9E3779B9u;
    if (a->etat == 0)
        a->etat = 1;
}

uint32_t alea_suivant(Alea *a)
{
    uint32_t x = a->etat;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a->etat = x;
    return x;
}

int alea_entier(Alea *a, int borne)
{
    return (int)(alea_suivant(a) % (uint32_t)borne);
}

double temps_actuel(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void stats_calculer(const double *valeurs, int n, double *moyenne, double *ecart_type)
{
    double somme = 0.0;
    for (int i = 0; i < n; i++)
        somme += valeurs[i];
    double m = n > 0 ? somme / n : 0.0;

    double carres = 0.0;
    for (int i = 0; i < n; i++)
        carres += (valeurs[i] - m) * (valeurs[i] - m);

    *moyenne = m;
    *ecart_type = n > 1 ? sqrt(carres / (n - 1)) : 0.0;
}
