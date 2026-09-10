# UCP-PEA

Source code and reproducibility materials for million-scale cloud-edge-device
collaborative task scheduling. **UCP-PEA** is the current algorithm name;
**UCP-PSE** is the legacy name retained in historical logs and the repository URL.

The method combines a sparse generative-coding operator, a lightweight hybrid
surrogate, a uniform control policy and MPI parallel search. Scheduling solutions
use random keys for cloud/edge placement, compute-resource assignment,
manufacturing-device assignment and operation priority. Policies learn online;
no pretrained model is required.

## Revised comparison

The comparison now includes **ten baseline methods**: MadDE, QPHH, FCA-G,
SoEA-BBRL, HGA, Bi-Population CDE, AMTSA, NL-SHADE-LBC, SLPSO-ARS and **MetaDE**.
There are eleven methods including UCP-PEA.

| Tasks | Factories | Cloud / edge / industrial resources | Decision variables |
|---:|---:|---:|---:|
| 1,000 | 1 | 16 / 4 / 64 | 12,000 |
| 10,000 | 10 | 160 / 40 / 640 | 120,000 |
| 100,000 | 100 | 1,600 / 400 / 6,400 | 1,200,000 |
| 1,000,000 | 1,000 | 16,000 / 4,000 / 64,000 | 12,000,000 |

The four scales are used in the paper comparison. The separate fixed-seed
canonical checks and million-task stress-test conventions remain documented in
[EXPERIMENT_RUNBOOK.md](EXPERIMENT_RUNBOOK.md).

| Paper artifact | Published data | Runs per scale |
|---|---|---:|
| Tables III–IV | [All eleven methods](results/paper_inputs/tables_iii_iv.csv), printed mean/SD | 10 |
| Figs. 2–4 | Archived three-run baseline summaries + first three MetaDE seeds | 3 |
| Fig. 5 | Archived baseline mean trajectories + MetaDE mean trajectories | 10 |
| MetaDE reproduction | [40 raw logs and summaries](results/metade_shared_10x_20260908) | 10 |

Tables and convergence plots originate from distinct archived campaigns;
rounded table values must not be substituted for curve endpoints. See
[experiment provenance](docs/EXPERIMENT_RESULTS.md) for units and limitations.

## Requirements and data

- C++17 compiler and MPI (`mpic++`, `mpirun`), eight MPI processes.
- `zsh`, `rg`, `curl`, `gzip`, `shasum` for the experiment/data scripts.
- Python 3 for MetaDE summaries; NumPy and Matplotlib for plotting.
- Legally installed **Times New Roman** for figure regeneration. The published
  SVGs embed glyph outlines and can be viewed without installing the font.

```sh
git clone https://github.com/yunglynn/UCP-PSE.git
cd UCP-PSE
# Download only when matrices are absent. Existing local datasets can be reused.
tools/download_datasets.sh
(cd data && shasum -a 256 -c SHA256SUMS)
```

Matrices remain in the [datasets-v1 release](https://github.com/yunglynn/UCP-PSE/releases/tag/datasets-v1).
The dataset files and checksums are unchanged by this update.

## Build and run UCP-PEA

Read the runbook before compiling/running. The paper's component-policy build is:

```sh
mkdir -p build
for scale in 1000 10000 100000 1000000; do
  mpic++ -std=c++17 -O2 -DUSE_MPI -DTNUM=$scale \
    -DMAXGEN=50 -DPOPSIZE=8 -DVERBOSE_OUTPUT=0 -DPAPER_COMPONENT_POLICY=1 \
    CED_schedule/main.cpp CED_schedule/Multimethod.cpp \
    CED_schedule/MultimethodMeme.cpp CED_schedule/Problems.cpp \
    -o build/ucp_pea_t${scale}
done
mpirun -np 8 build/ucp_pea_t1000
```

Use a clean shell without `CED_*` overrides for a canonical fixed-seed check.
The accepted ten-run scripts explicitly use seeds 20260616–20260625 for the
paper comparison. `The best solution` is exactly verified. `Time` is search-loop
time, excluding data loading, initialization/prewarming, final verification and
MPI startup/shutdown. Equal generation limits do not imply equal evaluation counts.

## Reproduce the comparisons

```sh
# UCP-PEA and the original nine baselines:
tools/run_component_vs_nine_metrics_10x.sh
# MetaDE, preserving the published logs by writing new runs elsewhere:
METADE_RESULTS_DIR="$PWD/results/metade_new_runs" tools/run_metade_shared_10x.sh
METADE_RESULTS_DIR="$PWD/results/metade_new_runs" python3 tools/summarize_metade_shared.py
# Validate/rebuild the archived MetaDE summaries without running optimization:
python3 tools/summarize_metade_shared.py
# Regenerate the accepted compact Times New Roman Figs. 2–5:
python3 tools/plot_paper_figures.py
```

Set `MPICXX` and `MPIRUN` when MPI is not on PATH. Plotting fails explicitly if
Times New Roman cannot be found; an installed `.ttf` can be supplied through
`TIMES_NEW_ROMAN_FONT`. No silent font substitution is used.

MetaDE retains its six control parameters and DE operators. Its inner search is
replaced with two single-candidate evaluations, one for the current parameter
setting and one for a newly generated setting, using the same starting solution
and reference population. The setting producing the better exact objective is
retained. See the [MetaDE protocol](docs/METADE_PROTOCOL.md) for the shared
population layout, reference-slot adaptation and evaluation accounting.

## Figures

[Fig. 2](results/metade_shared_10x_20260908/fig2_with_metade_review.svg) ·
[Fig. 3](results/metade_shared_10x_20260908/fig3_with_metade_review.svg) ·
[Fig. 4](results/metade_shared_10x_20260908/fig4_with_metade_review.svg) ·
[Fig. 5](results/metade_shared_10x_20260908/fig5_with_metade_review.svg)

## Documentation

- [Paper-to-code index](docs/INDEX.md)
- [UCP-PEA implementation](docs/UCP_PEA_GUIDE.md)
- [Ten baseline implementations](docs/BASELINES_GUIDE.md)
- [Five ablation studies](docs/ABLATIONS_GUIDE.md)
- [Experiment results and provenance](docs/EXPERIMENT_RESULTS.md)
- [Dataset formats and generation](docs/DATASETS_GUIDE.md)

Historical internal identifiers and archived raw logs remain unchanged for
traceability. MetaDE's upstream GPL-3.0 license is retained in
[MetaDE_LICENSE](standalone_ced/reproduction_2026/MetaDE_LICENSE).
