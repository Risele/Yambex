# 09. Custom functions

[Русский](README.md)

This example defines a `MbCustomFunctionItem` table, reads request data and writes reply data. The
`template/custom_functions.c/.h` template implements FC65 as an echo and a limited FC20 with one
subrequest. It supports only that subset of FC20.

Enable `MB_FEATURE_CUSTOM_FUNCTIONS` throughout the build, add the implementation and bind the table
after `mbInit(...)` succeeds. For the procedure and code, see
[custom functions](../../docs/en/11-custom-function-codes.md).

Read all request data before `mbCustomResponseBegin(...)`. Starting the reply closes request access. A
shared buffer requires `MB_SHARED_FRAME_BUFFER`, which is incompatible at compile time with
`MB_CLEAR_INPUT_AFTER_PROCESS` and `MB_CLEAR_OUTPUT_AFTER_SEND`. Partial overlap is always invalid.

Mark a function that changes data with `MB_CUSTOM_FUNCTION_WRITES_DATA`. With `MB_FEATURE_WRITE_GUARD`,
it uses shared write admission. A competing write on the second interface receives `0x06` when the guard
is held. Set `MB_CUSTOM_FUNCTION_ALLOW_BROADCAST` permission separately. The application implements the
custom function’s permissions and semantics.
