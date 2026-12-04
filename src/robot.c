#include "robot.h"

Robot robot_creer(int id, int x, int y, int cible_x, int cible_y)
{
    Robot r;
    r.id = id;
    r.x = x;
    r.y = y;
    r.cible_x = cible_x;
    r.cible_y = cible_y;
    r.prec_x = -1;              /* pas de case précédente au départ */
    r.prec_y = -1;
    r.etat = EN_ROUTE;
    r.iterations_sans_mouvement = 0;
    r.iteration_arrivee = -1;
    return r;
}

const char *robot_etat_texte(EtatRobot etat)
{
    switch (etat) {
    case EN_ROUTE: return "EN_ROUTE";
    case ARRIVE:   return "ARRIVE";
    case BLOQUE:   return "BLOQUE";
    }
    return "?";
}
