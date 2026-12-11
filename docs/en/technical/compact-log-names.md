# Compact log names

[Русский](../../ru/technical/compact-log-names.md)

`MB_LOG_COMPACT_NAMES` replaces long event names, field names and string values with a single printable
ASCII character. Names use no digits, so digits occur only in numeric values.

The option affects only `mb_log_format.h`, `mcu_log.h` and `pc_log.h`. `MbLogRecord`, `MB_LogEventId`
and application sinks for structured records are unaffected. Full names are the default.

```c
#define MB_LOG_ENABLE
#define MB_LOG_COMPACT_NAMES
#define MB_LOG_LEVEL_MAX 4u
```

The log line format stays the same:

```text
[I] MAP_BOUND items=21
[I] R r=21
```

## Events

`A..Z` codes correspond to the stable `MB_LogEventId` `1..26` values. Keep existing codes when adding
events.

| Code | Event | Code | Event |
| --- | --- | --- | --- |
| `A` | `OUTER_RANGE_READ` | `N` | `MALFORMED_MBAP` |
| `B` | `OUTER_RANGE_WRITE` | `O` | `CALLBACK_GETTER_ERROR` |
| `C` | `HOLE_READ` | `P` | `CALLBACK_SETTER_ERROR` |
| `D` | `HOLE_WRITE` | `Q` | `MAP_BUILD_FAILED` |
| `E` | `ACCESS_DENIED_READ` | `R` | `MAP_BOUND` |
| `F` | `ACCESS_DENIED_WRITE` | `S` | `ACCESS_LEVEL_CHANGED` |
| `G` | `PARTIAL_READ` | `T` | `PROTOCOL_MODE_CHANGED` |
| `H` | `PARTIAL_WRITE_SKIP` | `U` | `REQ_RX` |
| `I` | `PARTIAL_WRITE_EXC` | `V` | `RESP_TX` |
| `J` | `CRC_ERROR` | `W` | `READ_REQ` |
| `K` | `INVALID_LENGTH` | `X` | `WRITE_REQ` |
| `L` | `WRONG_ADDRESS` | `Y` | `SERVICE_STATE` |
| `M` | `UNSUPPORTED_FC` | `Z` | `BUS_RX` |

An unknown `MB_LogEventId` is formatted as `~`.

## Field keys

| Code | Key | Code | Key |
| --- | --- | --- | --- |
| `a` | `fc` | `m` | `reason` |
| `b` | `addr` | `n` | `index` |
| `c` | `qty` | `o` | `table` |
| `d` | `crc` | `p` | `required` |
| `e` | `frame_len` | `q` | `available` |
| `f` | `recv_addr` | `r` | `items` |
| `g` | `expected_addr` | `s` | `kind` |
| `h` | `protocol_id` | `t` | `old` |
| `i` | `mbap_len` | `u` | `new` |
| `j` | `actual_len` | `v` | `mode` |
| `k` | `hole_addr` | `w` | `unit` |
| `l` | `hole_qty` | `x` | `status` |

## String values

| Code | Value | Code | Value |
| --- | --- | --- | --- |
| `!` | `rtu` | `,` | `reg_ovf` |
| `#` | `tcp` | `-` | `reg_order` |
| `$` | `read` | `.` | `bit_ovf` |
| `%` | `write` | `/` | `bit_order` |
| `&` | `coils` | `:` | `tbl` |
| `(` | `di` | `;` | `work_buf` |
| `)` | `holding` | `<` | `post_hdl` |
| `*` | `input` | `>` | `post_reg` |
| `+` | `unknown` | `?` | `post_coil` |
| `@` | `hval` | `^` | `hacc` |
| `_` | `iacc` | `{` | `cval` |
| `\|` | `cacc` | `}` | `dacc` |

`E/W/I/D/T/B` levels, spaces, `=`, decimal values and hexadecimal values retain their representation.
