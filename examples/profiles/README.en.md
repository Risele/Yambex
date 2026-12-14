# Configuration profile examples

[Русский](README.md)

Use these headers as starting points. Check each profile against the device map and integration
requirements.

| File | Purpose |
| --- | --- |
| `nano_min.h` | RTU, Holding Registers and register callbacks, with reduced diagnostics, access features and bit support. |
| `stm32_balanced.h` | RTU, counters, access control, callbacks and reads from an external buffer. |
| `diagnostic_full.h` | Detailed logging, per-function counters and additional diagnostics. |

Check the header for the exact feature set. Choose one profile for the entire C and C++ build:

```text
-Iexamples/profiles -DYAMBEX_PROJECT_CONFIG_HEADER=nano_min.h
```

The header first includes `<yambex_config.h>`, then overrides settings with `#undef` / `#define`.
Rebuild all modules after a change. The application supplies text log formatting. Enabling
`MB_LOG_ENABLE` requires an implementation of `MB_LogRecord(...)`.

Choose `MB_FEATURE_WRITE_GUARD` and `MB_SHARED_FRAME_BUFFER` to suit the device design. Shared-buffer
mode is incompatible at compile time with `MB_CLEAR_INPUT_AFTER_PROCESS` and
`MB_CLEAR_OUTPUT_AFTER_SEND`. The write guard needs an object binding and atomic acquisition callbacks
as well as the feature macro.

[Configuration](../../docs/en/06-configuration.md),
[device memory accounting](../../docs/en/technical/memory-and-flash.md).

The [Cortex-M4 measurements](../../docs/en/technical/measurements.md) use separate macro sets. Rebuild with these three headers before assigning sizes to them.
