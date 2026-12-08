# Source cleanup validation

This is a selected-source publication update, not a new performance benchmark or
replacement of paper tables. Validation completed on 2026-12-08 using the local
Apple Clang/MPICH installation and the original canonical parameters.

## Version and correctness checks

- All thirteen selected entry/source fingerprints were verified before extraction.
- All 129 recorded original source hashes were rechecked after cleanup; the workspace originals are unchanged.
- Required headers were scanned for all four supported task scales.
- 52 method/scale configurations have identical preprocessed executable tokens
  before/after cleanup. Comparison follows C++ adjacent-string concatenation;
  only assertion source filenames/line diagnostics are normalized after formatting.
  Numeric expressions, statements, RNG calls, evaluation calls and collectives match.
- 65 builds passed: thirteen frozen thousand-task references plus all 52
  cleaned method/scale configurations, using C++17, O2 and eight-rank build flags.
- All thirteen fixed-seed (20260616), thousand-task baseline/clean pairs exited zero.
  Non-timing stdout matched line-for-line for each of the eight ranks. This checks
  objectives, convergence traces, policy/variation diagnostics, counters and
  existing final-audit messages where the original implementation exposes them.
- No new compiler warning was introduced at the paired configuration. Existing
  unused-variable/parameter and signed-comparison warnings are retained rather
  than changing numerical code solely to silence diagnostics.

## Removed redundancy

The dependency whitelist omits 6 unreferenced
files. Inactive experimental preprocessor branches and old syntax-repeating
comments were removed. The cleanup/boilerplate pass reduced the copied source by
15319 lines before formatting
and functional comments were added. There are 17
shared definition groups serving 69
original include paths, so each byte-identical definition is stored once.

The build manifest uses the tested frozen three-source combinations directly
for standalone comparators. It does not layer the old SoEA compatibility wrapper's
counter definition onto the already-instrumented frozen evaluator. No evaluation,
RNG draw, operator or stopping rule is changed by this build integration cleanup.

Numerically active support, including SLPSO's `test_initial.h`, is retained.
Linked legacy solver support is not deleted merely because its name suggests a
historical experiment; absence from the executable dependency/configuration must
be established first. Disabled ablations are not supported by the specialized
publication manifest; the original workspace archives retain them.

## What the checks establish

The supported builds retain computational behavior and algorithmic workload.
Timing fields and profiling-clock lines are excluded from deterministic stdout
comparison because elapsed time varies with system scheduling. No claim is made
that repeated measured seconds are bit-for-bit equal. Original search boundaries
and rank-zero/maximum-rank conventions remain unchanged.

These checks do not certify global optimality, equivalence to every upstream
native algorithm, or independent physical feasibility of the mathematical model.
The existing fixed CED objective/decoder and known adaptation conventions remain
unchanged. Historical paper tables can use different accepted batches; this
release does not revise those numerical records.

## Evidence

See `docs/validation/` for preprocessing token digests, build matrix, paired-run
metadata and accepted per-rank logs. `manifest.json` records versions/flags;
`dependency_audit.json` and `cleanup_audit.json` record the extraction and shared
aliases. The validation harness is in `tools/verify_cleanup.py`.

Local validation used sockets/en0 for MPI transport and ran jobs sequentially
with sleep inhibition. Transport is platform-specific and is not hard-coded in
the public launcher. Parser-only failed attempts were kept privately and are not
counted as accepted baseline/clean pairs or independent-seed statistics.
