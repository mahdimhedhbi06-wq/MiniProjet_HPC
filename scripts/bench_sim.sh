#!/bin/bash
# Campagne de mesures de la simulation + images (affichage desactive, 5 lancements).
# Lancer depuis la racine :  bash scripts/bench_sim.sh   (apres 'make seq openmp mpi')
# Produit results/bench_sim.csv. Chaque execution est comparee a la version
# sequentielle (empreintes de la simulation et des images identiques).

set -u
OUT=results/bench_sim.csv
mkdir -p results
# SECTIONS="S5" ne relance que la section S5 et AJOUTE au fichier ; sans SECTIONS : tout.
voulu() { [ -z "${SECTIONS:-}" ] || [[ " $SECTIONS " == *" $1 "* ]]; }
if [ -z "${SECTIONS:-}" ] || [ ! -f "$OUT" ]; then
  echo "experience,version,p,ordonnancement,chunk,config,t_sim,t_img,t_total,iterations,arrives,bloques,identique" > "$OUT"
fi

champ() { echo "$1" | sed -nE "s/^$2 *: *([0-9a-f.]+).*/\1/p" | head -1; }

declare -A REF_SIM REF_IMG
for cfg in perf perf_grand; do
  s=$(./main_seq --config data/config_$cfg.txt --quiet)
  REF_SIM[$cfg]=$(champ "$s" "Empreinte simulation"); REF_IMG[$cfg]=$(champ "$s" "Empreinte images")
done

run() {   # experience version p sched chunk cfg commande...
  local exp=$1 ver=$2 p=$3 sched=$4 chunk=$5 cfg=$6; shift 6
  local s; s=$("$@" 2>&1); local code=$?
  local es=$(champ "$s" "Empreinte simulation") ei=$(champ "$s" "Empreinte images")
  local ts=$(champ "$s" "Temps simulation") ti=$(champ "$s" "Temps images") tt=$(champ "$s" "Temps total")
  [ -z "$ti" ] && { ti=0; tt=$ts; }
  local ok=oui
  [ $code -ne 0 ] && ok=NON
  [ "$es" != "${REF_SIM[$cfg]}" ] && ok=NON
  [ "$cfg" = perf ] && [ "$ei" != "${REF_IMG[$cfg]}" ] && ok=NON
  echo "$exp,$ver,$p,$sched,$chunk,$cfg,$ts,$ti,$tt,$(champ "$s" "Iterations executees"),$(champ "$s" "Robots arrives"),$(champ "$s" "Robots bloques"),$ok" >> "$OUT"
  echo "  $exp $ver p=$p $sched cfg=$cfg -> sim=${ts}s img=${ti}s ok=$ok"
}
C=data/config_perf.txt; G=data/config_perf_grand.txt

if voulu S1; then
echo "== S1. Instance perf (N=1000, 1000 robots, images 512) =="
for l in 1 2 3 4 5; do
  run S1_$l seq 1 - 0 perf ./main_seq --config $C --quiet
  for p in 1 2 4 8 16; do
    run S1_$l openmp $p static 0 perf ./main_openmp $p --schedule static --config $C --quiet
  done
  for p in 1 2 4 8; do
    run S1_$l mpi $p - 0 perf mpirun -np $p ./main_mpi --config $C --quiet
  done
done
fi

if voulu S2; then
echo "== S2. Ordonnancement des captures (8 threads) =="
for l in 1 2 3 4 5; do
  for sch in "static 0" "static 1" "dynamic 0" "dynamic 8" "guided 0"; do
    set -- $sch
    run S2_$l openmp 8 $1 $2 perf ./main_openmp 8 --schedule $1 --chunk $2 --config $C --quiet
  done
done
fi

if voulu S3; then
echo "== S3. Tres grande instance (100 000 robots, simulation seule) =="
for l in 1 2 3 4 5; do
  run S3_$l seq 1 - 0 perf_grand ./main_seq --config $G --quiet
  for p in 1 2 4 8; do
    run S3_$l openmp $p static 0 perf_grand ./main_openmp $p --config $G --quiet
  done
  for p in 2 4 8; do
    run S3_$l mpi $p - 0 perf_grand mpirun -np $p ./main_mpi --config $G --quiet
  done
done
fi

if voulu S4; then
echo "== S4. Coeurs hybrides : 4 P + 4 E epingles, captures static vs dynamic =="
for l in 1 2 3 4 5; do
  run S4_$l openmp-4P4E 8 static 0 perf taskset -c 0,2,4,6,12,13,14,15 ./main_openmp 8 --schedule static --config $C --quiet
  run S4_$l openmp-4P4E 8 dynamic 0 perf taskset -c 0,2,4,6,12,13,14,15 ./main_openmp 8 --schedule dynamic --config $C --quiet
done
fi
if voulu S5; then
echo "== S5. Moins de threads pour la simulation que pour les images (OpenMP, instance perf) =="
for l in 1 2 3 4 5; do
  for cfg in "8 1" "8 2" "8 4" "16 1" "16 2"; do
    set -- $cfg
    run S5_$l openmp-sim$2 $1 dynamic 0 perf ./main_openmp $1 --sim-threads $2 --schedule dynamic --config $C --quiet
  done
done
fi
echo "Termine : $OUT"
