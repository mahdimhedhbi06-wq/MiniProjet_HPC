# Mini-projet HPC : simulation de coordination de robots et traitement d'images

ISSAT Sousse — 3ᵉ année LISI — AU 2026/2027.
Des robots se déplacent sur une grille sans collision ; en arrivant à leur cible, chacun capture une image
et la compresse en RLE. Le projet existe en trois versions : **séquentielle**, **OpenMP** et **MPI**.

## Objectifs

- Algorithme de coordination **sans collision, correct et déterministe** (même graine ⇒ même résultat dans les trois versions).
- Compression/décompression **RLE** dont la sortie est de taille variable, parallélisée par blocs.
- Mesure rigoureuse des performances : temps, accélération S = T_seq / T_par, efficacité E = S / p.

## Technologies

C (gnu11) · OpenMP · MPI (Open MPI 5.0.10) · gcc 15.2 · Make · Ubuntu.

## Installation

```bash
sudo apt install build-essential openmpi-bin libopenmpi-dev
```

Pour régénérer le rapport PDF (facultatif) : `gnuplot`, `python3` et `firefox`.
Pour les tests mémoire : `sudo apt install valgrind` (ou une copie locale dans `~/.local/bin`, que les scripts trouvent).
Pour l'interface graphique des tests : `python3-gi` et GTK 4 (présents sur Ubuntu Desktop).

## Compilation

```bash
make seq       # ./main_seq      (simulation + images, séquentiel)
make openmp    # ./main_openmp   (OpenMP)
make mpi       # ./main_mpi      (MPI, robot-chef)
make rle       # ./rle_seq ./rle_openmp ./rle_mpi (compression RLE seule)
make all       # tout
make clean
```

## Exécution

```bash
./main_seq                                         # data/config.txt, avec affichage
./main_seq --config data/config_demo.txt           # démonstration 10 x 10, 3 robots
./main_openmp 8 --config data/config_perf.txt --quiet
mpirun -np 4 ./main_mpi --config data/config_perf.txt --quiet

./rle_seq --width 4096 --height 4096 --block 16
./rle_openmp --threads 8 --schedule dynamic
mpirun -np 4 ./rle_mpi --block 16
```

| Option | Effet |
|---|---|
| `--config f` | fichier de configuration (défaut `data/config.txt`) |
| `--quiet` | désactive l'affichage — **obligatoire pour toute mesure** |
| `--no-images` | simulation seule, sans captures |
| `--verify` | décompresse et compare chaque image (plus lent) |
| `N` (entier seul, OpenMP) | nombre de threads : `./main_openmp 8` |
| `--schedule s`, `--chunk n` | OpenMP : `static`, `dynamic` ou `guided` pour les captures |
| `--sim-threads n` | OpenMP : threads de la simulation seule (les images gardent `N`) |

### Paramètres (`data/config.txt`)

| Clé | Rôle | Exemple |
|---|---|---|
| `N` | grille N × N | 20 |
| `NB_ROBOTS` | nombre de robots | 5 |
| `NB_ITERATIONS` | itérations maximales | 50 |
| `NB_OBSTACLES` | obstacles placés avec la graine | 15 |
| `SEUIL_BLOCAGE` | K : un robot immobile plus de K itérations devient `BLOQUE` | 5 |
| `GRAINE` | graine du générateur (reproductibilité) | 42 |
| `AFFICHAGE` | 1 = afficher la grille | 1 |
| `IMAGES` *(option)* | 1 = les robots arrivés capturent et compressent une image | 1 |
| `IMAGE_N` *(option)* | largeur des images ; hauteur = 1 à 4 × la largeur selon le robot | 64 |
| `VERIF` *(option)* | 1 = vérifier chaque image par décompression | 0 |

Jeux fournis : `config.txt` (test de correction), `config_demo.txt` (affichage), `config_perf.txt`
(N = 1000, 1000 robots, images 512), `config_perf_grand.txt` (100 000 robots, simulation seule).
La somme *obstacles + 2 × robots* doit rester ≤ 50 % de la grille.

## Architecture

```
include/ src/      modules C (un .h par module)
  config  grid  robot  utils      configuration, grille, robots, aléatoire reproductible, chronomètre
  simulation                      les 3 phases d'une itération (proposition, validation, mise à jour)
  simulation_omp / simulation_mpi versions parallèles de la boucle
  image  rle  rle_omp  rle_mpi    images PGM, RLE séquentiel (+ format), OpenMP, MPI
  capture  capture_omp  capture_mpi   intégration robots + RLE
  sim_cli  main_seq  main_openmp  main_mpi
data/      fichiers de configuration        tests/     tests automatiques
results/   mesures brutes (CSV)             scripts/   campagnes de mesures
rapport/   rapport PDF et son générateur    old/       anciens binaires du prototype
```

