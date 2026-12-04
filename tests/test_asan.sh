#!/bin/bash
# Tests sous AddressSanitizer + UndefinedBehaviorSanitizer.
# Usage (depuis la racine) :  bash tests/test_asan.sh unit | omp | mpi
#   unit : tests unitaires (simulation, RLE, OpenMP == sequentiel)
#   omp  : main_openmp avec 1/2/4/8 threads, resultats == sequentiel
#   mpi  : rle_mpi et main_mpi (1 a 8 processus), resultats == sequentiel
#
# Open MPI + AddressSanitizer : MPI_Init plante (SEGV a l'adresse 0xc) a cause des
# composants UCX d'Open MPI, qui interceptent la memoire comme ASan. Il faut
# desactiver DEUX composants (pml=ob1 ET osc=^ucx : l'un sans l'autre ne suffit pas).
# Cela ne change rien a MPI pour ce projet (pas de communication unilaterale).

set -u
source "$(dirname "$0")/lib_san.sh"
mode=${1:-unit}

SAN="-g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -std=gnu11 -Iinclude"
COMMUN="src/config.c src/grid.c src/robot.c src/simulation.c src/utils.c src/image.c src/rle.c src/capture.c src/sim_cli.c"
RLE="src/image.c src/rle.c src/rle_cli.c src/utils.c"
mkdir -p build_asan

export UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
export ASAN_OPTIONS=detect_leaks=1
export OMPI_MCA_pml=ob1 OMPI_MCA_osc='^ucx'

compiler() {   # <compilateur> <sortie> sources...
    local cc=$1 out=$2; shift 2
    $cc $SAN "$@" -o "build_asan/$out" -lm 2>&1 | grep -E "error|warning" && { echo "ECHEC compilation de $out"; exit 1; }
    return 0
}

case "$mode" in
unit)
    compiler gcc test_simulation $COMMUN tests/test_simulation.c
    compiler gcc test_rle -fopenmp $RLE src/rle_omp.c tests/test_rle.c
    compiler gcc test_parallele -fopenmp $COMMUN src/simulation_omp.c src/capture_omp.c tests/test_parallele.c
    for t in test_simulation test_rle test_parallele; do
        lancer sortie ./build_asan/$t
        ok=1
        [ "$LAST_CODE" -eq 0 ] && echo "$sortie" | grep -qE "[0-9]+ verifications, 0 echec" && ! defaut_sanitizer "$sortie" && ok=0
        resultat "$t sous ASan/UBSan : $(echo "$sortie" | grep -oE '[0-9]+ verifications' | tail -1)" $ok "$sortie"
    done
    ;;
omp)
    make -s main_seq >/dev/null || exit 1
    compiler gcc main_openmp -fopenmp $COMMUN src/simulation_omp.c src/capture_omp.c src/main_openmp.c
    for cfg in data/config.txt tests/config_dense.txt tests/config_moyen.txt; do
        lancer ref ./main_seq --config $cfg --quiet --verify
        for t in 1 2 4 8; do
            lancer sortie ./build_asan/main_openmp $t --schedule dynamic --config $cfg --quiet --verify
            ok=1
            [ "$LAST_CODE" -eq 0 ] && [ "$(empreintes "$sortie")" = "$(empreintes "$ref")" ] && ! defaut_sanitizer "$sortie" && ok=0
            resultat "main_openmp $t threads, $cfg" $ok "$sortie"
        done
    done
    ;;
mpi)
    export ASAN_OPTIONS=detect_leaks=0       # les fuites internes d'Open MPI sont hors sujet : voir test_valgrind.sh
    make -s main_seq >/dev/null || exit 1
    compiler mpicc rle_mpi $RLE src/rle_mpi.c src/rle_mpi_main.c
    compiler mpicc main_mpi $COMMUN src/simulation_mpi.c src/capture_mpi.c src/main_mpi.c
    for np in 1 2 3 4 8; do
        for img in "300 211 7" "64 64 64" "50 3 1" "17 5 100"; do
            set -- $img
            lancer sortie mpirun --oversubscribe -np $np ./build_asan/rle_mpi --width $1 --height $2 --block $3 --runs 1
            ok=1
            [ "$LAST_CODE" -eq 0 ] && echo "$sortie" | grep -q "Aller-retour *: OK" && echo "$sortie" | grep -q "Flux = sequentiel *: OK" \
                && ! defaut_sanitizer "$sortie" && ok=0
            resultat "rle_mpi np=$np image ${1}x${2} bloc $3" $ok "$sortie"
        done
    done
    for cfg in data/config.txt tests/config_dense.txt tests/config_moyen.txt; do
        lancer ref ./main_seq --config $cfg --quiet --verify
        for np in 1 2 4 8; do
            lancer sortie mpirun --oversubscribe -np $np ./build_asan/main_mpi --config $cfg --quiet --verify
            ok=1
            [ "$LAST_CODE" -eq 0 ] && [ "$(empreintes "$sortie")" = "$(empreintes "$ref")" ] && ! defaut_sanitizer "$sortie" && ok=0
            resultat "main_mpi np=$np, $cfg" $ok "$sortie"
        done
    done
    ;;
*)
    echo "usage : bash tests/test_asan.sh unit|omp|mpi"; exit 2 ;;
esac
fin
