# Direct access, getters, setters and contexts

[Русский](CONTEXT_GUIDE_RU.md)

A context is an application pointer that the library passes to a callback. It lets one function serve
several devices or ports without global variables. The application owns the object and controls its
lifetime. The core retains only the pointer.

## Pointers and their roles

| Pointer | Purpose |
| --- | --- |
| `value_ptr` in the descriptor | Direct storage for one value or array. |
| `MbBase.user_ctx` | Context for getters, setters and value checks. |
| `send_ctx` | Context for the `MbSendFn` send callback. |
| Request hook context | Supplied when installing the hook. It can differ from `user_ctx`. |
| `MbPostWriteHandlerItem.ctx` | Context for one post-write handler. |
| `MbCustomFunctionItem.ctx` | Context for a custom function code. |
| `MbWriteGuard.ctx` | Shared object for the write guard. |

`MbSearchContext` is used for lookup. Supply the application context separately. `MbBase*` describes the
port. Do not cast it to an unrelated application structure. If the function expects `AppState*`, pass an
object of that type.

## Example

```c
typedef struct {
    uint16_t limit;
} AppState;

static int read_limit(uint16_t base_addr, uint16_t offset, MbValue* out,
                      uint16_t words, void* ctx)
{
    const AppState* app = (const AppState*)ctx;
    (void)base_addr;
    (void)offset;
    if (!app || !out || words != 1u) {
        return -1;
    }
    out->u16 = app->limit;
    return 0;
}
```

Pass the address of `AppState` as the last argument to `mbInit(...)`. Keep the object valid throughout
processing. If the callback deliberately uses global state and ignores `ctx`, you can pass `NULL`. If
the callback dereferences the context, it must first check for `NULL` or require a valid pointer.

## Sharing one map across ports

A direct `value_ptr` in a shared map points to the same storage for every port. Passing a different
`user_ctx` does not redirect that pointer. For per-port state, use callbacks that read their context or
separate maps with separate pointers.

The application must synchronize access when two interfaces share a context. Share `MbWriteGuard` as an
immutable binding to the common write guard. Give each port its own adapter object if it contains `held`
or `active`. These fields track one request.

For shared data, use direct pointers to named fields and a common mutex that all producer tasks and
Modbus handlers use. The context can point to existing data. The Slave interface does not require a
separate copy. See [direct access](en/02-integration-model.md#direct-data-access-under-a-mutex).

`BUFFERED` does not copy `user_ctx` or redirect callbacks to temporary state. See
[write policies](en/write-policies.md) and [integration](en/02-integration-model.md).

## `MbValue` and callback signatures

`MbValue` is a union with `bytes`, `u8/u16/u32/u64`, `i8/i16/i32/i64`, `f32`, `str` and
application-defined members. The `bytes` array holds `MB_LONGEST_TYPE_BYTES` bytes. Alignment can make
the union larger. Use the member corresponding to the descriptor’s data type.

Getter:

```c
int getter(uint16_t base_addr,
           uint16_t offset,
           MbValue* out,
           uint16_t word_count,
           void* ctx);
```

Setter:

```c
int setter(uint16_t base_addr,
           uint16_t offset,
           const MbValue* in,
           uint16_t word_count,
           uint8_t is_validation_pass,
           void* ctx);
```

`base_addr` is the descriptor’s starting address. `offset` is the current element’s offset from it.
`word_count` is the register count for one value being processed. `ctx` — `MbBase.user_ctx`. The current
address is `base_addr + offset`. For a partial operation, the core can request the full value to
preserve the portion outside the request.

Zero indicates success. A nonzero result indicates an error. For a write, you can explicitly select
`MB_SETTER_EXC_ILLEGAL_DATA_VALUE` (`0x03`) or `MB_SETTER_EXC_SLAVE_DEVICE_FAILURE` (`0x04`). See the
[configuration reference](en/06-configuration.md) for the settings that map other errors.

Example of a read from an application context:

```c
static int read_limit(uint16_t base_addr,
                      uint16_t offset,
                      MbValue* out,
                      uint16_t word_count,
                      void* ctx)
{
    AppState* app = (AppState*)ctx;

    (void)base_addr;
    (void)offset;

    if (!app || !out || word_count != 1) {
        return MB_GETTER_ERROR;
    }

    out->u16 = app->limit;
    return MB_GETTER_OK;
}
```

## Mixed access

Read through a pointer and write through a setter:

```c
static uint16_t g_limit;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0, 1, MB_TYPE_UINT16, &g_limit, NULL, write_limit),
};
```

Read through a getter and write through a pointer:

```c
static uint16_t g_cached_value;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0, 1, MB_TYPE_UINT16, &g_cached_value, read_from_sensor, NULL),
};
```

When supplied, a callback takes precedence in its direction. If a direction has neither a callback nor a
pointer, that operation is unavailable. A writable pointer must refer to writable storage.