`src/main.c` est le prototype initial : il n'est plus compilé et peut être supprimé.

### Une itération de la simulation

1. **Proposition** (parallélisable) — chaque robot lit la grille et propose une case : meilleure case libre vers la cible, sinon une case occupée qui rapproche.
2. **Validation** (coordinateur, séquentielle) — règles répétées jusqu'à stabilité : conflit de destination ⇒ le plus petit identifiant avance ; échange interdit ⇒ le plus grand identifiant reste ; on n'entre pas dans une case dont l'occupant ne part pas.
3. **Mise à jour synchronisée** de la grille ; un robot immobile plus de K itérations devient `BLOQUE`.

### Intégration robots + RLE

Les images ne dépendent pas des déplacements : elles sont capturées et compressées après la simulation, dans l'ordre d'arrivée,
chaque robot (graine = f(identifiant)) ayant une image de taille et de complexité différentes — la charge est irrégulière.

### Format RLE

Couples (valeur, nombre ≤ 255). L'image est découpée en **blocs de lignes** ; l'en-tête stocke la taille de chaque bloc, ce qui permet
la décompression parallèle et le calcul des positions d'écriture (somme préfixe). Les séquences coupées à une frontière de bloc ne sont pas
fusionnées : perte de compacité de 0,09 % avec 16 lignes par bloc (voir le rapport).

## Explication de MPI

| Fonction | Où | Pourquoi |
|---|---|---|
| `MPI_Init/Comm_rank/Comm_size/Finalize` | partout | démarrer, identifier le processus, connaître P |
| `MPI_Bcast` | config ; positions validées ; dimensions de l'image | un processus connaît une donnée que tous doivent avoir |
| `MPI_Gatherv` | propositions des robots vers le chef ; tailles puis octets compressés (RLE) | les contributions n'ont pas toutes la même taille |
| `MPI_Scatterv` | RLE : distribution des lignes (compression) et des octets compressés (décompression) | tailles inégales quand le nombre de blocs n'est pas multiple de P |
| `MPI_Allreduce` | RLE : détection d'une erreur par n'importe quel rang | éviter qu'un processus attende indéfiniment |
| `MPI_Reduce` | bilan des captures | additionner les résultats partiels |
| `MPI_Barrier`, `MPI_Wtime` | mesures | temps = celui du processus le plus lent |

`MPI_Send/Recv` ne sont pas utilisés : les collectives suffisent. **Simulation (robot-chef)** : chaque processus calcule les propositions de son groupe de
robots → `MPI_Gatherv` chez le rang 0 → validation par le chef → `MPI_Bcast` des positions validées → mise à jour identique sur chaque copie de la grille.

## Tests

```bash
make test        # 41 (simulation) + 83 (RLE) + 45 (OpenMP == séquentiel) vérifications
make test-mpi    # 36 exécutions RLE + 24 exécutions simulation, avec 1 à 8 processus
```

**Interface graphique** (liste des suites, ✔/✘, journal en direct, résumé) :

```bash
make test-gui                       # ou : python3 tests/gui_tests.py
python3 tests/gui_tests.py --cli    # sans fenêtre, résumé en texte (--cli unit asan-mpi : suites choisies)
```

**Tests mémoire** (résultats parallèles toujours comparés au séquentiel) :

```bash
make test-asan       # AddressSanitizer + UBSan : unitaires, OpenMP 1-8 threads, MPI 1-8 processus
make test-valgrind   # valgrind : séquentiel, OpenMP, MPI (erreurs mémoire et fuites)
```

