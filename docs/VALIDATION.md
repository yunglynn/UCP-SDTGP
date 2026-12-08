# Latest comprehensive audit

See [GITHUB_15_AUDIT.md](GITHUB_15_AUDIT.md) for all 15 targets and 60 configurations, with independent original/published runtime pairs.

# Current validation index

The current source has three explicit UCP `main.cpp` entrypoints. The newest
entry/source checks are described in [UCP_ENTRIES.md](UCP_ENTRIES.md), with evidence
in `docs/validation/ucp_entries/`. Original comparison checks are retained below;
their old navigation paths are superseded by `manifest.json` and source_layout.json.

# Prior functional-layout validation

This revision corrects the publication directory structure. It does not change
the selected algorithms, their model, numerical expressions, RNG streams,
initialization, stopping budgets, migration or search timing boundaries.

## Current organization

- `CED_schedule/` contains ordinary files with the complete UCP-SDTGP main loop,
  dual-tree construction/evaluation, feature masks and its selected evaluator.
- `comparators/` contains the twelve comparison methods in eleven implementation
  modules; DTGP and DTGP-AM share their original implementation.
- `common/ced`, `common/gp`, `common/mpi` and `common/evolution` contain readable
  functionally named shared files. There are no symbolic links or hash-named
  source directories.
- Experimental baseline/date/result source paths are removed from the published
  layout. Original paths are recorded only in `source_layout.json` as provenance.
  Historical code/results remain in Git history and the original workspace.

A source body is shared only when both its contents and its included dependency
context agree. A method-specific model/header is never substituted just because
two adapter bodies happen to be textually identical. Quoted include paths are
rewritten to the new locations; numerical statements are not edited.

## Checks completed

- All 52 method/scale configurations retain identical preprocessed executable
  tokens before/after relocation. C++ adjacent string-literal concatenation is
  accounted for; assertion source filenames/line numbers are normalized because
  source locations move. Arithmetic, branch bodies, RNG calls, evaluator calls
  and MPI collective order match.
- All 52 new-layout configurations compile with the original C++17/O2 flags at
  1000, 10000, 100000 and 1000000 tasks.
- All thirteen fixed-seed 20260616 thousand-task comparisons against the preceding
  published numerical implementations exit zero. Each MPI rank's non-timing
  stdout matches line-for-line, covering the original traces, counters, exact
  objectives and final audits where exposed by each implementation.
- The distributed build helper is checked against the new relative source paths.
- Source-package checksums, directory safety and archive extraction are verified.

Evidence is in `docs/validation/`. Earlier numerical-cleanup evidence remains
in the preceding Git commit and original workspace; duplicate old validation
logs are not carried into the new source tree.

Elapsed timing fields/profile-clock lines are excluded from deterministic text
comparison. Original computational work and timing boundaries are preserved,
but measured seconds vary with system load. Existing fixed-evaluator conventions
and CED adaptation limitations are unchanged; these checks do not prove global
optimality or independently certify physical feasibility of the mathematical model.

Local runs were sequential, sleep-inhibited and used the same sockets/en0 MPI
transport. That local transport setting is not hard-coded into public launchers.
This is code-layout validation, not a new statistical performance campaign or a
replacement for historical manuscript tables.
