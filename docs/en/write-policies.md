# Choosing a Slave write policy

[Русский](../ru/write-policies.md)

Choose the policy according to which changes your application can accept after a failure. Each policy
applies to one request. Tasks that access the same fields concurrently need shared protection.

| Application requirement | Policy | What to check in firmware |
| --- | --- | --- |
| Applying the first part of the request is acceptable | `MB_WRITE_POLICY_DIRECT` | The client can determine which values were written before retrying. |
| All values must pass validation before the first change | `MB_WRITE_POLICY_PREVALIDATE` | Validation has no side effects and conditions stay stable between passes. |
| Direct fields must retain their initial values if preparation fails | `MB_WRITE_POLICY_BUFFERED` | The buffer in each `MbBase` can hold the request. The application handles external side effects from setters. |

## Data after a failed write

Suppose address 0 maps directly to a field containing 10. Address 1 maps to a parameter containing 20
and has a setter. FC16 requests values 11 and 21. The setter for the second parameter can fail before
changing it.

- `DIRECT` writes 11 to address 0. If the second setter fails, the values are 11 and 20.
- `PREVALIDATE` first validates both values. If validation rejects 21, the values remain 10 and 20. If
  both checks pass but the setter fails during application, the first field retains 11.
- `BUFFERED` stages changes to direct fields and calls the setters. If the second setter fails, the
  direct field retains 10. If an earlier setter switched an output or queued a job, the application is
  responsible for that action.

## Write policies

`MB_WRITE_POLICY` sets the policy for the whole build.

| Policy | Setter calls | Scope of guarantee |
| --- | --- | --- |
| `DIRECT` | One call per value with `is_validation_pass=0`. | Values are checked and applied in order. A later error leaves earlier changes in place. |
| `PREVALIDATE` | First `is_validation_pass=1` for validation, then `0` to apply. | A validation failure prevents the apply pass. A failure during the apply pass leaves earlier changes in place. |
| `BUFFERED` | One call with `is_validation_pass=0`. | Direct storage changes only after staging succeeds. Setter side effects persist. |

During validation, do not change variables, GPIO or flash. Use the following pattern:

```c
static int write_limit(uint16_t base_addr,
                       uint16_t offset,
                       const MbValue* in,
                       uint16_t word_count,
                       uint8_t is_validation_pass,
                       void* ctx)
{
    AppState* app = (AppState*)ctx;

    (void)base_addr;
    (void)offset;

    if (!app || !in || word_count != 1) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }

    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
        if (in->u16 > 3000u) {
            return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
        }
    }

    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        app->limit = in->u16;
    }

    return MB_SETTER_OK;
}
```

In `DIRECT` and `BUFFERED`, both `MB_SETTER_SHOULD_VALIDATE(...)` and `MB_SETTER_SHOULD_APPLY(...)` are
true during the single call. In `PREVALIDATE`, they distinguish the two passes. To guarantee the write
as a group, keep conditions stable and ensure that applying validated values cannot fail. See
[integration model](02-integration-model.md) for admission across multiple ports.

### `BUFFERED` details

`MbBase` contains a fixed buffer. The operation needs no heap or external workspace. FC16 copies the
request data as one range. FC15 copies one range of packed bytes. During staging, setters run with the
usual `user_ctx`. Direct storage still contains the original values. The same buffer holds staged
register values.

For a direct bit field with a getter, the core calls the getter once per affected scalar. This happens
after the setters and before the first direct write. For a partial write, the core saves the retrieved
value and replaces only the bits in the request. For a full write, the request supplies all bits. If the
getter fails or the buffer is too small, the core returns exception `04` before changing direct fields.
With access control enabled, the getter must preserve the write access level. The core checks it after
staging each map entry.

After staging succeeds, the core commits the values to direct storage without repeating the checks or
register conversions. This final pass unpacks and writes direct Coils. See
[configuration reference](06-configuration.md) for the buffer size.

The core does not copy or undo external side effects of setters. The application can defer those actions
or compensate for them in a post-write handler with `success=false`. If validation fails in
`PREVALIDATE`, these handlers do not run. Validation must therefore have no side effects.


## Sizing the staging buffer

The register staging buffer size in bytes is
`2 * MB_MAX_WRITE_REGS_PER_REQ + 2 * MB_LONGEST_TYPE_BYTES - 4`. The base size for Coils is 246 bytes.
When Coils are available and `MB_FEATURE_BIT_CALLBACKS` is enabled, add `2 * MB_LONGEST_BIT_TYPE_BYTES`
bytes. If necessary, set `MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES` to a value from 246 through 65535.
Each instance contains one buffer, `MB_WRITE_TRANSACTION_WINDOW_BYTES`, sized to the larger requirement.

For FC15, allow one byte per eight request bits, rounded up. FC05 needs one byte. For partial writes to
direct bit fields with getters, also allow space for each original scalar. For example, if the request
changes one bit out of eight, the core takes the other seven from the retrieved value. If the buffer is
too small, direct fields retain their original values.

[Build options](06-configuration.md) · [Post-write handlers](08-post-write-handlers.md) ·
[Shared data protection](02-integration-model.md)

[Write policy diagram](../UML_DIAGRAMS.en.md#choosing-a-write-policy).
