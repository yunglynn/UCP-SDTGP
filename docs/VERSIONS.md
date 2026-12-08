# Selected versions

These versions are resolved from selected forwarding entrypoints and verified source hashes, not from a table or folder timestamp.

| Method | Frozen source | Fingerprint |
|---|---|---|
| UCP-SDTGP | `baselines/ucp_sdtgp_formal_20261129/src` | `aec21711bafed15565423896f713d1b1f8fd4cf10ffb1c5450530b78ce7bbea8` |
| MadDE | `baselines/madde_four_items_20261128/src` | `dd6ac10657ae11a298dcc80ba9137dcd2b23148c83023a2fa142e4c241e53b35` |
| QPHH | `.` | `3be334b9594b90651e537ff030f8f08ed2067928800f1cde955033ce67bef0c6` |
| FCA-G | `baselines/fca_g_context_vector_20261129/src` | `61804368ae80c12e447ed050fc6b1e6ed1b343f2053c4521bd646f16d44edac1` |
| SoEA-BBRL | `baselines/soea_bbrl_restored_20261128/src` | `e2f7d7d1179d81759656bf4c8f3531515a0ad49d80626724a0c86058230039f1` |
| HGA | `baselines/hga_local_repair_20261129/src` | `63ebec6ba9baf72933c735d0d56d34064698f2137a3299975e686420cfe30bf8` |
| BP-CDE | `baselines/bpcde_no_cma_fourblock_20261128/src` | `ea58c8f79e1bfdc027db03a3a9b6c1f1addbd66369e5d37a8d8afb1ab134c8a0` |
| AMTSA | `baselines/amtsa_ced_bottleneck_20261128/src` | `a330650ad407c40995e1006478c84d6670ce96c5158241a816f39f3ac1d84c8a` |
| NL-SHADE | `baselines/nlshade_split_rng_20261129/src` | `214ee62c35ec121969147b756ade912fb0a829bef3262d01c3785f02e1242da0` |
| SLPSO-ARS | `baselines/slpso_ars_restored_20261129/src` | `487ae3f3956f559a13c899d06e7b0005ac724ace10b1f66d872c75828697e442` |
| MetaDE | `baselines/metade_substreams_400_20261129/src` | `aa0cafe0f1aa8d5b24eb4a97678a56ebac1e71fb0e806223168ac653fd1f73de` |
| DTGP | `results/dtgp_parallel_direct_baseline_20261127/src` | `5b65bca66230b31e7a570392a81e6b8d4047ba298a03292ce2de3517c05a4c93` |
| DTGP-AM | `results/dtgp_parallel_direct_baseline_20261127/src` | `5b65bca66230b31e7a570392a81e6b8d4047ba298a03292ce2de3517c05a4c93` |

Source hashes describe the pre-cleanup frozen selection. Publication files have separate release checksums. Dependency/cleanup manifests record removed files, fixed branches and shared aliases.

## Important version distinctions

- UCP-SDTGP is the selected formal fast3 version. DTGP/DTGP-AM use the selected parallel direct-scoring CED implementation.
- MadDE retains four selected memory/parameter corrections; SoEA retains paired SBX and stable selection.
- FCA-G uses continuous SaNSDE and a common full best context; BP-CDE uses four CED blocks and no CMA.
- HGA uses factory/capability-stage queue repair; it is not the earlier four-key-block implementation.
- AMTSA moves whole operations in the fixed CED model; it does not split task volumes.
- NL-SHADE uses the later selected separated RNG streams; SLPSO uses the selected restored singleton-island version.
- MetaDE uses separated executor substreams and the paired 400-call adaptation, not the old ten-seed implementation.
- Original mathematical-model/evaluator discrepancies identified during manuscript review are not silently repaired here. Such repairs would alter objective values and require a separate experiment.
