# Компактные имена в текстовом журнале

[English](../../en/technical/compact-log-names.md)

`MB_LOG_COMPACT_NAMES` заменяет длинные имена событий, полей и
строковых значений на один печатный ASCII-символ. Цифры в
именах не используются: они остаются только в числовых значениях.

Опция влияет только на `mb_log_format.h`, `mcu_log.h` и `pc_log.h`.
`MbLogRecord`, `MB_LogEventId` и прикладные приёмники структурированных записей не меняются.
Полные имена остаются режимом по умолчанию.

```c
#define MB_LOG_ENABLE
#define MB_LOG_COMPACT_NAMES
#define MB_LOG_LEVEL_MAX 4u
```

Грамматика строки не меняется:

```text
[I] MAP_BOUND items=21
[I] R r=21
```

## События

Коды `A..Z` совпадают со стабильными значениями `MB_LogEventId`
`1..26`. Добавление новых событий не должно менять эти коды.

| Код | Событие | Код | Событие |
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

Неизвестный `MB_LogEventId` форматируется как `~`.

## Ключи полей

| Код | Ключ | Код | Ключ |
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

## Строковые значения

| Код | Значение | Код | Значение |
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

Уровни `E/W/I/D/T/B`, пробелы, `=`, десятичные и шестнадцатеричные
значения остаются без изменений.
