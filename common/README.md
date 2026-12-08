# Shared code by function

These are ordinary readable source files. Each shared definition has one source
location and an explicit relative `#include`; there are no hash directories or
symbolic links.

| Directory | Responsibility |
|---|---|
| `ced/` | Benchmark scale/resource settings; the CED model, exact evaluator and problem adapter shared by compatible comparison implementations |
| `gp/` | Min-max input feature ranges, online discrete action policy, and adaptive-mutation tree-scope probabilities shared by UCP-SDTGP and DTGP |
| `mpi/` | MPI lifecycle, collective exchange, shared population buffers, search timers and reporting helpers used by population comparators |
| `evolution/` | Shared population/storage declarations required by the selected legacy solver drivers |

A source file is shared only if its code **and its included dependencies** agree.
For example, byte-identical adapter bodies with different method-specific model
headers remain in their method directories. This prevents a directory cleanup
from accidentally substituting one method's evaluator, class layout or counters
for another's. The common UCP evaluator is in `ced/ucp/`; the non-sigmoid encoders retain
their extra read-only accessor interface in `ced/encoding_adapter/`. Shared
prepared tree evaluation is in `gp/tree/`, feature sampling in `gp/surrogate/`,
and the direct/scoring encoders in `gp/encoding/`. Each UCP `main.cpp` remains
visible under its own named directory in `CED_schedule/`.
