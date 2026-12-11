# A field and its rules

[Русский](README.md)

`main.c` defines Holding Registers and Coils in a shared description. Each list entry specifies the
binding, access, validation and optional post-write actions. An empty cell or `NULL` omits the
corresponding rule. The data table also includes an ordinary `HREG` entry.

The example reads fields in an array of structures and writes to address `65535`. It rejects an invalid
value, writes one Coil and rejects a write to the measurement area. `saveConfiguration` increments the
count of successful writes. On the device, this callback could schedule a save. The example performs no
flash write.

Build from the library root:

```sh
gcc -std=c99 -O2 -Wall -Wextra -Werror -Isrc -Iexamples/14_xmacro \
  -DYAMBEX_PROJECT_CONFIG_HEADER=xmacro_config.h \
  examples/14_xmacro/main.c src/yambex.c src/mb_crc.c src/mb_frame.c \
  src/mb_map.c src/mb_register_pipeline.c src/mb_bit_pipeline.c src/mb_access.c \
  -o example14
```

In PowerShell, quote the definition containing a period as follows:
`'-DYAMBEX_PROJECT_CONFIG_HEADER=xmacro_config.h'`. Exit code `0` indicates that all example checks
passed.

Compile the same `main.c` as C11 or C++11. Keep the core in C99 and pass one common configuration to all
translation units. For static, directly addressable C++11 tables, compile-time map preparation is
selected automatically.

When porting, keep the named fields and establish a common data-locking protocol with producer tasks.
Replace the simulated transport with the device adapter.

For the full contract, see [shared field definition](../../docs/en/technical/x-macro.md).
