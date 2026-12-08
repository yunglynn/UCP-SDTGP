# UCP-SDTGP

Selected tested C++ implementations for million-scale cloud-edge-device collaborative task scheduling: **UCP-SDTGP and twelve comparison algorithms**.

UCP-SDTGP uses sigmoid dual-tree genetic programming, online control policies,
a two-group Gaussian surrogate, verified dual-tree archives, periodic elite
synchronization and ring migration. It learns online without a pretrained model.
This distribution preserves the selected implementations and their original
numerical conventions; it does not silently substitute a newer problem model.

## Algorithms

| Proposed method | Comparison methods |
|---|---|
| UCP-SDTGP | DTGP, DTGP-AM, MadDE, QPHH, FCA-G, SoEA-BBRL, HGA, BP-CDE, AMTSA, NL-SHADE-LBC, SLPSO-ARS, MetaDE |

`NL-SHADE` is the command-line name for the selected NL-SHADE-LBC CED adaptation.
The exact entrypoints, source fingerprints, translation units and compiler flags
are recorded in [manifest.json](manifest.json). See [version selection](docs/VERSIONS.md)
for individual adaptations and the distinction between selected code and historical paper runs.

## Requirements and data

C++17, MPI (`mpic++` and `mpirun`), Python 3.9 or later, and a POSIX filesystem
supporting symbolic links (macOS/Linux). Identical source definitions live in
`shared/`; their original include paths are symbolic links. Clone normally or
extract the supplied tar archive so those links are preserved.

```sh
git clone https://github.com/yunglynn/UCP-SDTGP.git
cd UCP-SDTGP
zsh tools/download_datasets.sh
```

The four benchmark matrices remain in the [datasets-v1 release](https://github.com/yunglynn/UCP-SDTGP/releases/tag/datasets-v1).
Dataset contents, checksums and the power curve are unchanged. Source archives
exclude the large matrices; the downloader verifies both compressed and raw files.

| Tasks / manufacturing jobs per family | Factories | Cloud / edge / industrial devices | Variables |
|---:|---:|---:|---:|
| 1,000 | 1 | 16 / 4 / 64 | 12,000 |
| 10,000 | 10 | 160 / 40 / 640 | 120,000 |
| 100,000 | 100 | 1,600 / 400 / 6,400 | 1,200,000 |
| 1,000,000 | 1,000 | 16,000 / 4,000 / 64,000 | 12,000,000 |

## Build and run

Read [EXPERIMENT_RUNBOOK.md](EXPERIMENT_RUNBOOK.md) first.

```sh
python3 tools/build.py --method UCP-SDTGP --scale 1000
python3 tools/run.py --method UCP-SDTGP --scale 1000
python3 tools/build.py --method DTGP-AM --scale 1000
python3 tools/run.py --method DTGP-AM --scale 1000
```

Select any method in `manifest.json`; supported scales are 1000, 10000, 100000
and 1000000. Set `MPICXX` or `MPIRUN` if MPI is not on PATH. The launcher uses
exactly eight ranks, clears stale `CED_*` overrides and sets only the original
NL-SHADE driver selector when needed. Build commands are saved next to binaries. Use `--seed 20260616` through
`--seed 20260625` explicitly when reproducing a historical matched-seed campaign;
this does not change the default fixed-seed check.

Canonical settings retain `-O2`, 50-generation limits, population/MPI size eight,
base seed 20260616, original rank seed formulas, and disabled global search.
Stopping rules, archives and actual exact-evaluation counts differ by method;
see the runbook. `Time` is the original search-loop timer, not end-to-end elapsed time.

## Code organization and validation

- `standalone_ced/`: formal UCP-SDTGP entrypoint and the QPHH adapter.
- `baselines/*/src/`: retained selected numerical implementations.
- `results/dtgp_parallel_direct_baseline_20261127/src/`: selected DTGP/DTGP-AM source lineage only; no new experiment is implied by this path.
- `shared/`: single physical copies of byte-identical support definitions.
- `docs/VALIDATION.md`: cleanup scope, compiler equivalence and runtime checks.
- `docs/ALGORITHMS.md`: algorithm stages and code navigation.

Comments and formatting are publication edits. Disabled experimental branches
and unreferenced files are removed only when the supported configurations retain
the same executable code. Numerical kernels, arithmetic order, RNG draws,
initialization, migration, evaluation ledgers and timing boundaries are preserved.
No historical paper table is relabeled as a run of these selected implementations.
Legacy result directories retained in the GitHub repository are historical
archives and are not included in the fresh source-only tar archive.

These are CED adaptations of the comparison methods, not claims of unchanged
reproduction of their original problem simulators. Original attribution is
retained in the source; the upstream MetaDE license is in [docs/MetaDE_LICENSE](docs/MetaDE_LICENSE).
