# Modbus table reference

[Русский](REGISTER_CAPABILITIES_RU.md)

Use this index to find API. For macro forms and examples, see
[register model](../en/03-register-model.md), [data types](../en/04-data-types-and-callbacks.md) and
[access and value rules](../en/05-access-and-validation.md).

## Data

| Address space | Entry | Direct access | Application callbacks |
| --- | --- | --- | --- |
| Holding Registers | `MbHoldingRegItem` | Read and write | `MbGetter`, `MbSetter` |
| Input Registers | `MbInputRegItem` | Read | `MbGetter` |
| Coils | `MbCoilItem` | Read and write | `MbBitGetter`, `MbBitSetter` |
| Discrete Inputs | `MbDiscreteInputItem` | Read | `MbBitGetter` |

`HREG`, `IREG`, `COIL` and `DI` create descriptors. The `_F` suffix explicitly requires a full write.
`_A` exposes a scalar array. `_FROM` exposes a window within it. Array `count` is the element count,
independent of byte length. For `BOOL`, one element represents one bit. For `BITFIELD*`, each element
spans one scalar.

`HREG_FIELD_A` and `IREG_FIELD_A` expose the same named field in each element of a structure array
through direct pointers. One call creates `count` ordinary descriptors. Set `count` to an unsuffixed
integer from `1` to `256` or a macro that expands to one. The `_FROM` forms are available. For writes,
`_F` and `_F_FROM` are also available. See the
[register model guide](../en/03-register-model.md#fields-in-an-array-of-structures) for detailed limits
and an example of a shorter map. Built-in scalars and compound types from `YAMBEX_USER_TYPES` are
supported. The catalog determines the Modbus width. The registered C/C++ type determines the size in
memory. Pass an `MB_TYPE_*` identifier. A numeric ID is invalid here.

Use `COIL_FIELD_A` and `DI_FIELD_A` with the same variants for Coils and Discrete Inputs. `BOOL` selects
a `bool`/`uint8_t` field. `BITFIELD*` selects the complete unsigned mask of the specified width. See
[bit fields in an array of structures](../en/03-register-model.md#bit-fields-in-an-array-of-structures).

Sort descriptors by address and keep their ranges disjoint. The compact length limit is `127`. With
`MB_EXTENDED_DESCRIPTOR_ROWS`, the limit is `32767`. In either case, the last address must not exceed
`65535`. Use the supplied macros to catch invalid lengths. A manual initializer can silently truncate
the value.

## Rules

| Task | Table | Main macros |
| --- | --- | --- |
| Register access | `MbRegAccessRule` | `AREG` |
| Bit access | `MbBitAccessRule` | `ABIT` |
| Holding Registers values | `MbRegValidationRule` | `VREG_RANGE_U/S/F`, `VREG_LIST_REF`, `VREG_MASK`, `VREG_USER` |
| Coil values | `MbCoilValidationRule` | `VCOIL`, `VCOIL_USER`, `VCOIL_MASK` |
| Broadcast register writes | `MbBroadcastRegRule` | `MB_BROADCAST_REG` |
| Broadcast bit writes | `MbBroadcastBitRule` | `MB_BROADCAST_COIL` |
| Post-write handlers | `MbPostWriteHandlerItem` | `MB_POST_HANDLER`, `MB_POST_MASK` |
| Post-write ranges for registers | `MbRegPostWriteRule` | `MB_REG_POST_WRITE` |
| Post-write ranges for bits | `MbCoilPostWriteRule` | `MB_COIL_POST_WRITE` |

Rules refer to Modbus addresses rather than descriptor indices. Value rules can overlap and are
evaluated in order. Data entries and access rules must have disjoint ranges within their respective
tables.

`MB_RULE_REPEAT(count, rule, addr, width, step, ...)` repeats `AREG`, `ABIT`, all `VREG_*`, `VCOIL_*`
and post-write rules at a constant address stride. Use `MB_RANGE_REPEAT(count, rule, addr, width, step)`
for the two-argument `MB_BROADCAST_REG` and `MB_BROADCAST_COIL` forms.
`MB_TABLE_REPEAT(count, row, ...)` passes the index to an application macro so you can select different
`MB_POST_HANDLER` contexts, masks or other entries. Each form supports `1`–`256` repetitions per call.
Nesting is unsupported. [Detailed limits](../en/05-access-and-validation.md#repeating-rule-entries).

## Binding

`MbTableRefs` holds pointers and exact entry counts. `MB_TABLE_ARRAY(array)` supplies both arguments for
an actual array. Pass the length explicitly for a pointer. Use `NULL, 0u` for an absent table. No end
sentinel is required.

`mbBuildMap(...)` checks the map and `mbBindMap(...)` binds it. `mbBuildAndBindMap(...)` combines both
operations. The static profile omits the builder. Check the map before binding.
[Table binding functions](../en/technical/table-ref-macros.md).

## Write behavior

`MB_WRITE_POLICY` selects `DIRECT`, `PREVALIDATE` or `BUFFERED`. These policies do not automatically
undo arbitrary callback side effects. Post-write handlers receive the write’s `bool success`
independently of reply delivery. For two interfaces sharing write access, use a shared `MbWriteGuard`. A
second write receives `0x06` when the guard is held.

With skip options enabled for gaps, denied writes or partial fields, the core can return a normal reply
after applying only part of the request. For the full contract, see
[specification](../SPECIFICATION.en.md).
