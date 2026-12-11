# Access control and value validation

[Русский](../ru/05-access-and-validation.md)

Access control determines whether a request can read or write an address range. Value validation
determines whether the requested data can be applied. The application authenticates the party accessing
the device. Yambex adds no authentication exchange to Modbus.

## Access levels

The current read and write levels are independent and lie within `0..MB_ACCESS_LEVEL_MAX`. Without a
rule, the range is accessible at level `0`. The application assigns the levels:

```c
mbSetReadAccessLevel(&g_mb, 1);
mbSetWriteAccessLevel(&g_mb, 2);
```

Assign levels in the context that owns `MbBase` or under a lock used for every access to that instance.
Do not change access conditions during a multi-value write that has already passed preliminary
validation.

`RO` and `ReadOnly` denote `MB_ACCESS_LEVEL_READ_ONLY`, a special flag. They prohibit writes at every
current level and are valid only in the write argument. Value `15` is reserved for this flag. The
highest ordinary level is `14`.

```c
AREG(10, 2, 1, RO)
ABIT(20, 4, 0, ReadOnly)
```

## Access rules

Holding Registers and Input Registers use `MbRegAccessRule`:

```c
static MB_TABLE_PRE MbRegAccessRule g_holding_access[] MB_TABLE_POST = {
    AREG(10, 2, 1, 2),
};
```

`AREG(first_addr, reg_count, read_level, write_level)` specifies the start address, register count and
minimum read and write levels. Input Registers ignore the write level.

Use `MbBitAccessRule` for Coils and Discrete Inputs:

```c
static MB_TABLE_PRE MbBitAccessRule g_coil_access[] MB_TABLE_POST = {
    ABIT(0, 8, 0, 1),
};
```

`ABIT(...)` uses the same fields, with the length expressed in bits. Sort rules by address and keep them
disjoint. The data table must cover each rule in full. To bind a separate access table:

```c
MbTableRefs refs = mbTableRefsInit();

mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
mbTableRefsSetHoldingRegAccess(&refs, g_holding_access);
```

The final `NULL, 0u` pair indicates that there are no value rules. Alternatively, supply all tables to
the category binding function, as shown below.

## Repeating rule entries

For a rule repeated at a fixed stride, use:

```c
MB_RULE_REPEAT(count, rule_macro, addr, width, step, ...)
```

The macro generates `count` ordinary entries. Entry `i` starts at `addr + i * step`. Each entry has
length `width`. The remaining arguments pass directly to the original rule macro. Measure `width` and
`step` in addresses of the selected Modbus address space, independently of byte or structure counts. For
example:

```c
/* Access to ranges 100..101, 104..105, ..., 120..121. */
MB_RULE_REPEAT(6, AREG, 100, 2, 4, 0, 1),

/* Validate six float values at addresses 50, 52, ..., 60. */
MB_RULE_REPEAT(6, VREG_RANGE_F, 50, 2, 2, 0.0f, 100.0f),

/* Three two-bit Coil ranges at addresses 0, 4 and 8. */
MB_RULE_REPEAT(3, ABIT, 0, 2, 4, 0, 1),
MB_RULE_REPEAT(3, VCOIL_MASK, 0, 2, 4, 3u),
```

Put each fragment in the table for its entry type. If one rule already covers a contiguous range, use
one entry. For example, `AREG(38, 6, 0, 1)` covers six consecutive registers with the same access
conditions. Repetition shortens the source. It does not reduce descriptor storage.

| Table | Entry macro | Repetition method |
| --- | --- | --- |
| Access | `AREG`, `ABIT` | `MB_RULE_REPEAT` |
| Register validation | `VREG`, all `VREG_RANGE_*` variants, `VREG_LIST_REF*`, `VREG_MASK*`, `VREG_USER` | `MB_RULE_REPEAT` |
| Coil validation | `VCOIL`, `VCOIL_USER`, `VCOIL_MASK` | `MB_RULE_REPEAT` |
| After a write | `MB_REG_POST_WRITE`, `MB_COIL_POST_WRITE` | `MB_RULE_REPEAT` |
| Broadcast permissions | `MB_BROADCAST_REG`, `MB_BROADCAST_COIL` | `MB_RANGE_REPEAT` |
| Callbacks with different contexts and other entries | Application macro with `index` as its first argument | `MB_TABLE_REPEAT` |

For macros that take only a range start and length, use the form without extra arguments:

```c
MB_RANGE_REPEAT(count, rule_macro, addr, width, step)

/* Allow addresses 100, 102 and 104. Exclude the gaps. */
MB_RANGE_REPEAT(3, MB_BROADCAST_REG, 100, 1, 2),
MB_RANGE_REPEAT(3, MB_BROADCAST_COIL, 0, 1, 2),
```

Post-write rules use the same repetition pattern:

```c
MB_RULE_REPEAT(6, MB_REG_POST_WRITE, 100, 2, 4, MB_POST_MASK(0)),
MB_RULE_REPEAT(3, MB_COIL_POST_WRITE, 0, 2, 4, MB_POST_MASK(1)),
```

