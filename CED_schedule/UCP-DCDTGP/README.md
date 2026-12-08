# UCP-DCDTGP

[main.cpp](main.cpp) contains this version's actual `main` function and full search loop.

```sh
python3 tools/build.py --method UCP-DCDTGP --scale 1000
python3 tools/run.py --method UCP-DCDTGP --scale 1000
```

Run these commands from the repository root. The manifest supplies the original
complete compiler flags and required evaluator translation units.

This is the tested three-encoding ablation source, with `ENCODING_MODE=1`.
UCP policies and surrogate remain enabled. No encoder is reconstructed from
a different comparator or from manuscript wording.
