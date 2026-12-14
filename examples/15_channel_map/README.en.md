# 15. Three-channel field map

[Русский](README.md)

From the package root

```sh
python examples/run.py 15
```

[main.c](main.c) contains the [README map](../../README.md#english) and an in-memory RTU exchange with CRC checks. Four tables share one application structure. FC04 reads six registers at address 3 and returns 1, 2 and 3. FC16 at 6–7 changes only the first limit of channel index 1. FC06 for half a limit and FC16 with value 101 are rejected. Holding 16 updates the second channel delay. The example also checks the offsets array, Coils and Discrete Inputs.

Compare [example 07](../07_struct_array_callbacks/README.en.md), where a callback computes the index from the offset. See the [mapping macros](../../docs/en/03-register-model.md).

[All examples](../README.en.md)