Repeating a mask does not allocate new callback table slots. If several rules in one request select the
same handler, the core calls it once. For different contexts or masks, use indexed repetition:

```c
#define DEVICE_HANDLER(index, states) \
    MB_POST_HANDLER(save_device, &(states)[index])
static MB_TABLE_PRE MbPostWriteHandlerItem handlers[] MB_TABLE_POST = {
    MB_TABLE_REPEAT(6, DEVICE_HANDLER, deviceStates),
};
#undef DEVICE_HANDLER

#define DEVICE_POST(index, base) \
    MB_REG_POST_WRITE((base) + 2u * (index), 2, MB_POST_MASK(index))
static MB_TABLE_PRE MbRegPostWriteRule post_rules[] MB_TABLE_POST = {
    MB_TABLE_REPEAT(6, DEVICE_POST, 100),
};
#undef DEVICE_POST
```

Here `save_device` has signature `MbPostWriteHandler` and `deviceStates` is an array of at least six
application contexts. `MB_TABLE_REPEAT(count, row, ...)` invokes `row(index, ...)` for indices `0`
through `count - 1`. Pass at least one additional argument. If none is needed, pass `0u`. An expansion
can contain a direct pointer or several ordinary descriptors.

All three forms have these requirements:

- `count` must be an unsuffixed integer from `1` through `256` or a macro expanding to such an integer.
  Expressions, `sizeof`, parentheses and enumeration constants are invalid here.
- Follow the call with a comma as for one ordinary entry. Repetition calls cannot be nested, including
  `*_FIELD_A` inside `MB_TABLE_REPEAT`.
- For `MB_RULE_REPEAT` and `MB_RANGE_REPEAT`, the `addr`, `width` and `step` parameters must be integer
  constant expressions. The compiler checks the ranges before narrowing to `uint16_t`. `addr` must lie
  between `0` and `65535`. `width` and `step` must lie between `1` and `65535`. Each final address must
  be at most `65535`.
- `MB_TABLE_REPEAT` only repeats the application macro. Check its array bounds, address arithmetic and
  entry contents. In particular, each `MB_POST_MASK` index must refer to an existing handler and fit
  `MB_POST_HANDLERS_MAX`. A repetition limit of `256` does not increase the handler count.
- The ordinary map checks still apply to order, overlap, data coverage and entry counts. Repetition
  neither sorts nor corrects the generated entries. Value validation ranges can overlap. Access and
  post-write rule ranges must remain disjoint within their respective tables.
- Enable the features required by the rules, for example `MB_FEATURE_POST_WRITE_HOOKS` and
  `MB_FEATURE_BROADCAST_RANGES`. The application must provide data consistency and synchronization.

## Behavior on denial

By default, the core returns a Modbus exception if the level is insufficient.
`MB_ACCESS_DENY_READ_EXC_CODE` and `MB_ACCESS_DENY_WRITE_EXC_CODE` select the exception codes. With
`MB_ACCESS_DENY_READ_CONST_WORD`, a denied read returns the configured word. With
`MB_ACCESS_DENY_WRITE_IGNORE`, the core skips a denied write range without changing it. In this mode, a
normal reply does not confirm that every requested address was written. Document this behavior in the
device’s protocol map.

Some examples assign an access level when a code is written to a register. This demonstrates API. The
device application must supply its own authentication. The application defines how to grant and revoke
access.

## Access timeouts

With `MB_FEATURE_ACCESS_TIMEOUT`, set the duration for each level:

```c
mbSetReadAccessTimeoutForLevel(&g_mb, 1, 100);
mbSetWriteAccessTimeoutForLevel(&g_mb, 1, 100);
```

A value of `100` means 100 calls to `mbAccessTimeoutTick(...)`. It corresponds to 100 milliseconds only
when the tick period is one millisecond. The application sets the tick period.
`MB_ACCESS_TIMEOUT_INFINITE` equals `0u` and means that the level does not expire.

The active read and write timers are independent. A level change loads its timer from the duration
table. With a smaller `MB_ACCESS_LEVEL_TIMEOUT_COUNTERS`, higher levels can use the last available table
slot.

By default, expiry resets the affected level to `0`. `MB_ACCESS_TIMEOUT_EXPIRE_STEP_DOWN` lowers the
level by one step, `3 → 2 → 1 → 0`. The previous level is not restored.
`MB_ACCESS_TIMEOUT_AUTO_REFRESH_ON_READ` and `MB_ACCESS_TIMEOUT_AUTO_REFRESH_ON_WRITE` refresh the
corresponding timer after a successful request. Serialize timer calls with frame processing.

## Holding Register validation

Define rules in a `MbRegValidationRule` table:

```c
static MB_TABLE_PRE MbRegValidationRule g_holding_checks[] MB_TABLE_POST = {
    VREG_RANGE_U(0, 1, 0u, 3000u),
    VREG_MASK(1, 1, 0x000Fu),
};
```

