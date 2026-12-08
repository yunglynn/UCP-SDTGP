# Explicit UCP program entrypoints

| Program | Actual source definition |
|---|---|
| UCP-SDTGP | `CED_schedule/UCP-SDTGP/main.cpp` |
| UCP-DTGP | `CED_schedule/UCP-DTGP/main.cpp` |
| UCP-DCDTGP | `CED_schedule/UCP-DCDTGP/main.cpp` |

Each file contains an actual `int main(...)` and the complete selected search
loop. None is a symbolic link or a macro that renames/includes another `main`.
The repository README, CED_schedule index and each program README link directly
to these files. All names are available through `tools/build.py` and `tools/run.py`.

UCP-SDTGP preserves the selected formal implementation. UCP-DTGP and UCP-DCDTGP
are extracted from the source-hash-verified three-encoding test snapshot, retaining
its original control, proxy, archive, MPI, seeding, dense encoder reuse and search
timing. UCP-DTGP uses resource scoring; UCP-DCDTGP uses four-block min-max direct
coding. These are two added encoding ablations, separate from the original twelve
comparison algorithms. Plain DTGP in `comparators/` is not UCP-DTGP.

Common CED/TGG evaluation is stored in `common/ced/ucp/`. The added read-only
encoding adapter is separate in `common/ced/encoding_adapter/`, because its header
interface differs. Prepared tree evaluation, surrogate masks and alternative
encoders are classified in `common/gp/tree/`, `common/gp/surrogate/` and
`common/gp/encoding/`. No hash-named directories or symbolic links are introduced.

## Verification

- All three entries pass four-scale preprocessing comparison against their own
  selected/formally tested source: 12 identical executable-token configurations.
- All 12 published-entry configurations compile; three independent thousand-task
  reference builds also compile.
- Each of the three fixed-seed 20260616 thousand-task before/after pairs exits
  zero and has identical non-timing stdout on all eight ranks, including original
  objective, convergence/policy diagnostics and final exact verification output.
- 69 unmoved source files are byte-for-byte unchanged, preserving the
  existing comparison implementations. Their earlier four-scale and paired
  validation evidence remains applicable; no extra comparison experiment is run.
- Original encoding-source hashes are verified again after packaging.

See `docs/validation/ucp_entries/` for token digests, build matrix and accepted
per-rank logs. Elapsed clocks and assertion source locations are excluded from
numerical equivalence comparisons; this is entry/cleanup validation, not a new
performance-statistics campaign or a replacement for manuscript table values.
