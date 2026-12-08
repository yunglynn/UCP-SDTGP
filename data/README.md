# Benchmark data

Use `zsh tools/download_datasets.sh` from the repository root. It downloads the
four original dense/compact instances from the `datasets-v1` release, checks the
compressed assets, extracts them, and checks the raw files. The million-scale
input is `datamatrix_1000000_compact`; the others are `datamatrix_1000`,
`datamatrix_10000` and `datamatrix_100000`. Metadata, power data and checksum
manifests are version controlled. Matrix bytes are not changed by this release.
