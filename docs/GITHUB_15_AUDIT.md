# Audit of all 15 published targets (2026-12-08)

Base revision inspected from a fresh GitHub main clone: `70b51e2c96eb452ebecbcb5e08aa54046cb52008`. This audit does not replace manuscript table data.

## Remaining runtime check

UCP-DTGP at 1,000,000 tasks is **not validated as a completed pair**. The first published attempt was terminated by signal 9; an unchanged-config retry also terminated the original reference by signal 9. A prior original reference run completed with objective 61.29436734956608, but that alone does not validate the published runtime. The operating-system termination cause is not conclusively established; memory contention was observed on this 24 GiB machine. No MPI count, seed, optimization, scale, budget or algorithm change was used to bypass the failure. This case awaits a rerun after resources are released. Failed attempts are retained separately and are not counted as successful numerical/performance evidence.

## Entrypoints, dependencies and commands

Every one of the 60 method/scale configurations compiled through the public `tools/build.py`. Each linked binary contains exactly one main function. Compiler dependency scans found all project headers and translation units inside the checkout; MPI headers are the only external non-system C++ dependency. Python 3.9+, a C++17 MPI compiler/launcher, and zsh/curl/gzip/shasum/awk for data setup are required. No original workspace source path or symbolic link is required.

Run these commands from the repository root after `zsh tools/download_datasets.sh`. Set `MPICXX` and `MPIRUN` if MPI is not on PATH. Change 1000 to 10000, 100000, or 1000000 for the other supported scales; the pending runtime case is identified above.

