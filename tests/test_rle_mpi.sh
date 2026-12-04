#!/bin/bash
# Test de la version MPI du RLE avec differents nombres de processus.
# Chaque execution verifie : aller-retour exact ET flux identique au sequentiel.
# Lancer depuis la racine du projet :  make test-mpi

set -u
if [ ! -x ./rle_mpi ]; then
    echo "rle_mpi introuvable : lancez d'abord 'make rle_mpi'"
    exit 1
fi

echec=0
total=0

# image (largeur hauteur bloc) ; les hauteurs ne sont pas multiples des blocs
# exprès, et certains cas ont moins de blocs que de processus.
cas=(
  "300 211 7"
  "100 77 1"
  "64 64 64"
  "50 3 1"
  "512 512 16"
  "17 5 100"
)

for np in 1 2 3 4 5 8; do
  for c in "${cas[@]}"; do
    set -- $c
    total=$((total + 1))
    sortie=$(mpirun --oversubscribe -np "$np" ./rle_mpi --width "$1" --height "$2" --block "$3" --runs 1 2>&1)
    code=$?
    if [ $code -eq 0 ] && echo "$sortie" | grep -q "Aller-retour *: OK" \
                        && echo "$sortie" | grep -q "Flux = sequentiel *: OK"; then
        echo "OK     np=$np image=${1}x${2} bloc=$3"
    else
        echo "ECHEC  np=$np image=${1}x${2} bloc=$3 (code $code)"
        echo "$sortie" | sed 's/^/        /'
        echec=$((echec + 1))
    fi
  done
done

echo
echo "$total executions, $echec echec(s)"
[ $echec -eq 0 ]
