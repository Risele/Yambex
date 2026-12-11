# Additional desktop examples

[Русский](README.md)

`pc_master_side.c/.h` builds RTU requests, adds the CRC and checks the replies from a local `MbBase`.
The `.cpp` files contain the map and callbacks.

| File | Scenario |
| --- | --- |
| `minimal_datatypes_pc.cpp` | Built-in types, direct values, callbacks, a string and changes to access levels. |
| `multi_instance_pc.cpp` | Two independent `MbBase` instances share a map and have separate contexts. |
| `structure_array_callbacks_pc.cpp` | Array of structures, element selection by `offset` and partial writes. |

In the access demonstration, characters written to register `44` select the read and write levels. This
demonstrates level assignment. The device must provide authentication. Check addresses and limits
against the tables in the selected source.

For a first manual build, follow [example 01](../01_minimal_registers/README.en.md). Pass the
application type catalog to all modules. Do not reuse object files from a different profile.

`multi_instance_pc.cpp` demonstrates instance ownership. It does not by itself establish concurrency
safety. See the [integration model](../../docs/en/02-integration-model.md) for locking of shared fields.
