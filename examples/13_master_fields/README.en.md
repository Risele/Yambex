# One reply without a group

[Русский](README.md)

The example runs FC03 at address 999 for 15 registers with a 30 ms reply timeout. The fields have type
`INT16`. The example does not assign device-specific meanings to the registers. The reply is simulated
in `main.c`. Connect UART, DMA and the queue separately in the device.

The configuration enables field processing, a separate lock binding and a publication hook. Groups, the
scheduler and the executor are optional here. `DeviceData` holds the working data. Table entries point
directly to its fields. The external workspace holds the complete reply for validation before
publication.

```sh
gcc -std=c99 -Isrc -Iexamples/13_master_fields \
  -DYAMBEX_MASTER_CONFIG_HEADER=master_options.h \
  examples/13_master_fields/main.c src/mb_master.c src/mb_crc.c \
  src/mb_master_groups.c -o master_fields
```

Run the command from the package root. With groups disabled, only field processing is compiled from
`mb_master_groups.c`. Use `yambex_master_fields.h` as the application header. The same table declaration
can also be used with C11 and C++11.

The demonstration `DataGuard` is not a mutex for concurrent tasks. On the device, replace `try_lock` and
`unlock` with callbacks for the shared data lock. Every participant in publication must follow the same
locking protocol. `metadata` runs under the lock. `published` runs after release.

If cancelling before the reply arrives, call `mbMasterFieldsCancel`, then cancel and finish the core
operation as usual. After conversion, cancel only the publication. The receive buffer has already been
released. The operation owner enforces any deadline for acquiring the lock.

See [field processing, locking and static plans](../../docs/MASTER_FIELDS_EN.md).

Run `./master_fields`. On success the program prints `FC03/999/15: fields and metadata published once`
and exits with code 0.
[First exchange without field publication](../../docs/en/01-master-quick-start.md).
