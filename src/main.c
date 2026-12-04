#include <stdio.h>
#define N 10
#define K 5
#define NB_ROBOTS 3

/* Les états possibles d'un robot */
typedef enum {
    EN_ROUTE,
    ARRIVE,
    BLOQUE
} EtatRobot;

/* Les types des cellules de la grille */
typedef enum {
    LIBRE,
    OBSTACLE,
    OCCUPE
} TypeCellule;

/* Structure d'un robot */
typedef struct {
    int id;

    int x;
    int y;

    int cible_x;
    int cible_y;

    EtatRobot etat;

    int iterations_sans_mouvement;

} Robot;
void deplacerRobot(Robot *r, TypeCellule grille[N][N]) {

    if (r->etat != EN_ROUTE)
        return;

    int dx[4] = {0, 0, 0, 0};
    int dy[4] = {0, 0, 0, 0};

    /* Direction principale vers la cible */
    if (r->x < r->cible_x)
        dx[0] = 1;
    else if (r->x > r->cible_x)
        dx[0] = -1;
    else if (r->y < r->cible_y)
        dy[0] = 1;
    else if (r->y > r->cible_y)
        dy[0] = -1;

    /* Directions alternatives */
    dx[1] = 0; dy[1] = 1;
    dx[2] = 0; dy[2] = -1;
    dx[3] = 1; dy[3] = 0;

    int deplace = 0;

    for (int k = 0; k < 4; k++) {

        int nx = r->x + dx[k];
        int ny = r->y + dy[k];

        if (nx >= 0 && nx < N &&
            ny >= 0 && ny < N &&
            grille[nx][ny] == LIBRE) {

            grille[r->x][r->y] = LIBRE;

            r->x = nx;
            r->y = ny;

            grille[r->x][r->y] = OCCUPE;

            deplace = 1;
            break;
        }
    }

    /* Gestion du blocage */
    if (deplace == 1) {
        r->iterations_sans_mouvement = 0;
    }
    else {
        r->iterations_sans_mouvement++;

        if (r->iterations_sans_mouvement > K) {
            r->etat = BLOQUE;
            printf("Robot %d est BLOQUE !\n", r->id);
        }
    }

    /* Vérifier si le robot est arrivé */
    if (r->x == r->cible_x && r->y == r->cible_y) {
        r->etat = ARRIVE;
    }
}
void afficherGrille(TypeCellule grille[N][N]) {

    printf("\nGrille:\n");

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {

            if (grille[i][j] == LIBRE)
                printf(". ");

            else if (grille[i][j] == OBSTACLE)
                printf("# ");

            else if (grille[i][j] == OCCUPE)
                printf("R ");
        }

        printf("\n");
    }
}void proposerDeplacement(Robot *r, TypeCellule grille[N][N],
                         int *nx, int *ny) {

    *nx = r->x;
    *ny = r->y;

    if (r->etat != EN_ROUTE)
        return;

    int dx[4] = {0, 0, 1, -1};
    int dy[4] = {1, -1, 0, 0};

    /* Priorité : avancer vers la cible */
    int ordre[4] = {0, 1, 2, 3};

    if (r->x < r->cible_x) {
        ordre[0] = 2;
        ordre[1] = 0;
        ordre[2] = 1;
        ordre[3] = 3;
    }
    else if (r->x > r->cible_x) {
        ordre[0] = 3;
        ordre[1] = 0;
        ordre[2] = 1;
        ordre[3] = 2;
    }
    else if (r->y < r->cible_y) {
        ordre[0] = 0;
        ordre[1] = 2;
        ordre[2] = 3;
        ordre[3] = 1;
    }
    else if (r->y > r->cible_y) {
        ordre[0] = 1;
        ordre[1] = 2;
        ordre[2] = 3;
        ordre[3] = 0;
    }

    for (int k = 0; k < 4; k++) {
        int d = ordre[k];

        int x = r->x + dx[d];
        int y = r->y + dy[d];

        if (x >= 0 && x < N &&
            y >= 0 && y < N &&
            grille[x][y] != OBSTACLE) {

            *nx = x;
            *ny = y;
            return;
        }
    }
}

int main() {

    TypeCellule grille[N][N];

    /* 1. Initialisation de la grille */
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            grille[i][j] = LIBRE;
        }
    }

    /* 2. Définition des obstacles */
    grille[2][3] = OBSTACLE;
    grille[4][5] = OBSTACLE;

    /* 3. Initialisation des robots */
    Robot robots[NB_ROBOTS] = {
        {1, 0, 0, 5, 5, EN_ROUTE, 0},
        {2, 0, 9, 5, 9, EN_ROUTE, 0},
        {3, 9, 0, 9, 9, EN_ROUTE, 0}
    };

    /* 4. Placement des robots dans la grille */
    for (int i = 0; i < NB_ROBOTS; i++) {
        grille[robots[i].x][robots[i].y] = OCCUPE;
    }
    /* 5. Simulation du déplacement des robots */
/* Phase 1 : propositions des déplacements */

int propositions_x[NB_ROBOTS];
int propositions_y[NB_ROBOTS];

printf("\n=== Propositions des robots ===\n");

for (int i = 0; i < NB_ROBOTS; i++) {

    proposerDeplacement(&robots[i], grille,
                        &propositions_x[i],
                        &propositions_y[i]);

    printf("Robot %d : (%d, %d) -> (%d, %d)\n",
           robots[i].id,
           robots[i].x,
           robots[i].y,
           propositions_x[i],
           propositions_y[i]);
}
    /* 5. Affichage des informations des robots */
    printf("=== Informations des robots ===\n");

    for (int i = 0; i < NB_ROBOTS; i++) {
        printf("Robot %d : Position (%d, %d) -> Cible (%d, %d)\n",
               robots[i].id,
               robots[i].x, robots[i].y,
               robots[i].cible_x, robots[i].cible_y);
    }

    /* 6. Affichage de la grille */
    printf("\n=== Grille initiale ===\n");
    afficherGrille(grille);

    return 0;
}