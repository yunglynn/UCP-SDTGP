# UCP-SDTGP

[main.cpp](main.cpp) contains this version's actual `main` function and full search loop.

```sh
python3 tools/build.py --method UCP-SDTGP --scale 1000
python3 tools/run.py --method UCP-SDTGP --scale 1000
```

Run these commands from the repository root. The manifest supplies the original
complete compiler flags and required evaluator translation units.

This is the selected formal sigmoid/fast3 version. Moving its entrypoint does
not replace it with the separate three-encoding campaign's timing batch.
