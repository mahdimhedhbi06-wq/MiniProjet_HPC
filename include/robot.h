#ifndef ROBOT_H
#define ROBOT_H

/* États possibles d'un robot. */
typedef enum {
    EN_ROUTE,
    ARRIVE,
    BLOQUE
} EtatRobot;

/* Un robot. Les coordonnées sont (x = ligne, y = colonne). */
typedef struct {
    int id;                       /* identifiant unique (1, 2, 3, ...)           */
    int x, y;                     /* position actuelle                           */
    int cible_x, cible_y;         /* position à atteindre                        */
    int prec_x, prec_y;           /* case précédente (évite les allers-retours)  */
    EtatRobot etat;
    int iterations_sans_mouvement;
    int iteration_arrivee;        /* itération d'arrivée (1, 2, ...) ou -1 */
} Robot;

/* Crée un robot en route vers sa cible. */
Robot robot_creer(int id, int x, int y, int cible_x, int cible_y);

/* Texte de l'état : "EN_ROUTE", "ARRIVE" ou "BLOQUE". */
const char *robot_etat_texte(EtatRobot etat);

#endif
