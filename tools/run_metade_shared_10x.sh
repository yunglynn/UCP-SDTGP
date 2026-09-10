#!/bin/zsh
# User-authorized PDF comparative-study protocol; separate from fixed-seed
# two-repeat canonical timing checks. NO network/data downloads in this script.
set -eu
repo=${0:A:h:h}
cd "$repo"
outdir=${METADE_RESULTS_DIR:-"$repo/results/metade_shared_10x_20260908"}
bindir="$repo/build/metade_shared_10x_20260908"
mpicxx=${MPICXX:-mpic++}
mpirun=${MPIRUN:-mpirun}
if [[ -e "$outdir/metade_t1000_run1.txt" ]]; then
  print -u2 'Output already contains archived paper runs. Set METADE_RESULTS_DIR to a new directory.'
  exit 1
fi
mkdir -p "$outdir" "$bindir"
if env | rg -q '^CED_'; then
  print -u2 'Unexpected CED_* overrides; refusing to run'
  exit 1
fi
(cd data && shasum -a 256 -c SHA256SUMS) > "$outdir/data_verification.txt"
shasum -a 256 standalone_ced/metade.cpp standalone_ced/ced_problem.cpp \
  standalone_ced/benchmark_config.h standalone_ced/mpi_support.h \
  CED_schedule/Problems.cpp CED_schedule/Problems.h > "$outdir/source_sha256.txt"
"$mpicxx" --version > "$outdir/compiler.txt"
"$mpirun" --version > "$outdir/mpi_version.txt"
for scale in 1000 10000 100000 1000000; do
  "$mpicxx" -std=c++17 -O2 -DUSE_MPI -DTNUM=$scale \
    -DMAXGEN=50 -DPOPSIZE=8 -DVERBOSE_OUTPUT=0 \
    standalone_ced/metade.cpp standalone_ced/ced_problem.cpp \
    CED_schedule/Problems.cpp -o "$bindir/metade_t${scale}"
  shasum -a 256 "$bindir/metade_t${scale}" >> "$outdir/binary_sha256.txt"
  for run in {1..10}; do
    seed=$((20260615+run))
    log="$outdir/metade_t${scale}_run${run}.txt"
    print -r -- "Running MetaDE T=$scale run=$run seed=$seed"
    "$mpirun" -np 8 "$bindir/metade_t${scale}" --seed "$seed" > "$log"
    [[ $(rg -c '^CONVERGENCE,' "$log") == 51 ]]
    rg '^The best solution = |^Time = ' "$log"
  done
done
