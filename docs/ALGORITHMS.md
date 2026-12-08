# Algorithm stages and source navigation

The source manifest is authoritative. Each translation unit retains its original
namespace, data layout, numeric expressions, collective order and RNG stream.
Publication comments describe stages rather than introducing new mechanisms.

## UCP-SDTGP

`CED_schedule/UCP-SDTGP/main.cpp` contains the complete selected UCP-SDTGP main loop.
`search_core.h` defines the dual-tree representation and protected operations;
`input_ranges.h` supplies min-max terminals; `prepared_tree.h` and
`rule_coordinate.h` implement equivalent dense/lazy encoding. `policy.h` updates
bounded action weights only with true feedback. `masks.h` supplies aligned
100-coordinate proxy features. `Problems.cpp` fits the good/bad Gaussian groups
and preserves exact fallback/auditing. The main loop performs variation,
lazy screening, verified archive retention, periodic global elite synchronization
and clockwise ring migration. The selected three implementation shortcuts remain
enabled; no decoded-solution cache or additional model is introduced.

## DTGP and DTGP-AM

Both use `comparators/DTGP/main.cpp`.
`dispatch.h` scores eligible resources and operations, selects higher-scoring
resources, and normalizes sequencing scores within each solution. The original
CED decoder interprets those ordering tokens. AM changes mutation tree-scope
probabilities using its selected feedback; its encoding/evaluator is the same.
The compile manifest keeps `AM_ENABLED` different for these two builds.

## MadDE, QPHH and SoEA-BBRL

MadDE preserves strategy mixing, distinct donor constraints, bounded trial
vectors, success-only history updates and CR terminal behavior. QPHH's
`qphh_sequence.h` converts actual discrete order actions back to representable
keys; insertion probes and candidate-level Q feedback remain counted. SoEA-BBRL
retains its selected paired SBX offspring, polynomial mutation, distinct endpoints
and stable survival. Their manifest compiles the tested frozen source triplets directly, avoiding
legacy compatibility wrappers that would duplicate the frozen evaluator counters.

## FCA-G and BP-CDE

FCA-G retains continuous SaNSDE calls, its original adaptation lifetime, active
vector pipeline, a common full best context and four predefined CED blocks.
`fca_context.h` composes active blocks without overwriting other stored groups.
Context refresh and offspring share the original 400-call ledger.
BP-CDE retains `bpcde_mechanisms.h` and `strict_search_budget.h`, common-context
refresh, local/global roles, original DE families, stable selection and budgeted
restart. It is the selected no-CMA/four-block CED adaptation; no CMA behavior is
added by this cleanup.

## HGA and AMTSA

HGA retains factory/capability repair domains in `hga_ced_queue_view.h`, queue
splice/repair/mutation in `hga_queues.h`, its rank mating and stable survival,
and original bounded restarts. Queue serialization/bucket projection is the
selected CED adaptation and can be lossy. AMTSA retains exact decoded bottleneck
observation and whole-operation device/sequence moves; it does not become a
native task-volume splitting implementation. Observation and conversion work
stay within their original search timing boundaries.

## NL-SHADE-LBC and SLPSO-ARS

These selected drivers keep their original support classes and initial/final
procedures. NL-SHADE retains `NLLocalArchive.h`, `NLReferenceRules.h`, separated
search RNG streams, full-range donor indices and actual evaluation progress.
SLPSO retains its selected restored budget reservation, radius decay and
already-selected uniform initialization. `initialization.h` (formerly `test_initial.h`) is numerically active:
its name does not make it disposable test code. Social learning remains inactive
in the selected singleton-island layout. Legacy support still referenced by the
driver is retained rather than removed on the basis of its name.

## MetaDE

The selected `comparators/MetaDE/main.cpp` retains six-dimensional outer parameter DE,
paired current/challenger executor evaluation, domain-separated executor RNGs,
its original reference archive, acceptance rules and migration. It is a fixed-CED
400-call adaptation, not unchanged native nested MetaDE. The shared-archive
initial current selection is preserved; the separate console's rank-current
override is not silently applied here.

## Evaluator conventions

Do not repair model discrepancies while claiming a cleanup-only release.
Manufacturing and compute keys, stable quantized sequence ordering, workload
normalization, communication energy and original temporal coupling all remain as
implemented. A zero final-objective verification error establishes agreement
with this evaluator, not an independent physical-feasibility certificate.

## Two additional UCP encoding ablations

`CED_schedule/UCP-DTGP/main.cpp` and `CED_schedule/UCP-DCDTGP/main.cpp`
are real program entries from the hash-verified three-encoding test source.
They share UCP control, surrogate and exact objective support while retaining
their original dense scoring/direct-minmax encoders. Both are distinct from
`comparators/DTGP/main.cpp`, where UCP and surrogate are disabled.
