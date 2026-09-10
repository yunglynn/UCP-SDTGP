# UCP-PEA baseline implementations

This directory contains eight standalone CED implementations used in the
comparison with UCP-PEA:

| Method | Source file |
|---|---|
| MadDE | [madde.cpp](madde.cpp) |
| QPHH | [qphh.cpp](qphh.cpp) |
| FCA-G | [fca_g.cpp](fca_g.cpp) |
| SoEA-BBRL | [soea.cpp](soea.cpp) |
| HGA | [hga.cpp](hga.cpp) |
| Bi-Population CDE | [bipop_cde.cpp](bipop_cde.cpp) |
| AMTSA | [amtsa.cpp](amtsa.cpp) |
| MetaDE | [metade.cpp](metade.cpp) |

NL-SHADE-LBC and SLPSO-ARS are implemented in
[RecentSchedulingAlgorithms.cpp](../CED_schedule/RecentSchedulingAlgorithms.cpp),
completing the ten baseline methods.

Each standalone solver owns its initialization, variation, selection, parameter
adaptation and MPI communication. They share the CED loader and exact scheduling
objective, without using UCP-PEA's sparse operator, hybrid surrogate or policy.
Population access and communication are method-specific.

MetaDE compares its current and new DE parameter settings using one exactly
evaluated candidate per setting. Its shared population, reference slots and
true-evaluation counts are documented in the
[MetaDE protocol](../docs/METADE_PROTOCOL.md). The upstream
[GPL-3.0 license](reproduction_2026/MetaDE_LICENSE) is included.

See the [baseline guide](../docs/BASELINES_GUIDE.md) for build/run commands and
source provenance, and [REPRODUCTION_AUDIT.md](REPRODUCTION_AUDIT.md) for the
original baseline adaptation details.
