# Describing access before processing a request

[Русский](../../ru/technical/request-access.md)

With `MB_FEATURE_REQUEST_HOOKS`, the pre-request hook can call `mbDescribeRequestAccess` to select
mutexes for coherent groups of data. It reports the Modbus address space, direction, start address and
quantity. The quantity is in registers or bits according to the address space.

```c
static uint8_t before_request(MbBase* mb,
                              const MbValidationResult* request, void* ctx)
{
    MbRequestAccess access;
    MbRequestAccessStatus status = mbDescribeRequestAccess(mb, request, &access);
    /* Select the groups, try to acquire their locks without waiting,
       and store the acquired-lock state in this port's ctx. */
    return application_lock_groups(status, &access, ctx);
}
```

The snippet illustrates the call. Supply your own implementation of `application_lock_groups`. Read the
`access` fields only if the result is `MB_REQUEST_ACCESS_OK`. For a working example with several groups,
see [`mb_range_mutex.c`](../../../examples/reference/mb_range_mutex.c).

## Result and validation scope

| Result | Value |
| --- | --- |
| `MB_REQUEST_ACCESS_OK` | The access descriptor has been populated. The request format and numeric range are valid. |
| `MB_REQUEST_ACCESS_UNAVAILABLE` | There is no standard descriptor for this function. The function is custom or its area is disabled. |
| `MB_REQUEST_ACCESS_INVALID` | Invalid arguments, length, quantity, FC05 value or data size, or a range extending past `65535`. |

These are API return values, **separate from Modbus exception codes**. Do not return them directly from
the pre-request hook. An error leaves the output object unchanged.

The enabled functions FC01/02/03/04/05/06/15/16 are supported. For FC05/06, the quantity is one. The
function uses the same length and parameter parsing as the function handlers and broadcast range checks.
It checks whether the bound frame contains the requested bytes and supports a frame read callback. The
function does not recheck integrity, the device address or MBAP. Pass the `MbValidationResult` received
by the pre-request hook for the current frame.

A successful description **does not grant access**. It does not check map coverage, user permissions,
current values, device state or application checks. The pre-request hook runs after frame validation and
before these execution checks. It can therefore see some invalid function parameters. It does not
receive a damaged CRC/MBAP frame.

On `MB_REQUEST_ACCESS_INVALID`, the example returns `MB_STATUS_OK` without locking. The function handler
then reports its normal error. For a custom function, the example conservatively locks all configured
groups. The device can parse its own custom function instead. The core cannot infer its access
requirements.

## Locking contract

The application defines the groups and their address ranges. The example stores these in separate
`MbExampleDataGroup` objects outside the library descriptors. One request can intersect several groups.
All participants acquire them in one order. The post-request hook releases only acquired resources, in
reverse order. If acquisition fails partway, release the locks already acquired. Do not list the same
nonrecursive mutex twice among selected entries.

Use the same group list and order on all ports. Keep them unchanged during operation. Keep separate
`held` state for every port. Data producers must use the same locking protocol. The library provides no
FreeRTOS synchronization and does not protect the entire `MbBase` instance. The lock stays held during
`send_func` and the completion handlers. See [integration boundaries](integration-boundaries.md) for
send timing requirements.

Call the function before building the reply, while the original frame is intact. When a request and
reply share a buffer, do not parse the original bytes later. For later processing, save the
`MbRequestAccess` values and required `MbValidationResult` fields in the port context. Do not retain a
frame pointer.

The application supplies the `MbRequestAccess` output structure. The core parses the request again
during execution. Selecting a lock before processing does not authorize data access.
