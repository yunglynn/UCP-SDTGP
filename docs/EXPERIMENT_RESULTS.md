# Experiment results and provenance

This release adds the accepted MetaDE comparison and updates the public display
name to UCP-PEA. Existing algorithm behavior, dataset files and experiment values
are unchanged. Raw logs retain their historical labels and numeric precision.

## Tables and runs

- [Tables III–IV](../results/paper_inputs/tables_iii_iv.csv): eleven methods,
  four scales, objective, search seconds, energy (kWh per factory), makespan (h).
  Values are the supplied manuscript's rounded mean and sample SD over ten runs.
- [Tables V–IX](../results/paper_inputs/tables_v_ix.csv): the five ablation
  tables, transcribed printed mean/SD, p-values and displayed speedups. These
  belong to their respective ablation campaigns, not the comparison campaign.
- [MetaDE logs](../results/metade_shared_10x_20260908): 40 complete logs,
  raw/summary CSV, 51 convergence points per run, original compiler/MPI/source
  records, and LaTeX table rows. Eight initial evaluations,
  800 search evaluations and eight final evaluations give 816 per run.

The paired seed list is 20260616–20260625. The common generation limit is 50
and the MPI process count is eight. Baseline evaluation counts and population
communication differ; see [BASELINES_GUIDE.md](BASELINES_GUIDE.md).

## Figures

Figs. 2–4 use three-run means. The baseline arrays are preserved in
`results/paper_inputs/fig2_4_baseline_arrays.json`; MetaDE uses the first three
predefined seeds, not the best three. The arrays record previously rounded
baseline summaries. Resource ratios are percentages; communication is seconds
per computational task; transportation is seconds per **transfer** (total
transportation time divided by 4T); queueing is seconds per manufacturing
operation. No statistical significance is implied by the bar colors.

Fig. 5 uses ten-run mean trajectories for all eleven methods. The historical
baseline directory was named `corrected_mean_convergence_3x_20260820`, but its
stored mean file matches all **ten** logs per method/scale. The published
`fig5_baseline_raw_convergence.csv` contains all 20,400 baseline points; its
means were checked against `fig5_baseline_mean_convergence.csv`.

Table III and Fig. 5 use different archived baseline campaigns. Their UCP
endpoints are not forced to match. MetaDE uses the same ten accepted logs in
both artifacts. No statistical test should be reconstructed from rounded
printed table entries alone. MetaDE timings were recorded in a later campaign,
so system-load differences are not eliminated by this archival update.

## Runtime and hardware

The supplied manuscript reports an Apple M4 (10 cores), 24 GB RAM, Apple Clang
21.0.0/C++17, MPICH 5.0.1, macOS 26.5.1. The original MetaDE compiler/MPI outputs
are included alongside its logs. Program `Time` measures the search loop;
loading, initialization/prewarming, final verification and MPI startup/shutdown
are excluded. Shell elapsed time is a separate quantity.

## Regeneration

`python3 tools/summarize_metade_shared.py` validates the 40 archived logs and
regenerates numerical MetaDE outputs using only Python's standard library.
`python3 tools/plot_paper_figures.py` redraws the accepted compact Times New
Roman figures using the archived inputs. It needs NumPy/Matplotlib and an
installed Times New Roman font (or `TIMES_NEW_ROMAN_FONT=/path/to/font.ttf`).
The figure geometry, legend layout and method colors follow the accepted files.

The supplied manuscript's identifying hash is in
`results/paper_inputs/manuscript_source.json`. It still contains old UCP-PSE
wording and several ten/nine-method captions; repository-facing labels use the
confirmed UCP-PEA name and eleven methods including the ten baselines.
