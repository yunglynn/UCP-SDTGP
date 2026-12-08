# Three UCP program entrypoints

Each entry below is an ordinary C++ file with its own literal
`int main(int argc, char** argv)` definition and full search loop.

| Version | Source entry | Encoding |
|---|---|---|
| UCP-SDTGP | [UCP-SDTGP/main.cpp](UCP-SDTGP/main.cpp) | Sigmoid direct encoding; selected formal fast3 implementation |
| UCP-DTGP | [UCP-DTGP/main.cpp](UCP-DTGP/main.cpp) | Selected high-score resource scoring and min-max operation sequencing under UCP |
| UCP-DCDTGP | [UCP-DCDTGP/main.cpp](UCP-DCDTGP/main.cpp) | Raw GP outputs, per-block min-max normalization; constant blocks zero |

From the repository root:

```sh
python3 tools/build.py --method UCP-SDTGP --scale 1000
python3 tools/build.py --method UCP-DTGP --scale 1000
python3 tools/build.py --method UCP-DCDTGP --scale 1000
```

Run each with the same method name through `tools/run.py`. Both encoding variants
retain UCP, the TGG surrogate, archive eight, MPI8, the original random streams,
50-generation search and periodic tree exchange. They are additional encoding
ablation targets, separate from the twelve comparison algorithms.

`comparators/DTGP/main.cpp` is the non-UCP comparator; it is not UCP-DTGP.
The common numerical model and true-verified TGG support are in `../common/ced/ucp/`;
shared tree evaluation, feature masks and encoding support are classified under
`../common/gp/`. The two non-sigmoid encoders use the tested read-only problem
adapter in `../common/ced/encoding_adapter/`.