*Open MPI + AddressSanitizer :* sans précaution, `MPI_Init` plante (SEGV à l'adresse 0xc). La cause est le
composant UCX d'Open MPI ; il faut désactiver **deux** composants, `OMPI_MCA_pml=ob1` **et** `OMPI_MCA_osc='^ucx'`
(l'un sans l'autre ne suffit pas). Les scripts le font ; cela ne change rien pour ce projet (pas de communication unilaterale).
Sous valgrind, un avertissement interne de PMIx (`writev` d'octets non initialisés) est supprimé par `tests/mpi_valgrind.supp`,
et seules les fuites passant par notre code sont retenues (les fuites internes d'Open MPI sont ignorées).

Les tests couvrent : un robot, plusieurs robots, obstacles, conflits (3 robots sur une case), échanges, case occupée, convoi, robots bloqués,
arrivée à destination, limite d'itérations, flux RLE corrompus, et surtout l'**identité** des résultats parallèles et séquentiels
(empreinte de l'état final des robots et des flux compressés) pour plusieurs nombres de threads et de processus.

## Évaluation des performances

Machine : Intel Core i7-13620H (6 cœurs performants à 2 threads + 4 cœurs économes = 16 threads), 14 Go, Ubuntu, gcc `-O2`, Open MPI 5.0.10.
Moyenne de 5 lancements indépendants (10 exécutions chacun pour le RLE). Données brutes : `results/*.csv`. Détails et analyse : `rapport/rapport.pdf`.

**RLE, image 4096 × 4096, blocs de 16 lignes (compression)**

| Version | p | Temps (ms) | S | E |
|---|---|---|---|---|
| Séquentiel | 1 | 17,97 | 1,00 | 1,00 |
| OpenMP | 2 / 4 / 8 / 16 | 13,83 / 7,17 / 4,68 / 4,35 | 1,30 / 2,51 / 3,84 / 4,13 | 0,65 / 0,63 / 0,48 / 0,26 |
| MPI | 2 / 4 / 8 | 17,85 / 9,11 / 7,14 | 1,01 / 1,97 / 2,52 | 0,50 / 0,49 / 0,31 |

**Simulation + images** (N = 1000, 1000 robots, 942 images ≈ 617 Mo, séquentiel : 1,855 s dont 0,077 s de simulation)

| Version | Simulation | Images | Total | S total |
|---|---|---|---|---|
| OpenMP 8 threads, `static` | 337 ms | 0,329 s | 0,666 s | 2,78 |
| OpenMP 8 threads, images en `dynamic` | — | 0,261 s (S = 6,80) | — | — |
| MPI 8 processus | 89 ms | 0,362 s | 0,451 s | 4,11 |
| OpenMP : 8 threads pour les images, **1** pour la simulation | 85 ms | 0,246 s | 0,331 s | **5,60** |
| OpenMP : 16 threads pour les images, 1 pour la simulation | 73 ms | 0,147 s | 0,220 s | **8,43** |

## Résultats et limites

- Les **captures d'images** se parallélisent très bien (S = 5,4 à 8 threads `static`, 6,8 en `dynamic`) : travail indépendant et irrégulier.
  `dynamic` bat `static` car les cœurs de ce processeur ne sont pas identiques (vérifié avec des threads épinglés).
- La **simulation des déplacements** ne gagne presque rien : la phase parallélisable ne représente que 25–28 % du temps (validation : 51–63 %, séquentielle),
  donc l'accélération maximale est ≈ 1,3 (loi d'Amdahl). Sur l'instance de 100 000 robots on mesure S ≈ 1,06 à 2 threads/processus puis une **dégradation**
  (OpenMP 8 threads : S = 0,76 ; MPI 8 processus : S = 0,64) : coûts de synchronisation/communication supérieurs au travail gagné. D'où l'option `--sim-threads`.
- **MPI** est moins efficace qu'OpenMP pour le RLE seul (il faut distribuer et rassembler l'image) ; il aurait tout son intérêt sur plusieurs machines, ce que ce banc d'essai monoposte ne mesure pas.
- Heuristique de déplacement **gloutonne** : un obstacle concave peut piéger un robot (état `BLOQUE` définitif) ; les trajets ne sont pas optimaux.
- Machine unique, cœurs hétérogènes, gouverneur `powersave` : la dispersion entre lancements atteint 10 à 30 %. Les durées de l'ordre de la milliseconde ou moins sont inexploitables.
- Mémoire : les trois versions sont propres sous AddressSanitizer/UBSan (3 + 12 + 32 exécutions) et sous valgrind (4 + 5 + 6 exécutions), résultats identiques au séquentiel.
  Réserves : l'analyse MPI ignore les défauts internes d'Open MPI ; ThreadSanitizer n'a pas été utilisé (les accès concurrents ne sont donc validés que par l'identité des résultats).

## Reproduire les mesures et le rapport

```bash
make all
bash scripts/bench_rle.sh        # RLE       -> results/bench_rle.csv
bash scripts/bench_sim.sh        # simulation -> results/bench_sim.csv
python3 rapport/generer_rapport.py   # -> rapport/rapport.pdf
```
