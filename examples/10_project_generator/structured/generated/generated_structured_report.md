# Generated structure-array callback example: Yambex build summary

Generated from schema 1; generator output format 2.
The project manifest is the source of truth; do not edit generated artifacts manually.

Generated deterministically from the project manifest. Exact byte sizes depend on
the target compiler ABI, alignment and linker options; this report lists structural
fields and compile-time capacities without pretending to know those target sizes.

## Protocol surface

- Built-in function codes: FC3, FC6, FC16
- Custom function codes: none
- Initial transports: rtu
- Buffered write window: not present

## Maps and instances

| Map ID | C symbol | Holding | Input | Coils | Discrete |
| --- | --- | --- | --- | --- | --- |
| sensor-map | `g_generated_sensor_map` | 1 | 0 | 0 | 0 |

| Instance ID | C symbol | Map ID | Address | Protocol |
| --- | --- | --- | --- | --- |
| sensor-rtu | `g_generated_structured_mb` | sensor-map | 1 | rtu |

## Fields present in `MbBase`

| Field | Type | Present because | Capacity |
| --- | --- | --- | --- |
| `slave_address` | `uint8_t` | `always` | — |
| `user_ctx` | `void*` | `always` | — |
| `output_buffer` | `uint8_t*` | `always` | — |
| `output_buffer_size` | `uint16_t` | `always` | — |
| `output_buffer_length` | `uint16_t` | `always` | — |
| `stage_value` | `MbValue` | `always` | `MB_LONGEST_TYPE_BYTES` |
| `send_func` | `MbSendFn` | `always` | — |
| `send_ctx` | `void*` | `always` | — |
| `request_buffer` | `uint8_t*` | `always` | — |
| `request_buffer_length` | `uint16_t` | `always` | — |
| `request_pdu_offset` | `uint16_t` | `always` | — |
| `pdu_offset` | `uint16_t` | `always` | — |
| `reg_map` | `const MbTableMap*` | `always` | — |

## Fields present in `MbStats`

`MbStats` remains a public type, but no `MbStats` object is embedded in `MbBase` because `MB_FEATURE_STATS` is disabled.

| Field | Type | Present because |
| --- | --- | --- |
| `frames_received` | `volatile uint32_t` | `base MbStats` |
| `frames_sent` | `volatile uint32_t` | `base MbStats` |
| `crc_errors` | `volatile uint32_t` | `base MbStats` |
| `length_errors` | `volatile uint32_t` | `base MbStats` |
| `address_errors` | `volatile uint32_t` | `base MbStats` |
| `unsupported_fc_errors` | `volatile uint32_t` | `base MbStats` |
| `broadcast_frames` | `volatile uint32_t` | `base MbStats` |
| `exception_responses_sent` | `volatile uint32_t` | `base MbStats` |
| `callback_errors` | `volatile uint32_t` | `base MbStats` |
