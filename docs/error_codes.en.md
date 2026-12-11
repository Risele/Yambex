# Yambex error codes

[Русский](error_codes.md)

The table describes how the core uses each code. The `MbProcessResult.outcome` field and `MB_SEND_*`
codes are separate API results. They are distinct from Modbus exceptions.

| Code | Identifier | Meaning |
| --- | --- | --- |
| `0x01` | `MB_STATUS_ILLEGAL_FUNCTION` | The function is unsupported or its address space is disabled. |
| `0x02` | `MB_STATUS_ILLEGAL_DATA_ADDRESS` | The address or range is unmapped, or access control is configured to return this code. |
| `0x03` | `MB_STATUS_ILLEGAL_DATA_VALUE` | The request format or value is invalid. The configured setter or access denial can also return this code. |
| `0x04` | `MB_STATUS_SLAVE_DEVICE_FAILURE` | An operation or an application callback failed. |
| `0x05` | `MB_STATUS_ACKNOWLEDGE` | Service state indicating acknowledgment. |
| `0x06` | `MB_STATUS_SLAVE_DEVICE_BUSY` | The shared write guard is held or the port is in the busy service state. |
| `0x0A` | `MB_STATUS_GATEWAY_PATH_UNAVAILABLE` | The gateway cannot provide a path to the target device. |
| `0x0B` | `MB_STATUS_GATEWAY_TARGET_DEVICE_FAILED` | The gateway received no reply from the target device. |

In an exception reply, the Slave sets the high bit of the function code. The next byte contains the
exception code from the table. For example, `83 02` means that the Slave rejected the read range for
FC03. For Master outcome `result.outcome == MB_MASTER_EXCEPTION`, read the device’s original exception
code from `result.exception`.

`MB_GETTER_ERROR_EXC_CODE` and `MB_SETTER_VALIDATION_ERROR_CODE` select `0x03` or `0x04` for their
respective unspecified errors. Explicit `MB_SETTER_EXC_ILLEGAL_DATA_VALUE` and
`MB_SETTER_EXC_SLAVE_DEVICE_FAILURE` select the code independently of the configuration.

An invalid RTU CRC or a frame addressed to another device usually receives no reply. A broadcast RTU
request receives no reply, including on failure. Custom handlers use the permitted codes defined in the
public headers. For the full contract, see [specification](SPECIFICATION.en.md).

## Distinguishing outcomes

| Where to look | How to interpret the result |
| --- | --- |
| `MbProcessResult.outcome` on the Slave | Indicates whether the core processed the request and attempted to send a reply. A broadcast write produces no reply on the line. |
| `MbProcessResult.send_status` | `MB_SEND_OK` indicates that the transport accepted the reply bytes. `MB_SEND_FAILED` reports a transport failure. With `MB_SEND_NOT_ATTEMPTED`, the send callback was not called. |
| `MbMasterResult.outcome` | `MB_MASTER_TIMEOUT` indicates that the deadline expired. For `MB_MASTER_TRANSPORT_ERROR`, check `transport_error`. For `MB_MASTER_EXCEPTION`, the device returned an exception reply. |

If a write returns exception `0x06` when two ports are in use, check the shared write guard and the
port’s service state. For the order of checks, see [integration model](en/02-integration-model.md).

[Diagram of RTU failure conditions](UML_DIAGRAMS.en.md#causes-of-rtu-rejection).
