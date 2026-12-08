# UCP-SDTGP source

`main.cpp` contains the complete selected UCP-SDTGP search entry and main loop.
The neighboring files contain the actual implementation, not symbolic links.

1. `search_core.h`: protected tree arithmetic, terminals, tree construction and variation.
2. `prepared_tree.h`, `rule_coordinate.h`: dense/prepared/lazy rule evaluation.
3. `masks.h`: deterministic, aligned four-block surrogate feature masks.
4. `Problems.cpp`, `Problems.h`: exact CED decoding/objective and the selected TGG proxy.
5. `ced_problem.cpp`, `ced_problem.h`: instance ownership, loading and evaluation calls.
6. `mpi_support.h`: MPI session and the GP-specific helpers.
7. `../common/gp/`: feature normalization ranges, policy updates and DTGP-AM support.
8. `../common/ced/benchmark_config.h`: common scale/resource configuration.

Build from the repository root: `python3 tools/build.py --method UCP-SDTGP --scale 1000`.
The manifest supplies all original fast3 configuration switches; do not replace
that command with an incomplete manual list of flags.
