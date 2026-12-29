# Stock v1.10.0 protocol definition

`gaggimate_stock.proto` and `gaggimate_stock.options` are upstream's `lib/NanoPbComm/proto/gaggimate.proto` and
`gaggimate.options` at tag `v1.10.0`, the firmware a stock board runs. `test_sensor_data_compat` generates a
codec from them and exchanges frames with the fork's codec.

The only difference from upstream is the package name (`gaggimate_stock` for `gaggimate`), which prefixes the
generated C names so both codecs link into one program. A package name is not part of the wire format.

To regenerate, or to check that nothing else differs:

```shell
git show v1.10.0:lib/NanoPbComm/proto/gaggimate.proto | sed 's/^package gaggimate;$/package gaggimate_stock;/' > gaggimate_stock.proto
git show v1.10.0:lib/NanoPbComm/proto/gaggimate.options | sed 's/^gaggimate\./gaggimate_stock./' > gaggimate_stock.options
```

Do not edit these files to follow the fork's protocol: they stand for the boards the fork must keep working with.
