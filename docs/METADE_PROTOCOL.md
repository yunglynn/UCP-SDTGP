# MetaDE CED implementation

The reference is Chen, Feng and Cheng, DOI `10.1109/TEVC.2025.3541587`, with
upstream source at https://github.com/EMI-Group/metade. The implementation is
`standalone_ced/metade.cpp`; the upstream GPL-3.0 license is included.

## Search and parallel layout

Eight scheduling individuals are initialized uniformly at random and shared
through MPI shared memory. Each rank maintains one scheduling individual and
one six-parameter DE configuration. A parameter-level DE generates a new
configuration. The current and new configurations each generate one candidate
from the same scheduling parent and the same immutable reference population,
using a common random seed. Both candidates receive exact CED evaluations.
The new configuration replaces the current one only if its candidate is
strictly better. The better candidate replaces the parent only if it improves
that parent. Synchronization separates population reads from updates.

There is no local eight-solution archive, periodic ring migration, warmup,
offline training, UCP policy, UCP surrogate or UCP-specific search operator.
The six parameters, mutation choices, three crossover rules and one-to-four
DE difference pairs are retained. A complete inner DE run for each parameter
setting is replaced by the single-candidate comparison described above.

The executor receives nine reference slots: the current solution and eight
shared population references. The current slot aliases its rank's population
member, so there are only eight distinct scheduling individuals. Slot sampling
can therefore reuse the same individual. This is an explicit small-population
adaptation, not the native no-duplicate individual sampling guarantee.

## Fixed experimental settings

- Task scales: 1,000 / 10,000 / 100,000 / 1,000,000.
- Eight MPI ranks, eight schedule individuals, 50 generations, C++17 and -O2.
- Seeds 20260616–20260625; dataset checksums unchanged.
- Per run: 8 initial + 50 × 8 × 2 search + 8 final = **816 true evaluations**.
- Search-loop timing includes parameter variation, trial generation, both
  evaluations and synchronization; loading/initialization/final verification
  and MPI startup/shutdown are excluded.

Tables III/IV and Fig. 5 use ten runs. Figs. 2–4 use the first three predefined
seeds (20260616–20260618), matching the archived baseline figure protocol.
Only MetaDE was rerun in this campaign; other baseline data were retained.

## Validation

`tools/test_metade_shared.cpp` checks all 192 operator combinations, forced
binomial crossover, the upstream exponential-crossover edge case, arithmetic
crossover and paired random-seed determinism. The summary tool validates the
40 logs, seeds, 51 convergence points per run, final objectives and true-FE counts.
