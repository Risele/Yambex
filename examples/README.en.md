# Yambex examples

[Русский](README.md)

For a first exchange without a board, follow the [Slave quick start](../docs/en/01-quick-start.md) or
[Master quick start](../docs/en/01-master-quick-start.md). The example build commands use Bash.

| Example | What to connect | What to check |
| --- | --- | --- |
| [01. Minimal map](01_minimal_registers/README.en.md) | Two temperature fields | FC06 changes register 0. FC03 reads back 250. |
| [02. Data types](02_datatypes/README.en.md) | Built-in types, a string and an application structure | Compare reply bytes with each field’s representation. |
| [03. Access control](03_access_control/README.en.md) | Read and write levels | Compare the replies for allowed and denied access. |
| [04. Application callbacks](04_callbacks/README.en.md) | Computed reads and validated writes | Check the callback context and the state after a write. |
| [05. Strings](05_strings/README.en.md) | A string in a register window | Check the padding of unused bytes and the write result. |
| [06. Bits](06_coils_bits/README.en.md) | Coils and Discrete Inputs | Compare the reply bits with the application’s Boolean fields. |
| [07. Array of structures](07_struct_array_callbacks/README.en.md) | Field addressing through callbacks | Use the request address to identify the changed element. |
| [08. Receiving RTU frames](08_rx_buffer_pipeline/README.en.md) | Contiguous or ring buffer | Compare processing of the same frame in both storage layouts. |
| [09. Custom function](09_custom_function_codes/README.en.md) | Device-specific function table | Check the function reply and rejection of an invalid request. |
| [11. Two Master lines](11_master_integration/README.en.md) | One shared profile and two instances | The two devices return values 41 and 42. Compare per-part publication with whole-group publication. |
| [12. Static map](12_static_map/README.en.md) | Table definition and map binding | Check that the field can be read after binding. |
| [13. Fields from one reply](13_master_fields/README.en.md) | Publishing 15 fields under a lock | Publication waits while the lock is held. One notification follows release. |
| [14. Field and rules](14_xmacro/README.en.md) | One definition for the map and its validation rules | Check the write at address 65535 and rejection of an invalid value. |

Examples 01–07 have `PC`, `Arduino_AVR`, `Arduino_STM32` and `STM32_bare_metal` versions. The desktop
examples exchange frames in memory. For a board, select the pins, configure the serial port and connect
the device drivers.

[Synchronization and TCP frame assembly](reference/README.en.md) ·
[Build profiles](profiles/README.en.md) · [Desktop examples](pc/README.en.md) ·
[Arduino](arduino/README.en.md) · [Microcontroller template](mcu/mcu_example.c)
