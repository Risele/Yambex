# Build and binary compatibility

[Русский](../../ru/technical/abi-model.md)

Yambex is distributed as source code. The application binary interface (ABI) depends on the compiler,
target, configuration and application-defined types. Do not link object files built with different
configurations into one program.

## Common settings

All core and application translation units must use the same:

- target and type representation settings
- `YAMBEX_PROJECT_CONFIG_HEADER`;
- `YAMBEX_USER_TYPES_HEADER`;
- feature switches and numeric limits.

Rebuild dependent modules when these inputs change. Perform a full rebuild if the build system does not
track headers and settings. No manual `YAMBEX_PROJECT_CONFIG_ID` or `YAMBEX_ABI_VERSION` is used.
Changing a map entry does not require a separate identifier.

## How configuration affects sizes

Structures omit members for disabled features. For example, a descriptor without application callbacks
has no callback pointers, and `MbBase` in `DIRECT` mode has no `BUFFERED` buffer. Keeping all fields at
a fixed size would waste memory in minimal configurations.

Do not assume fixed `sizeof(MbBase)`, `sizeof(MbValue)` or table sizes. Check them in the target build.
The size of `MbValue` can exceed the capacity of its `bytes` array because of alignment.

## Practical checks

For Arduino, pass header paths and settings to the whole C and C++ build. A definition in the sketch
alone does not affect library modules. Treat a `lto-type-mismatch` diagnostic as a type mismatch even if
the command exits with zero.

With `MB_MAP_USE_CONSTEXPR`, the C++11 `MB_DEFINE_MAP` declaration prepares the static map at compile
time. Binding through `MB_BIND_MAP` needs no runtime builder. For this map, the `MB_STATIC_MAP_ONLY`
profile can omit the runtime builder. In C99, with `MB_TABLE_IN_RAM` or on AVR, an ordinary
`MB_DEFINE_MAP` definition calls `mbBuildMap` at binding. A separately prepared static map must refer to
symbols in the current program. Do not reuse pointer values saved from another build.

See also [static map](static-map-profile.md) and [measurement procedure](memory-and-flash.md).
