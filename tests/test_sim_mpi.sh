#!/bin/bash
# Verifie que la simulation MPI (robot-chef) et les captures d'images donnent
# EXACTEMENT les memes resultats que la version sequentielle, pour plusieurs
# nombres de processus et plusieurs configurations.
# Lancer depuis la racine :  make test-mpi

set -u
for f in ./main_seq ./main_mpi; do
    [ -x $f ] || { echo "$f introuvable : lancez 'make seq mpi'"; exit 1; }
done

extraire() { echo "$1" | grep -E "$2" | sed -E 's/.*: *//' ; }

echec=0; total=0
for cfg in data/config.txt data/config_demo.txt tests/config_dense.txt tests/config_moyen.txt; do
  ref=$(./main_seq --config $cfg --quiet --verify 2>&1)
  ref_sim=$(extraire "$ref" "Empreinte simulation")
  ref_img=$(extraire "$ref" "Empreinte images")
  ref_it=$(extraire "$ref" "Iterations executees")
  for np in 1 2 3 4 5 8; do
    total=$((total + 1))
    sortie=$(mpirun --oversubscribe -np $np ./main_mpi --config $cfg --quiet --verify 2>&1); code=$?
    s=$(extraire "$sortie" "Empreinte simulation"); i=$(extraire "$sortie" "Empreinte images")
    n=$(extraire "$sortie" "Iterations executees"); e=$(extraire "$sortie" "Erreurs")
    if [ $code -eq 0 ] && [ -n "$s" ] && [ "$s" = "$ref_sim" ] && [ "$i" = "$ref_img" ] && [ "$n" = "$ref_it" ] && [ "$e" = "0" ]; then
        echo "OK     $cfg np=$np (iterations=$n, empreinte sim=$s)"
    else
        echo "ECHEC  $cfg np=$np (code $code) sim=$s/$ref_sim img=$i/$ref_img it=$n/$ref_it erreurs=$e"
        echo "$sortie" | tail -5 | sed 's/^/        /'
        echec=$((echec + 1))
    fi
  done
done
echo; echo "$total executions, $echec echec(s)"
[ $echec -eq 0 ]
