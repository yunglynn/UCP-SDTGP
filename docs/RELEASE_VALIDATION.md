# Validation of the 2026-09-10 repository update

- UCP-PEA paper-component build and MetaDE C++17/-O2 build succeeded at T=1,000.
- MetaDE operator tests passed all 192 parameter/operator combinations,
  forced binomial crossover, source exponential edge case, arithmetic identity
  and common-seed determinism.
- All 40 archived MetaDE logs passed seed, true-evaluation count, exact final
  objective and 51-point monotone convergence checks.
- All MetaDE cells in Tables III/IV match the logs at the printed precision.
- All 2,040 archived baseline curve means match their 20,400 raw ten-run
  convergence points (maximum floating-point difference 5.7e-14).
- Figs. 2–5 were regenerated with Times New Roman. SVG path geometry and
  view boxes exactly match the previously accepted local figures.
- Python syntax, modified shell syntax, local documentation links and
  Git whitespace checks passed.
- Existing solver code and datasets were not modified; no optimization
  experiments were rerun for this publication update.

`results/SHA256.json` records hashes of the published result artifacts.
The older source hashes accompanying MetaDE identify the original run; the
public source changes only its documentation link in the header comment.
