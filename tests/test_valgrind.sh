#!/bin/bash
# Tests sous valgrind (erreurs memoire + fuites).
# Usage (depuis la racine) :  bash tests/test_valgrind.sh seq | omp | mpi
# Sortie avec le code 77 si valgrind n'est pas installe : sudo apt install valgrind
# (variable VALGRIND pour indiquer un autre chemin).

set -u
source "$(dirname "$0")/lib_san.sh"
mode=${1:-seq}

VG=${VALGRIND:-$(command -v valgrind || true)}
if [ -z "$VG" ] || [ ! -x "$VG" ]; then
    echo "SKIP valgrind introuvable : sudo apt install valgrind"
    exit 77
fi
echo "valgrind : $($VG --version) ($VG)"

# -q : silencieux ; erreur = code 9 ; fuites "definitely lost" seulement (les "still reachable" sont normales)
VGOPT="-q --error-exitcode=9 --leak-check=full --errors-for-leak-kinds=definite --show-leak-kinds=definite"
CFLAGS="-g -O1 -std=gnu11 -Iinclude"
COMMUN="src/config.c src/grid.c src/robot.c src/simulation.c src/utils.c src/image.c src/rle.c src/capture.c src/sim_cli.c"
RLE="src/image.c src/rle.c src/rle_cli.c src/utils.c"
mkdir -p build_vg
export OMPI_MCA_pml=ob1 OMPI_MCA_osc='^ucx'

compiler() {
    local cc=$1 out=$2; shift 2
    $cc $CFLAGS "$@" -o "build_vg/$out" -lm 2>&1 | grep -E "error|warning" && { echo "ECHEC compilation de $out"; exit 1; }
    return 0
}

make -s main_seq >/dev/null || exit 1
case "$mode" in
seq)
    compiler gcc main_seq $COMMUN src/main_seq.c
    compiler gcc rle_seq $RLE src/rle_seq_main.c
    for cfg in data/config_demo.txt tests/config_dense.txt tests/config_moyen.txt; do
        lancer ref ./main_seq --config $cfg --quiet --verify
        lancer sortie $VG $VGOPT ./build_vg/main_seq --config $cfg --quiet --verify
        ok=1
        [ "$LAST_CODE" -eq 0 ] && [ "$(empreintes "$sortie")" = "$(empreintes "$ref")" ] && ! defaut_sanitizer "$sortie" && ok=0
        resultat "main_seq sous valgrind, $cfg" $ok "$sortie"
    done
    lancer sortie $VG $VGOPT ./build_vg/rle_seq --width 300 --height 211 --block 7 --runs 1
    ok=1; [ "$LAST_CODE" -eq 0 ] && echo "$sortie" | grep -q "Aller-retour *: OK" && ! defaut_sanitizer "$sortie" && ok=0
    resultat "rle_seq sous valgrind, image 300x211" $ok "$sortie"
    ;;
omp)
    compiler gcc main_openmp -fopenmp $COMMUN src/simulation_omp.c src/capture_omp.c src/main_openmp.c
    compiler gcc rle_openmp -fopenmp $RLE src/rle_omp.c src/rle_omp_main.c
    for cfg in tests/config_dense.txt tests/config_moyen.txt; do
        lancer ref ./main_seq --config $cfg --quiet --verify
        for t in 1 4; do
            lancer sortie $VG $VGOPT ./build_vg/main_openmp $t --schedule dynamic --config $cfg --quiet --verify
            ok=1
            [ "$LAST_CODE" -eq 0 ] && [ "$(empreintes "$sortie")" = "$(empreintes "$ref")" ] && ! defaut_sanitizer "$sortie" && ok=0
            resultat "main_openmp $t threads sous valgrind, $cfg" $ok "$sortie"
        done
    done
    lancer sortie $VG $VGOPT ./build_vg/rle_openmp --width 300 --height 211 --block 7 --runs 1 --threads 4
    ok=1; [ "$LAST_CODE" -eq 0 ] && echo "$sortie" | grep -q "Flux = sequentiel *: OK" && ! defaut_sanitizer "$sortie" && ok=0
    resultat "rle_openmp 4 threads sous valgrind" $ok "$sortie"
    ;;
mpi)
    SUPP=/usr/share/openmpi/openmpi-valgrind.supp
    [ -f "$SUPP" ] && VGOPT="$VGOPT --suppressions=$SUPP"
    VGOPT="$VGOPT --suppressions=tests/mpi_valgrind.supp --errors-for-leak-kinds=none"
    # Les fuites internes d'Open MPI sont hors sujet : on ne retient que celles dont la pile
    # contient un de NOS fichiers (src/*.c) sans passer par une bibliotheque Open MPI.
    fuite_chez_nous() { echo "$1" | awk 'BEGIN{RS="";FS="\n"} /definitely lost/ && !/libmpi|libopen-pal|libpmix|libprrte|libevent|libhwloc|libucx/ && /\((rle|rle_mpi|rle_mpi_main|image|capture|capture_mpi|simulation|simulation_mpi|main_mpi|sim_cli|grid|robot|config|utils)\.c:/ {print; f=1} END{exit !f}'; }
    compiler mpicc main_mpi $COMMUN src/simulation_mpi.c src/capture_mpi.c src/main_mpi.c
    compiler mpicc rle_mpi $RLE src/rle_mpi.c src/rle_mpi_main.c
    for np in 1 2 4; do
        lancer sortie mpirun --oversubscribe -np $np $VG $VGOPT ./build_vg/rle_mpi --width 300 --height 211 --block 7 --runs 1
        ok=1
        [ "$LAST_CODE" -eq 0 ] && echo "$sortie" | grep -q "Flux = sequentiel *: OK" && ! defaut_sanitizer "$sortie" && ! fuite_chez_nous "$sortie" >/dev/null && ok=0
        resultat "rle_mpi np=$np sous valgrind" $ok "$sortie"
    done
    lancer ref ./main_seq --config tests/config_dense.txt --quiet --verify
    for np in 1 2 4; do
        lancer sortie mpirun --oversubscribe -np $np $VG $VGOPT ./build_vg/main_mpi --config tests/config_dense.txt --quiet --verify
        ok=1
        [ "$LAST_CODE" -eq 0 ] && [ "$(empreintes "$sortie")" = "$(empreintes "$ref")" ] && ! defaut_sanitizer "$sortie" && ! fuite_chez_nous "$sortie" >/dev/null && ok=0
        resultat "main_mpi np=$np sous valgrind" $ok "$sortie"
    done
    ;;
*)
    echo "usage : bash tests/test_valgrind.sh seq|omp|mpi"; exit 2 ;;
esac
fin
