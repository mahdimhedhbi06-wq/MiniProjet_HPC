#!/bin/bash
# Campagne de mesures du RLE (affichage desactive, 10 executions par configuration).
# Lancer depuis la racine :  bash scripts/bench_rle.sh   (apres 'make rle')
# Produit results/bench_rle.csv

set -u
RUNS=${RUNS:-10}
OUT=results/bench_rle.csv
mkdir -p results
echo "experience,version,p,ordonnancement,chunk,largeur,hauteur,bloc,taille_comp,perte_pct,comp_moy,comp_sd,decomp_moy,decomp_sd,verifie" > "$OUT"

# extrait un champ du bilan imprime par les programmes
champ() { echo "$1" | grep -m1 "$2" ; }

run() {   # experience version p sched chunk W H bloc commande...
  local exp=$1 ver=$2 p=$3 sched=$4 chunk=$5 W=$6 H=$7 B=$8; shift 8
  local sortie; sortie=$("$@" 2>&1); local code=$?
  local taille perte cm cs dm ds ok
  taille=$(champ "$sortie" "Taille compressee" | sed -E 's/.*: ([0-9]+) octets.*/\1/')
  perte=$(champ "$sortie" "Avec un seul bloc" | sed -E 's/.*: ([+-][0-9.]+) %.*/\1/')
  cm=$(champ "$sortie" "Compression  " | sed -E 's/.*: ([0-9.]+) s \+\/- ([0-9.]+).*/\1/')
  cs=$(champ "$sortie" "Compression  " | sed -E 's/.*: ([0-9.]+) s \+\/- ([0-9.]+).*/\2/')
  dm=$(champ "$sortie" "Decompression" | sed -E 's/.*: ([0-9.]+) s \+\/- ([0-9.]+).*/\1/')
  ds=$(champ "$sortie" "Decompression" | sed -E 's/.*: ([0-9.]+) s \+\/- ([0-9.]+).*/\2/')
  ok=oui; [ $code -ne 0 ] && ok=NON
  echo "$exp,$ver,$p,$sched,$chunk,$W,$H,$B,$taille,$perte,$cm,$cs,$dm,$ds,$ok" >> "$OUT"
  echo "  $exp $ver p=$p $sched W=$W B=$B -> comp=${cm}s decomp=${dm}s verifie=$ok"
}

N=4096; B=16

echo "== A. Passage a l'echelle (image ${N}x${N}, bloc $B) : 5 lancements independants =="
for l in 1 2 3 4 5; do
  run A$l seq 1 - 0 $N $N $B ./rle_seq --width $N --height $N --block $B --runs $RUNS
  for p in 1 2 4 8 16; do
    run A$l openmp $p static 0 $N $N $B ./rle_openmp --threads $p --schedule static --width $N --height $N --block $B --runs $RUNS
  done
  for p in 1 2 4 8; do
    run A$l mpi $p - 0 $N $N $B mpirun -np $p ./rle_mpi --width $N --height $N --block $B --runs $RUNS
  done
done

echo "== B. Ordonnancement OpenMP (8 threads, ${N}x${N}) : 5 lancements =="
for l in 1 2 3 4 5; do
  for b in 1 16; do
    for s in static dynamic guided; do
      run B$l openmp 8 $s 0 $N $N $b ./rle_openmp --threads 8 --schedule $s --width $N --height $N --block $b --runs $RUNS
    done
  done
done

echo "== C. Taille de bloc (8 threads, static, ${N}x${N}) : 5 lancements =="
for l in 1 2 3 4 5; do
  for b in 1 2 4 16 64 256 1024; do
    run C$l openmp 8 static 0 $N $N $b ./rle_openmp --threads 8 --schedule static --width $N --height $N --block $b --runs $RUNS
  done
done

echo "== E. Cartes CPU : coeurs performants (P) vs economes (E), threads epingles =="
# CPU 0-11 = 6 coeurs P (2 threads materiels chacun), CPU 12-15 = 4 coeurs E (voir lscpu -e)
for l in 1 2 3 4 5; do
  run E$l openmp-4P 4 static 0 $N $N $B taskset -c 0,2,4,6 ./rle_openmp --threads 4 --schedule static --width $N --height $N --block $B --runs $RUNS
  run E$l openmp-4E 4 static 0 $N $N $B taskset -c 12-15 ./rle_openmp --threads 4 --schedule static --width $N --height $N --block $B --runs $RUNS
  run E$l openmp-4P4E 8 static 0 $N $N $B taskset -c 0,2,4,6,12,13,14,15 ./rle_openmp --threads 8 --schedule static --width $N --height $N --block $B --runs $RUNS
  run E$l openmp-4P4E 8 dynamic 0 $N $N $B taskset -c 0,2,4,6,12,13,14,15 ./rle_openmp --threads 8 --schedule dynamic --width $N --height $N --block $B --runs $RUNS
done

echo "== D. Taille du probleme (8 threads / 8 processus, bloc $B) =="
for n in 512 1024 2048 4096 8192; do
  run D seq 1 - 0 $n $n $B ./rle_seq --width $n --height $n --block $B --runs $RUNS
  run D openmp 8 static 0 $n $n $B ./rle_openmp --threads 8 --schedule static --width $n --height $n --block $B --runs $RUNS
  run D mpi 8 - 0 $n $n $B mpirun -np 8 ./rle_mpi --width $n --height $n --block $B --runs $RUNS
done
echo "== S. Simulation sequentielle (config_perf, 10 lancements) =="
SIM=results/bench_sim_seq.csv
echo "lancement,iterations,arrives,bloques,en_route,temps_s" > "$SIM"
for l in $(seq 1 10); do
  sortie=$(./main_seq --config data/config_perf.txt --quiet 2>&1)
  it=$(echo "$sortie" | sed -nE 's/Iterations executees : ([0-9]+)/\1/p')
  ar=$(echo "$sortie" | sed -nE 's/Robots arrives +: ([0-9]+)/\1/p')
  bl=$(echo "$sortie" | sed -nE 's/Robots bloques +: ([0-9]+)/\1/p')
  en=$(echo "$sortie" | sed -nE 's/Robots en route +: ([0-9]+)/\1/p')
  t=$(echo "$sortie" | sed -nE 's/Temps +: ([0-9.]+) s/\1/p')
  echo "$l,$it,$ar,$bl,$en,$t" >> "$SIM"
done
echo "Termine : $OUT et $SIM"