| Macro | Check |
| --- | --- |
| `VREG_RANGE_U(...)` | Unsigned value range. |
| `VREG_RANGE_S(...)` | Signed value range. |
| `VREG_RANGE_F(...)` | `float` value range. A value of NaN is rejected with the rule’s exception code. NaN in either bound makes the descriptor invalid. A write returns exception 04. |
| `VREG_MASK(...)` | No bits outside the permitted mask are set. |
| `VREG_LIST_REF(...)` | Value belongs to the list. |
| `VREG_USER(...)` | Application callback with `MbRegValidationContext`. |

The `_CC`, `_CO`, `_OC` and `_OO` range forms select inclusive (`C`) or exclusive (`O`) lower and upper
bounds. The short forms use `_CC`. For example, `VREG_RANGE_U_CO(...)` includes the minimum and excludes
the maximum.

To bind data, access and validation tables:

```c
mbTableRefsSetHoldingRegs(&refs,
                               MB_TABLE_ARRAY(g_holdings),
                               MB_TABLE_ARRAY(g_holding_access),
                               MB_TABLE_ARRAY(g_holding_checks));
```

Sort value rules by nondecreasing `first_addr`. Value rules can overlap. The core runs matching rules in
table order until the first failure. For an array, it checks the affected element. An absent rule adds
no check.

## Coil validation

A simple callback receives the address, context and new `0/1` value:

```c
static int check_relay(uint16_t addr, void* ctx, uint8_t value)
{
    AppState* app = (AppState*)ctx;

    if (!app) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }

    if (addr == 0 && value != 0 && !app->relay_allowed) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }

    return 0;
}

static MB_TABLE_PRE MbCoilValidationRule g_coil_checks[] MB_TABLE_POST = {
    VCOIL(0, 1, check_relay),
};
```

`VCOIL_USER(...)` passes `MbCoilValidationContext` with fields `descriptor_addr`, `item_addr`, `offset`,
`type`, `bit_count`, `value` and `user_ctx`. `VCOIL_MASK(...)` permits set bits only at the specified
positions. Zero is always valid. Mask rules support widths up to 64 bits.

Sort these rules by `first_addr` as well. Overlaps apply multiple checks. Binding:

```c
mbTableRefsSetCoils(&refs,
                        MB_TABLE_ARRAY(g_coils),
                        MB_TABLE_ARRAY(g_coil_access),
                        MB_TABLE_ARRAY(g_coil_checks));
```

## Validation order and error codes

The core checks the frame and function, then the shared write guard, pre-request hook and port service
state. It checks structural constraints, addresses and permissions before applying values. The write
policy determines when value checks run. In `PREVALIDATE`, validation runs without side effects before
application. A later failure during application does not undo earlier actions.

Use `MB_SETTER_SHOULD_VALIDATE(...)` for validation and `MB_SETTER_SHOULD_APPLY(...)` for state changes.
In `DIRECT` and `BUFFERED`, both parts run in one callback invocation. For the full template, see
[types and callbacks](04-data-types-and-callbacks.md).

Zero indicates success. `MB_SETTER_EXC_ILLEGAL_DATA_VALUE` selects `0x03`.
`MB_SETTER_EXC_SLAVE_DEVICE_FAILURE` selects `0x04`. Other nonzero errors map according to
`MB_SETTER_VALIDATION_ERROR_CODE`.

## Service state and disabled checks

`MB_FEATURE_SERVICE_STATE` can temporarily block requests on a port before data access.
`MB_SERVICE_STATE_BUSY` returns `0x06`. `MB_SERVICE_STATE_ACKNOWLEDGE` returns `0x05`. An RTU broadcast
request changes no data and receives no reply. This mechanism neither assigns an access level nor
replaces the shared `MbWriteGuard`.

`MB_DISABLE_VALUE_VALIDATION` omits value checks. Individual `MB_DISABLE_REG_VALIDATION_*` /
`MB_DISABLE_COIL_VALIDATION_*` settings omit specific rule types. Remove disabled rule types from the
active map. `MB_DISABLE_TABLE_VALIDATION` disables validation of the map itself. For supported
combinations and limits, see [configuration](06-configuration.md).

See also [post-write handlers](08-post-write-handlers.md) and
[access control example](../../examples/03_access_control/README.en.md).

## Request boundaries and concurrent access

Splitting a write across several FC16 requests does not make them a single transaction. `PREVALIDATE`
makes two passes within one request. It does not implement separate Prepare/Commit commands. See
[integration details](technical/integration-boundaries.md) for the FreeRTOS mutex conditions, deferred
action mask and map builder.

## Check order for one value

Several value rules can apply, for example a general range and a narrower restriction. Preserve rule
order, including for entries with the same start address. The core stops at the first rejection. For a
partial write to a multi-register value, account for the entire affected scalar. The
[write policy](write-policies.md) determines the state of other fields after failure.
