# Makefile - Mini-projet HPC
#
#   make seq        version sequentielle      -> ./main_seq
#   make openmp     version OpenMP            -> ./main_openmp
#   make mpi        version MPI               -> ./main_mpi
#   make all        les trois + les programmes RLE (rle_seq, rle_openmp, rle_mpi)
#   make test       tests unitaires (simulation, RLE, equivalence OpenMP/sequentiel)
#   make test-mpi   tests MPI (RLE et simulation, plusieurs nombres de processus)
#   make test-asan  tests sous AddressSanitizer/UBSan (unitaires, OpenMP, MPI)
#   make test-valgrind  tests sous valgrind (sequentiel, OpenMP, MPI)
#   make test-gui   fenetre graphique qui lance toutes les suites (python3 + GTK 4)
#   make clean      supprime les fichiers generes

CC       = gcc
MPICC    = mpicc
CFLAGS   = -O2 -Wall -Wextra -std=gnu11 -Iinclude -MMD -MP
OMPFLAGS = -fopenmp
LDLIBS   = -lm
BUILD    = build

# Modules partages par toutes les versions
COMMUN     = config grid robot simulation utils image rle capture sim_cli
OBJ_COMMUN = $(COMMUN:%=$(BUILD)/%.o)

# Modules communs aux programmes RLE autonomes
OBJ_RLE = $(BUILD)/image.o $(BUILD)/rle.o $(BUILD)/rle_cli.o $(BUILD)/utils.o

.PHONY: all seq openmp mpi rle profil test test-mpi test-asan test-valgrind test-gui clean

all: seq openmp mpi rle

# --- Les trois versions du projet ------------------------------------------
seq: main_seq
openmp: main_openmp
mpi: main_mpi

main_seq: $(OBJ_COMMUN) $(BUILD)/main_seq.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

main_openmp: $(OBJ_COMMUN) $(BUILD)/simulation_omp.o $(BUILD)/capture_omp.o $(BUILD)/main_openmp.o
	$(CC) $(CFLAGS) $(OMPFLAGS) $^ -o $@ $(LDLIBS)

main_mpi: $(OBJ_COMMUN) $(BUILD)/simulation_mpi.o $(BUILD)/capture_mpi.o $(BUILD)/main_mpi.o
	$(MPICC) $(CFLAGS) $^ -o $@ $(LDLIBS)

# --- Programmes RLE autonomes ----------------------------------------------
rle: rle_seq rle_openmp rle_mpi

rle_seq: $(OBJ_RLE) $(BUILD)/rle_seq_main.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

rle_openmp: $(OBJ_RLE) $(BUILD)/rle_omp.o $(BUILD)/rle_omp_main.o
	$(CC) $(CFLAGS) $(OMPFLAGS) $^ -o $@ $(LDLIBS)

rle_mpi: $(OBJ_RLE) $(BUILD)/rle_mpi.o $(BUILD)/rle_mpi_main.o
	$(MPICC) $(CFLAGS) $^ -o $@ $(LDLIBS)

# Fichiers qui ont besoin d'OpenMP ou de MPI (variables propres a la cible)
OBJ_OMP = rle_omp rle_omp_main simulation_omp capture_omp main_openmp test_rle test_parallele
OBJ_MPI = rle_mpi rle_mpi_main simulation_mpi capture_mpi main_mpi
$(OBJ_OMP:%=$(BUILD)/%.o): CFLAGS += $(OMPFLAGS)
$(OBJ_MPI:%=$(BUILD)/%.o): CC = $(MPICC)

# --- Profil des phases de la simulation ------------------------------------
profil: $(BUILD)/profil_phases

$(BUILD)/profil_phases: $(OBJ_COMMUN) $(BUILD)/profil_phases.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/profil_phases.o: scripts/profil_phases.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# --- Tests -----------------------------------------------------------------
test: $(BUILD)/test_simulation $(BUILD)/test_rle $(BUILD)/test_parallele
	./$(BUILD)/test_simulation
	./$(BUILD)/test_rle
	./$(BUILD)/test_parallele

test-mpi: rle_mpi main_mpi main_seq
	bash tests/test_rle_mpi.sh
	bash tests/test_sim_mpi.sh

test-asan:
	bash tests/test_asan.sh unit
	bash tests/test_asan.sh omp
	bash tests/test_asan.sh mpi

test-valgrind:
	bash tests/test_valgrind.sh seq
	bash tests/test_valgrind.sh omp
	bash tests/test_valgrind.sh mpi

test-gui:
	python3 tests/gui_tests.py

$(BUILD)/test_simulation: $(OBJ_COMMUN) $(BUILD)/test_simulation.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/test_rle: $(OBJ_RLE) $(BUILD)/rle_omp.o $(BUILD)/test_rle.o
	$(CC) $(CFLAGS) $(OMPFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/test_parallele: $(OBJ_COMMUN) $(BUILD)/simulation_omp.o $(BUILD)/capture_omp.o $(BUILD)/test_parallele.o
	$(CC) $(CFLAGS) $(OMPFLAGS) $^ -o $@ $(LDLIBS)

# --- Regles generiques -----------------------------------------------------
$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: tests/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD) build_asan build_vg main_seq main_openmp main_mpi rle_seq rle_openmp rle_mpi

-include $(wildcard $(BUILD)/*.d)
