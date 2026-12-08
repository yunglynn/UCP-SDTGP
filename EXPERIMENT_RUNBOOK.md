# UCP-SDTGP selected-source experiment runbook

Read this file completely before compiling, running, comparing or reporting results.
This release extracts the currently selected sources from the original workspace
runbook. Its publication cleanup does not change experimental configuration.

## Fixed configuration

- C++17, `-O2`, eight MPI processes, population size eight, base seed 20260616.
- `MPI_INDEPENDENT_SEED=0`; retain each method's original rank seed formula.
- `GLOBAL_SEARCH_ENABLED=0`; no global-search, prewarming or initialization redesign.
- Supported task scales: 1000, 10000, 100000, 1000000. Resource counts follow README.
- Preserve the original data and power files; verify both data checksum manifests.
- UCP-SDTGP: 50 generations, one proposal per island/generation, 400 total proposals;
  CONTROL_POLICY=1, PROXY_MODE=2, archive capacity eight, migration interval ten,
  periodic elite synchronization and the selected fast3 implementation flags.
- DTGP/DTGP-AM: 50 generations, exact evaluation, direct resource scoring and
  within-solution min-max ordering; archive eight and periodic migration retained.
  AM is enabled only for DTGP-AM.
- Selected comparison adapters retain their own maximum-50-generation/400-search-
  evaluation conventions. BP-CDE's MAXGEN is a per-subproblem DE-stage ceiling;
  its global search ledger is 400. FCA-G context refresh and offspring share 400.
  HGA restart calls consume its search ledger. QPHH insertion probes consume it.
  MetaDE uses paired 16-call rounds (normally 25 under the 400 cap).
- NL-SHADE and SLPSO-ARS retain their original separate initial/final procedures;
  never assume every method has exactly eight initialization and eight final calls.

## Version selection

Use only `manifest.json` and the included sources. Do not select an implementation
by file modification time, an old binary or a historical table value. Current
selected code can differ from earlier paper campaigns. In particular, HGA,
NL-SHADE, SLPSO-ARS and MetaDE have explicit later selections. The separate console's
additional unified-initialization overrides are not applied by this release;
SLPSO's already selected uniform initialization remains part of its source.

## Build

Run `python3 tools/build.py --method METHOD --scale SCALE`. The script applies the
exact flags and translation units in the manifest. Do not change the seed,
process count, optimization, generation/evaluation rules, dataset, global-search
switch or timing convention without explicitly labeling a new ablation.

## Run and timing

Run `python3 tools/run.py --method METHOD --scale SCALE`. Run MPI experiments
sequentially; avoid other CED campaigns and system sleep while measuring time.
Transport-only environment settings needed by the local MPI installation may
be supplied explicitly and must be recorded. They are not numerical parameters.

Use the original `The best solution` and `Time` fields. `Time` excludes data
loading, initialization, final auditing and MPI startup/shutdown; it includes
online work inside the search loop. The existing method-specific rank-zero or
maximum-rank reduction is preserved. Do not replace it with shell elapsed time.
Record initial/search/final call counts and actual completed generations.
Final exact-objective agreement is a numerical audit of this fixed evaluator,
not an independent proof of every mathematical/physical scheduling constraint.

## Statistical and correctness checks

The fixed-seed release check is deterministic validation, not independent-seed
statistics or a new benchmark. Historical ten-seed experiments used matched
seeds 20260616 through 20260625. Preserve that pairing when reproducing those
specific authorized campaigns and keep different implementation/timing batches
explicit. Do not infer that the present source selection reproduces every old table.
Report sample SD (ddof=1). Existing paired scripts use two-sided exact Wilcoxon
signed-rank inference, not a sign test. Code-cleanup checks do not modify or
replace historical experimental results.

## Explicit UCP encoding ablation targets

The package also includes UCP-DTGP and UCP-DCDTGP as separate named main.cpp
programs, using their original tested ENCODING_MODE=2 and =1 respectively.
They retain UCP/surrogate/archive/MPI/seeding and original search timing from
the three-encoding experiment. They are encoding ablations, not additional
non-UCP baseline algorithms. Do not select them by adding a macro to the formal
UCP-SDTGP entry; use their explicit --method target and manifest flags.
