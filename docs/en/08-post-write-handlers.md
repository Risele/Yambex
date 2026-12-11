# Post-write handlers

[Русский](../ru/08-post-write-handlers.md)

A setter validates and changes one value. A post-write handler acts on the outcome of a range write. It
can set a flag, update derived data or help compensate for application side effects. It receives
`bool success`. The Modbus reply has already been prepared.

## Enabling handlers and defining the handler table

Enable `MB_FEATURE_POST_WRITE_HOOKS` in the common configuration. `MB_POST_HANDLERS_MAX` sets the number
of table slots from `1` through `64`. The default is `8`. The mask automatically uses an appropriate
type from `uint8_t`, `uint16_t`, `uint32_t` and `uint64_t`.

Declare the callbacks and their table. In this fragment, the application defines `AppState` and `g_app`.
A self-contained example for one flag appears below.

```c
static void save_settings(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    if (success) {
        app->save_settings_request = 1u;
    }
}

static void refresh_outputs(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    if (success) {
        app->refresh_outputs_request = 1u;
    }
}

static void notify_application(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    app->modbus_write_seen = 1u;
    app->last_modbus_write_ok = success;
}

#define POST_SAVE_SETTINGS MB_POST_MASK(0u)
#define POST_REFRESH_OUTPUTS MB_POST_MASK(1u)
#define POST_NOTIFY_APP MB_POST_MASK(2u)

static MB_TABLE_PRE MbPostWriteHandlerItem g_post_handlers[] MB_TABLE_POST = {
    MB_POST_HANDLER(save_settings, &g_app),
    MB_POST_HANDLER(refresh_outputs, &g_app),
    MB_POST_HANDLER(notify_application, &g_app),
};
```

`MB_POST_MASK(index)` selects a table slot. It is independent of the Modbus address. Several ranges can
use one handler.

Use `MB_RULE_REPEAT` for repeated ranges and `MB_TABLE_REPEAT` for callbacks with different contexts.
For examples, see [repeating rule entries](05-access-and-validation.md#repeating-rule-entries). These
macros preserve the `MB_POST_HANDLERS_MAX` slot limit and execution order. If several rules specify the
same handler, it runs once.

## Range rules

For Holding Registers:

```c
static MB_TABLE_PRE MbRegPostWriteRule g_holding_post[] MB_TABLE_POST = {
    MB_REG_POST_WRITE(100u, 2u, POST_SAVE_SETTINGS | POST_NOTIFY_APP),
    MB_REG_POST_WRITE(120u, 4u, POST_REFRESH_OUTPUTS | POST_NOTIFY_APP),
};
```

For Coils:

```c
static MB_TABLE_PRE MbCoilPostWriteRule g_coil_post[] MB_TABLE_POST = {
    MB_COIL_POST_WRITE(20u, 8u, POST_REFRESH_OUTPUTS | POST_NOTIFY_APP),
};
```

Each rule stores a mask. Combine several `MB_POST_MASK(...)` flags in one mask with `|`. Within an
address space, sort rule ranges by address and keep them disjoint. The data table must cover each range
in full.

Binding:

```c
MbTableRefs refs = mbTableRefsInit();

mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
mbTableRefsSetPostWriteHandlers(&refs, g_post_handlers);
mbTableRefsSetHoldingRegPostWrites(&refs, g_holding_post);

if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
    app_report_modbus_map_error();
}
```


```c
mbTableRefsSetCoilPostWrites(&refs, g_coil_post);
```

These helper macros take actual arrays. For a pointer, call the corresponding function with the `Count`
suffix and pass the exact entry count. Use explicit pointer/count pairs when binding data categories.
See [binding tables](technical/table-ref-macros.md).

## When a handler runs

The core clears the accumulated mask at the start of processing. As it applies the write, it adds the
handlers for the affected ranges. After preparing the reply and attempting to send it, the core calls
each selected handler once, in ascending index order. A broadcast write has no send attempt.

| Situation | Result |
| --- | --- |
| The write reached execution and succeeded | Selected handlers receive `true`. |
| A setter rejected a value during execution | Selected handlers receive `false`. |
| `PREVALIDATE` failed during preliminary validation | Application of the write never started. No post-write handlers run. |
| Frame, address, function or structural validation failed before execution | No handlers run. |
| A permissive policy skipped a range | The skipped range adds no handler. |
| Several affected rules specify the same handler | One call. |
| The transport failed after a successful write | The handlers still run with the write result `true`. |

`success` does not confirm delivery of the reply. A send error does not undo changes to data. With
`BUFFERED`, a handler receiving `false` can compensate for application side effects. The application
must determine which effects can be reversed. The validation phase of `PREVALIDATE` must have no side
effects. If validation fails, there is no later compensation callback.

## Deferred storage

The application can acknowledge a write to its working state, set a flag and write to flash later.
Minimal state and rule:

```c
typedef struct {
    uint16_t temperature_limit;
    uint8_t save_settings_request;
} AppState;

static AppState g_app;

static void request_settings_save(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    if (app && success) {
        app->save_settings_request = 1u;
    }
}

#define POST_SAVE_SETTINGS MB_POST_MASK(0u)

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(100, 1, MB_TYPE_UINT16, &g_app.temperature_limit),
};

static MB_TABLE_PRE MbPostWriteHandlerItem g_post_handlers[] MB_TABLE_POST = {
    MB_POST_HANDLER(request_settings_save, &g_app),
};

static MB_TABLE_PRE MbRegPostWriteRule g_holding_post[] MB_TABLE_POST = {
    MB_REG_POST_WRITE(100, 1, POST_SAVE_SETTINGS),
};
```

The main loop checks `save_settings_request` and saves the settings. Coordinate updates to the flag, the
copy being saved and any changes that occur while saving. A plain flag alone cannot ensure consistency
under concurrent access. Select a persistence scheme appropriate to the device.

When `MbWriteGuard` is configured, the guard stays held throughout the handlers and is released at the
end of the request. A deferred operation after return has no automatic protection. If it must block new
writes, include its state in the shared write guard mechanism.

## Comparison with the post-request hook

The `MbPostRequestHook` installed with `mbSetPostRequestHook(...)` applies to the request, including
reads and pre-request rejections. It requires `MB_FEATURE_REQUEST_HOOKS` and is independent of the
post-write tables. It does not run on `MbWriteGuard` rejection, a damaged frame, a different RTU address
or an unsupported function.

If the pre-request hook acquires a resource, the post-request hook releases it only if this request
actually acquired it. Keep separate adapter state for each port.

## Checking the map

With validation enabled, `mbBuildMap(...)` rejects empty or out-of-range intervals, unsorted or
overlapping rules and unmapped addresses. It also rejects zero masks, missing handler slots and `NULL`
in place of a function. Check the build result before accepting requests.

See also [frame processing](technical/protocol-pipeline.md) and
[two-interface integration](02-integration-model.md).

## Request boundaries and concurrent access

Splitting a write across several FC16 requests does not make them a single transaction. `PREVALIDATE`
makes two passes within one request. It does not implement separate Prepare/Commit commands. See
[integration details](technical/integration-boundaries.md) for the FreeRTOS mutex conditions, deferred
action mask and map builder.

To determine which data the handler sees on `success=false`, identify the
[write policy](write-policies.md) setting and the phase that failed. Use `MbProcessResult.send_status`
to check what happened to the reply.

[Post-write handler diagram](../UML_DIAGRAMS.en.md#after-a-write).