| Target | Actual main definition | Build | Run |
|---|---|---|---|
| UCP-SDTGP | [CED_schedule/UCP-SDTGP/main.cpp:57](../CED_schedule/UCP-SDTGP/main.cpp#L57) | `python3 tools/build.py --method UCP-SDTGP --scale 1000` | `python3 tools/run.py --method UCP-SDTGP --scale 1000` |
| MadDE | [comparators/MadDE/main.cpp:73](../comparators/MadDE/main.cpp#L73) | `python3 tools/build.py --method MadDE --scale 1000` | `python3 tools/run.py --method MadDE --scale 1000` |
| QPHH | [comparators/QPHH/main.cpp:82](../comparators/QPHH/main.cpp#L82) | `python3 tools/build.py --method QPHH --scale 1000` | `python3 tools/run.py --method QPHH --scale 1000` |
| FCA-G | [comparators/FCA-G/main.cpp:51](../comparators/FCA-G/main.cpp#L51) | `python3 tools/build.py --method FCA-G --scale 1000` | `python3 tools/run.py --method FCA-G --scale 1000` |
| SoEA-BBRL | [comparators/SoEA-BBRL/main.cpp:49](../comparators/SoEA-BBRL/main.cpp#L49) | `python3 tools/build.py --method SoEA-BBRL --scale 1000` | `python3 tools/run.py --method SoEA-BBRL --scale 1000` |
| HGA | [comparators/HGA/main.cpp:129](../comparators/HGA/main.cpp#L129) | `python3 tools/build.py --method HGA --scale 1000` | `python3 tools/run.py --method HGA --scale 1000` |
| BP-CDE | [comparators/BP-CDE/main.cpp:24](../comparators/BP-CDE/main.cpp#L24) | `python3 tools/build.py --method BP-CDE --scale 1000` | `python3 tools/run.py --method BP-CDE --scale 1000` |
| AMTSA | [comparators/AMTSA/main.cpp:84](../comparators/AMTSA/main.cpp#L84) | `python3 tools/build.py --method AMTSA --scale 1000` | `python3 tools/run.py --method AMTSA --scale 1000` |
| NL-SHADE | [comparators/NL-SHADE/main.cpp:159](../comparators/NL-SHADE/main.cpp#L159) | `python3 tools/build.py --method NL-SHADE --scale 1000` | `python3 tools/run.py --method NL-SHADE --scale 1000` |
| SLPSO-ARS | [comparators/SLPSO-ARS/main.cpp:147](../comparators/SLPSO-ARS/main.cpp#L147) | `python3 tools/build.py --method SLPSO-ARS --scale 1000` | `python3 tools/run.py --method SLPSO-ARS --scale 1000` |
| MetaDE | [comparators/MetaDE/main.cpp:209](../comparators/MetaDE/main.cpp#L209) | `python3 tools/build.py --method MetaDE --scale 1000` | `python3 tools/run.py --method MetaDE --scale 1000` |
| DTGP | [comparators/DTGP/main.cpp:54](../comparators/DTGP/main.cpp#L54) | `python3 tools/build.py --method DTGP --scale 1000` | `python3 tools/run.py --method DTGP --scale 1000` |
| DTGP-AM | [comparators/DTGP/main.cpp:54](../comparators/DTGP/main.cpp#L54) | `python3 tools/build.py --method DTGP-AM --scale 1000` | `python3 tools/run.py --method DTGP-AM --scale 1000` |
| UCP-DCDTGP | [CED_schedule/UCP-DCDTGP/main.cpp:59](../CED_schedule/UCP-DCDTGP/main.cpp#L59) | `python3 tools/build.py --method UCP-DCDTGP --scale 1000` | `python3 tools/run.py --method UCP-DCDTGP --scale 1000` |
| UCP-DTGP | [CED_schedule/UCP-DTGP/main.cpp:59](../CED_schedule/UCP-DTGP/main.cpp#L59) | `python3 tools/build.py --method UCP-DTGP --scale 1000` | `python3 tools/run.py --method UCP-DTGP --scale 1000` |

DTGP and DTGP-AM intentionally use the same real main with their original AM_ENABLED=0/1 settings. The three UCP targets have separate literal main definitions. NL-SHADE and SLPSO-ARS selectors are supplied by run.py from manifest.json; MetaDE explicit seed replication uses its native --seed argument. Custom binaries must be produced by build.py --output so the runner can verify method/scale metadata.

## Algorithm and numerical result equivalence

Original selected-source hashes were checked before validation. All 60 configurations have identical preprocessed C++ token streams per translation unit against the selected original sources when both use the manifest flags, allowing only assertion diagnostic locations and C++ adjacent-string concatenation. This checks effective includes and compile-time branches as well as source bodies. The second comparison retains longest-match multi-character C++ operators; its 60 configuration digests are in lexical_equivalence.json. Seven recorded historical compiler commands were also cross-checked; MetaDE differs only in an unused inline convergence helper and produces identical optimized LLVM IR with either flag list.

59 original/published pairs completed successfully; the final UCP-DTGP million-task pair is incomplete. The experiments were executed sequentially with MPI8, O2, MAXGEN=50, default seed 20260616, original rank seeding, original method budgets/global-search settings, and the same checksum-verified data. The published member ran through tools/run.py. The recording-only MPI wrapper adds per-rank stdout/stderr paths; protocol.json records transport, seeding and normalization details. MAXGEN=50 is the original upper limit: evaluation-capped methods retain their original earlier stopping rules (for example, MetaDE25 paired generations and BP-CDE49 generations), rather than being forced to consume a new full-generation budget. All 118 accepted paired executions exited zero on the recorded macOS/Clang/MPICH environment (environment.json); stdout after removing clock-only records matches on every rank, including final objectives, reported convergence and verification diagnostics. See runtime.json and per-rank logs. Hydra does not create a stdout/stderr file for a silent rank; absent rank files were compared as empty output. In addition, 45 of 46 available configuration-matched seed-20260616 objective checkpoints from pre-existing archives agree with the new published executions (historical_objectives.json). For the other 14 configurations, the evidence is the verified original-source rerun and effective-code equivalence; no older mismatched batch is substituted.

| Method | 1,000 | 10,000 | 100,000 | 1,000,000 |
|---|---:|---:|---:|---:|
| UCP-SDTGP | 28.546960798298194 | 37.757819654066324 | 38.870422783838357 | 40.665786276829778 |
| MadDE | 144.70828424905943 | 147.49628818457498 | 155.77284643719705 | 168.80244843932303 |
| QPHH | 149.708 | 155.313 | 159.901 | 174.223 |
| FCA-G | 137.31337037855181 | 145.30820186719461 | 153.30702341575244 | 168.52052014880215 |
| SoEA-BBRL | 148.13114545642495 | 154.39769470322048 | 156.10208572096246 | 173.29900018423271 |
| HGA | 146.23718123509727 | 152.91360072287793 | 155.63933417164893 | 172.29500320798888 |
| BP-CDE | 147.19150407454808 | 149.019715044343 | 156.82966091125746 | 171.20885657619331 |
| AMTSA | 152.14652011957401 | 153.46029086679303 | 159.00487200600261 | 173.49470584880706 |
| NL-SHADE | 148.418710469628 | 153.50649388790717 | 157.37785077582504 | 183.77297769913514 |
| SLPSO-ARS | 148.2449236372403 | 154.22674716843864 | 158.78140659772481 | 172.33307031373946 |
| MetaDE | 149.70669400101542 | 155.31265627964709 | 159.90105833915277 | 173.82259950300357 |
| DTGP | 30.806411251402384 | 53.824960612575161 | 38.024754464374581 | 61.29436734956608 |
| DTGP-AM | 34.751510057544451 | 48.36898162807173 | 49.147276458089827 | 61.29436734956608 |
| UCP-DCDTGP | 71.508471926114922 | 97.657415211320114 | 86.442010258520781 | 98.288212989518939 |
| UCP-DTGP | 31.16981107959419 | 39.472996466802456 | 38.357940066798896 | **Pending: signal 9** |

## Performance scope

The final power audit found system sleep events after 15:38. The earlier clean check covered only through 15:03. Per-run log intervals show no sleep overlap in the 118 accepted executions; the later interrupted attempts overlap sleep events and are excluded entirely from passing/runtime-performance evidence. Any overlapping elapsed clocks must be excluded from performance evidence. runtime.json and search_timings.csv flag the overlap; invalid single-pair timing ratios are blank. This audit does not confirm unchanged measured performance.

The search arithmetic, RNG call order, evaluation workload, MPI collectives, initialization and original search-loop timing code are preserved by the effective-source comparison. No optimization level, seed mode, generation count, process count, task scale or budget was reduced for this audit. Original search-timer values and single-pair ratios are also tabulated in [search_timings.csv](validation/github15_audit_20261208/search_timings.csv). Actual elapsed measurements remain in the raw logs; end-to-end wall times in runtime.json include launcher and data initialization and are not substituted for the original Time metric.

This is a fixed-seed equivalence audit, not a new ten-seed performance campaign or a statistical proof that wall-clock seconds are identical. CPU scheduling, frequency, I/O and MPI conditions can change observed time. The evidence supports preserved computational behavior and the 59 completed paired deterministic outcomes; it does not justify claiming invariant runtime distributions.

The reference is the selected implementation recorded in manifest/source provenance, not every historical result batch. Some historical campaigns used earlier selected variants or different optimization/initialization settings (including an HGA million-task O3/unified-initialization batch). The MetaDE console can additionally override the initial current solution per rank, whereas the selected standalone snapshot starts from archive best. That console override is a separate configuration and is not applied to this source. Those timings and earlier NL-SHADE/SLPSO-ARS/MetaDE batches must be matched to their own manifests before manuscript comparisons; this audit does not relabel them.

## Packaging/tooling corrections

- Corrected the malformed SHA-256 string for the 10,000-task compressed asset; the previous list prevented successful dataset setup.
- Corrected the stale 52-configuration description to 60.
- Added pre-launch binary method/scale metadata and required-data checks.
- Made checksum-valid dataset downloads and extractions reusable; verified repeated offline execution and recovery of a damaged extracted matrix using fixture assets.
- Verified all four GitHub release assets and their SHA-256 digests against the packaged asset list; verified all four runtime matrices against the raw-data list.
- Solver C++ files remain byte-for-byte unchanged from the audited GitHub revision.
