# Program entries and selected source versions

There are thirteen original comparison-study methods plus two UCP encoding ablations, for fifteen build targets. Entry names are explicit; a comparison method and an encoding ablation are not interchangeable.

| Build target | Real entry | Group | Source fingerprint |
|---|---|---|---|
| UCP-SDTGP | `CED_schedule/UCP-SDTGP/main.cpp` | primary | `aec21711bafed15565423896f713d1b1f8fd4cf10ffb1c5450530b78ce7bbea8` |
| MadDE | `comparators/MadDE/main.cpp` | comparison | `dd6ac10657ae11a298dcc80ba9137dcd2b23148c83023a2fa142e4c241e53b35` |
| QPHH | `comparators/QPHH/main.cpp` | comparison | `3be334b9594b90651e537ff030f8f08ed2067928800f1cde955033ce67bef0c6` |
| FCA-G | `comparators/FCA-G/main.cpp` | comparison | `61804368ae80c12e447ed050fc6b1e6ed1b343f2053c4521bd646f16d44edac1` |
| SoEA-BBRL | `comparators/SoEA-BBRL/main.cpp` | comparison | `e2f7d7d1179d81759656bf4c8f3531515a0ad49d80626724a0c86058230039f1` |
| HGA | `comparators/HGA/main.cpp` | comparison | `63ebec6ba9baf72933c735d0d56d34064698f2137a3299975e686420cfe30bf8` |
| BP-CDE | `comparators/BP-CDE/main.cpp` | comparison | `ea58c8f79e1bfdc027db03a3a9b6c1f1addbd66369e5d37a8d8afb1ab134c8a0` |
| AMTSA | `comparators/AMTSA/main.cpp` | comparison | `a330650ad407c40995e1006478c84d6670ce96c5158241a816f39f3ac1d84c8a` |
| NL-SHADE | `comparators/NL-SHADE/main.cpp` | comparison | `214ee62c35ec121969147b756ade912fb0a829bef3262d01c3785f02e1242da0` |
| SLPSO-ARS | `comparators/SLPSO-ARS/main.cpp` | comparison | `487ae3f3956f559a13c899d06e7b0005ac724ace10b1f66d872c75828697e442` |
| MetaDE | `comparators/MetaDE/main.cpp` | comparison | `aa0cafe0f1aa8d5b24eb4a97678a56ebac1e71fb0e806223168ac653fd1f73de` |
| DTGP | `comparators/DTGP/main.cpp` | comparison | `5b65bca66230b31e7a570392a81e6b8d4047ba298a03292ce2de3517c05a4c93` |
| DTGP-AM | `comparators/DTGP/main.cpp` | comparison | `5b65bca66230b31e7a570392a81e6b8d4047ba298a03292ce2de3517c05a4c93` |
| UCP-DCDTGP | `CED_schedule/UCP-DCDTGP/main.cpp` | encoding_ablation | `f979d2b30807a7e06cceb0e1fceb979be2ac2a6dde132afe7cd7b9d6388122a4` |
| UCP-DTGP | `CED_schedule/UCP-DTGP/main.cpp` | encoding_ablation | `f979d2b30807a7e06cceb0e1fceb979be2ac2a6dde132afe7cd7b9d6388122a4` |

The UCP-DTGP/UCP-DCDTGP sources are hash-verified against the frozen three-encoding campaign before extraction. Their source fingerprint is common; their explicit encoding_mode and compiler flags distinguish the two builds. UCP-SDTGP retains the separate selected formal source and its original numerical behavior.
