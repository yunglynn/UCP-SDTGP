# UCP-SDTGP

C++ source for **UCP-SDTGP, twelve comparison algorithms, and two UCP encoding ablations** for million-scale
cloud-edge-device collaborative task scheduling. The selected numerical
implementations, RNG streams, evaluation counts and search timing are preserved.

## Find the three UCP main functions

| Build target | Actual C++ main function |
|---|---|
| UCP-SDTGP | [CED_schedule/UCP-SDTGP/main.cpp](CED_schedule/UCP-SDTGP/main.cpp) |
| UCP-DTGP | [CED_schedule/UCP-DTGP/main.cpp](CED_schedule/UCP-DTGP/main.cpp) |
| UCP-DCDTGP | [CED_schedule/UCP-DCDTGP/main.cpp](CED_schedule/UCP-DCDTGP/main.cpp) |

```sh
python3 tools/build.py --method UCP-SDTGP --scale 1000
python3 tools/build.py --method UCP-DTGP --scale 1000
python3 tools/build.py --method UCP-DCDTGP --scale 1000
```

All three paths contain ordinary source code with a literal `int main(...)`.
The two added variants are encoding ablations and do not replace the twelve
comparison methods. Plain DTGP in `comparators/` is a separate non-UCP method.

## Source organization

All source entries are ordinary files containing readable code. There are no
symbolic links, hash-named source directories, dated baseline folders or source
files hidden under result directories.

```text
CED_schedule/             Three explicit UCP program directories
  UCP-SDTGP/main.cpp      Formal sigmoid/fast3 program
  UCP-DTGP/main.cpp       UCP-guided resource-scoring program
  UCP-DCDTGP/main.cpp     UCP-guided direct min-max coding program
comparators/             Twelve comparison methods in eleven implementation modules
  DTGP/                  Shared DTGP and DTGP-AM implementation
  MadDE/  QPHH/  FCA-G/  SoEA-BBRL/  HGA/  BP-CDE/  AMTSA/
  NL-SHADE/  SLPSO-ARS/  MetaDE/
common/                  Genuinely shared, functionally classified code
  ced/                   Common benchmark configuration, CED model and adapters
  gp/                    Shared feature ranges, control policy and AM probabilities
  mpi/                   Population-level MPI support
  evolution/             Shared population representation
  README.md              Purpose and boundaries of each shared module
tools/                   Build, run, data generation and integrity verification
data/                    Power curve, dataset metadata and checksums
docs/                    Algorithm guide, source provenance and validation evidence
manifest.json            Exact build flags, translation units and method selectors
```

DTGP and DTGP-AM use the same implementation with different original
`AM_ENABLED` settings. Their source is intentionally kept together; both names
are available through the build/run tools. CED evaluator variants that differ
between methods are kept in their own implementation directories rather than
being incorrectly merged solely because their filenames match.

## Requirements and data

C++17, MPI (`mpic++`, `mpirun`), Python 3.9+, and zsh/curl/gzip/shasum/awk for dataset download.

```sh
git clone https://github.com/yunglynn/UCP-SDTGP.git
cd UCP-SDTGP
zsh tools/download_datasets.sh
```

The four original benchmark matrices are in the
[datasets-v1 release](https://github.com/yunglynn/UCP-SDTGP/releases/tag/datasets-v1).
Their contents and checksums are unchanged. Large matrices are downloaded
separately; the source package includes metadata and the power curve.

| Computational tasks / manufacturing jobs | Factories | Cloud / edge / devices | Variables |
|---:|---:|---:|---:|
| 1,000 | 1 | 16 / 4 / 64 | 12,000 |
| 10,000 | 10 | 160 / 40 / 640 | 120,000 |
| 100,000 | 100 | 1,600 / 400 / 6,400 | 1,200,000 |
| 1,000,000 | 1,000 | 16,000 / 4,000 / 64,000 | 12,000,000 |

## Build and run

Read [EXPERIMENT_RUNBOOK.md](EXPERIMENT_RUNBOOK.md) before experiments.

```sh
python3 tools/build.py --method UCP-SDTGP --scale 1000
python3 tools/run.py --method UCP-SDTGP --scale 1000
python3 tools/build.py --method DTGP-AM --scale 1000
python3 tools/run.py --method DTGP-AM --scale 1000
python3 tools/verify_cleanup.py
```

Methods: UCP-SDTGP, UCP-DTGP, UCP-DCDTGP, DTGP, DTGP-AM, MadDE, QPHH, FCA-G, SoEA-BBRL, HGA,
BP-CDE, AMTSA, NL-SHADE, SLPSO-ARS, MetaDE. `NL-SHADE` selects the retained
NL-SHADE-LBC adaptation. Scales: 1000, 10000, 100000, 1000000.

Set `MPICXX`/`MPIRUN` when MPI is not on PATH. Defaults preserve O2, MPI8,
base seed 20260616, original rank seed formulas and method-specific generation/
evaluation limits. For an explicit historical matched-seed replication, use
`tools/run.py --seed 20260616` through `--seed 20260625`; defaults do not change.
`Time` is the original search-loop timer, not end-to-end elapsed time.

## Latest comprehensive audit

[All 15 entrypoints, exact commands and four-scale audit](docs/GITHUB_15_AUDIT.md).
60 configurations compile; 60/60 runtime pairs pass; the final UCP-DTGP million-task pair completed on 2026-12-09. Earlier interrupted attempts remain excluded. The audit separates numerical evidence from measured runtime variability.

## Documentation

- [Start with the UCP-SDTGP source](CED_schedule/README.md)
- [Twelve comparison methods](comparators/README.md)
- [Common code by function](common/README.md)
- [Algorithm stages](docs/ALGORITHMS.md)
- [Selected versions and source fingerprints](docs/VERSIONS.md)
- [Directory changes and validation](docs/VALIDATION.md)

The source is organized for reading and building, not as an experimental archive.
Historical source/result directories remain in Git history and in the original
workspace; paper tables are not relabeled as newly generated results.
These comparison implementations are disclosed CED adaptations, not unchanged
native problem simulators. Upstream attribution remains in source; the MetaDE
license is retained in [docs/MetaDE_LICENSE](docs/MetaDE_LICENSE).
