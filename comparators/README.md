# Twelve comparison algorithms

Each implementation directory contains ordinary source files and a `main.cpp`.
DTGP and DTGP-AM intentionally share one module; `AM_ENABLED` selects their
original difference. All twelve method names remain independent build targets.

| Build method | Entry |
|---|---|
| DTGP, DTGP-AM | `DTGP/main.cpp` |
| MadDE | `MadDE/main.cpp` |
| QPHH | `QPHH/main.cpp` |
| FCA-G | `FCA-G/main.cpp` |
| SoEA-BBRL | `SoEA-BBRL/main.cpp` |
| HGA | `HGA/main.cpp` |
| BP-CDE | `BP-CDE/main.cpp` |
| AMTSA | `AMTSA/main.cpp` |
| NL-SHADE | `NL-SHADE/main.cpp` |
| SLPSO-ARS | `SLPSO-ARS/main.cpp` |
| MetaDE | `MetaDE/main.cpp` |

Use `python3 tools/build.py --method METHOD --scale 1000` from the repository root.
The manifest includes every required shared translation unit and preserves the
selected exact-counter/evaluation-budget flags. Common files are in `../common/`;
method-specific evaluator variants remain local.
