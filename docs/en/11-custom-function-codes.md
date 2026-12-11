# Custom function codes

[Русский](../ru/11-custom-function-codes.md)

`MB_FEATURE_CUSTOM_FUNCTIONS` lets the application add functions outside the core’s built-in set. The
core checks the frame, formats the reply and sends it. The application validates function data,
permissions and resources and performs the operation.

Define the custom function table in C or C++. For a template, see the
[handlers](../../examples/09_custom_function_codes/template/custom_functions.c) and
[header](../../examples/09_custom_function_codes/template/custom_functions.h).

## Setup

Define this empty macro in the common header used by all translation units:

```c
#define MB_FEATURE_CUSTOM_FUNCTIONS
```

Add `custom_functions.c` to the build and include `custom_functions.h`. After `mbInit(...)` succeeds,
call `exampleCustomFunctionsBind(...)`. If binding fails, stop initializing the port. Each binding
belongs to one `MbBase`. Bind the table separately for each port that uses it.

Example table:

```c
static MB_TABLE_PRE MbCustomFunctionItem custom_functions[] MB_TABLE_POST = {
    MB_CUSTOM_FUNCTION(MB_FC_READ_FILE_RECORD,
                       8u,
                       8u,
                       read_file_record,
                       NULL),
    MB_CUSTOM_FUNCTION(65u, 2u, 2u, vendor_command, NULL),
};
```

Supply the function code, minimum and maximum data lengths after the function code, handler and handler
context. Sort the table by strictly increasing FC. There is no end-of-table sentinel.
`MB_TABLE_ARRAY(...)` passes the pointer and count. The core searches the table directly using binary
search.

## Simple FC65 example

This function accepts one 16-bit value and echoes it unchanged:

```c
static uint8_t vendor_command(MbCustomFunctionContext* request, void* ctx)
{
    uint16_t command;

    (void)ctx;
    if (mbCustomRequestReadU16(request, 0u, &command) != 0 ||
        mbCustomResponseBegin(request) != 0 ||
        mbCustomResponseWriteU16(request, command) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    return MB_STATUS_OK;
}
```

The RTU request without CRC is `01 41 12 34`. The reply without CRC is identical. A complete wire frame
requires the CRC. The core supplies the device address, function code, CRC and MBAP. The handler writes
only function data.

## Limits of the FC20 example

The FC20 Read File Record template implements one nested subrequest. It supports only that subset of
FC20. It accepts exactly eight data bytes:

| Protocol field | Size | Condition |
| --- | ---: | --- |
| Byte Count | 1 byte | `07` |
| Reference Type | 1 byte | `06` |
| File Number | 2 bytes | File number. |
| Record Number | 2 bytes | Record number. |
| Record Length | 2 bytes | Length in 16-bit words. |

The handler saves the fields in local variables before starting the reply. It reads data words through
an application callback:

```c
uint8_t exampleReadFileWord(uint16_t file_number,
                            uint16_t record_number,
                            uint16_t word_offset,
                            uint16_t* value);
```

The template reads a demonstration array. For a device, implement the callback against the required
storage. Return `MB_STATUS_OK` on success, `MB_STATUS_ILLEGAL_DATA_ADDRESS` for a missing record, or
another valid exception code for the corresponding failure.

To support several subrequests, define a maximum group count and allocate descriptor storage in advance.
Finish reading the request before starting the reply. The core does not allocate this storage.

## Reading the request and building the reply

Before `mbCustomResponseBegin(...)`, the following are available:

```c
mbCustomRequestLength(request);
mbCustomRequestReadU8(request, offset, &value8);
mbCustomRequestReadU16(request, offset, &value16);
mbCustomRequestReadSpan(request, offset, data, length);
```

This call closes access to request data. Afterward, only append reply data:

```c
mbCustomResponseWriteU8(request, value8);
mbCustomResponseWriteU16(request, value16);
mbCustomResponseWriteSpan(request, data, length);
```

This order permits shared request and reply storage with `MB_SHARED_FRAME_BUFFER`. Combining it with
`MB_CLEAR_INPUT_AFTER_PROCESS` or `MB_CLEAR_OUTPUT_AFTER_SEND` causes a compile-time error. Without
explicit permission, identical buffers produce `MB_PROCESS_INVALID_ARGUMENT`. Partial overlap is always
invalid. An external frame read callback requires a separate stable source.

Reading after reply construction starts or exceeding reply capacity produces
`MB_STATUS_SLAVE_DEVICE_FAILURE` even if the handler ignores the access function’s result. Return errors
immediately to prevent further application actions. After FC, the reply can contain at most 252 data
bytes. A complete PDU is limited to 253 bytes, an RTU frame to 256 and an TCP frame to 260. A larger
output buffer does not increase these limits. The limit applies to all reply writes combined. The core
checks capacity before copying each chunk.

## Data-change flag

For a function that modifies data, set `MB_CUSTOM_FUNCTION_WRITES_DATA`:

```c
{65u, 2u, 2u, MB_CUSTOM_FUNCTION_WRITES_DATA, app_write_command, &app_state}
```

With `MB_FEATURE_WRITE_GUARD` enabled, this request acquires the shared write guard just like
FC5/6/15/16. If the guard is held, a unicast request receives `0x06`. An RTU broadcast request is
rejected without a reply. A function without the flag does not request the guard. The application
developer must classify each function.

The flag does not automatically apply table access rules, write policies or range-based post-write
handlers to a custom function. The application implements the required behavior in its handler.

## Broadcast function

By default, a custom function does not execute at RTU address `0`. Grant permission with
`MB_CUSTOM_FUNCTION_ALLOW_BROADCAST` or this macro:

```c
MB_CUSTOM_FUNCTION_BROADCAST(65u, 2u, 2u, vendor_command, NULL)
```

Broadcast permission and write classification are independent. For a function that modifies data,
combine the flags with `|` in `MbCustomFunctionItem.flags`. A broadcast handler sends no reply,
including on failure.

## Codes and results

Binding accepts FC `1..127` except built-in FC1–6/15/16, even when their address spaces are disabled.
`MB_FC_IS_REQUEST(fc)` and `MB_FC_REQUEST_MIN/MAX` define this technical range.

`65..72` and `100..110` are the designated user-function ranges. `MB_FC_IS_USER_DEFINED(fc)` recognizes
them. Use the same API to implement another standard function, following its specified semantics. A
number that can be registered is not necessarily available for private use.

The handler returns `MB_STATUS_OK` or a valid `MB_STATUS_*`. The core replaces an unknown result with
`MB_STATUS_SLAVE_DEVICE_FAILURE`. Returning success without explicitly starting the reply produces an
empty reply payload. A unicast reply is still sent.

The core still checks RTU CRC / TCP MBAP and the RTU address and copies the TCP Unit Identifier. Request
hooks, service state, write admission, exception formatting, logging, counters and `MbProcessResult`
still apply. For full requirements, see [integration model](02-integration-model.md).
