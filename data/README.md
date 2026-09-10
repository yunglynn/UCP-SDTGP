# UCP-PEA four-scale datasets

The benchmark contains 1,000, 10,000, 100,000 and 1,000,000 task instances.
Matrices are distributed through the
[datasets-v1 release](https://github.com/yunglynn/UCP-PEA/releases/tag/datasets-v1).

From the repository root, download missing matrices and verify all four files:

```sh
tools/download_datasets.sh
(cd data && shasum -a 256 -c SHA256SUMS)
```

Existing local matrices can be reused if their checksums match. The million-task
instance uses `datamatrix_1000000_compact`; the other three use
`datamatrix_1000`, `datamatrix_10000` and `datamatrix_100000`.

The `.meta` files, power data and both checksum manifests are version-controlled.
See the [dataset guide](../docs/DATASETS_GUIDE.md) for formats, generation,
validation and solver configuration. Dataset contents and checksums are unchanged.
