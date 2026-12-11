# Platforms

[Русский](../ru/07-platforms.md)

The tables and API are the same on all platforms. Build settings, static table placement, drivers and
synchronization depend on the platform. The presence of example source code does not establish that a
specific board has been tested.

## Desktop

Use a computer to check maps, conversions and protocol errors. The examples generate requests and check
replies without a UART. Start with [example 01](../../examples/01_minimal_registers/README.en.md). The
example build commands use `\` for line continuation in Bash, for example under MSYS2 or WSL. PowerShell
uses different syntax.

## Arduino AVR

Include `yambex.h` in the Slave program. The Arduino build compiles library files with the `.c`
extension. Apply configuration options to the entire C/C++ build. A macro defined in one `.ino` has no
effect on a separately compiled core.

By default, `MB_TABLE_PRE` and `MB_TABLE_POST` place Slave table descriptors in flash memory. On AVR, do
not read these descriptors as ordinary RAM. Store writable data in writable memory. Size `MbValue`, the
buffers and the `BUFFERED` window for the device.

The examples use NeoSWSerial. Check the source of each example for pins and baud rate. Install the
transport library before building. When porting, check the available UART features, interrupt handling
and buffer use.

Choose Master descriptor storage independently with `MB_MASTER_TABLE_IN_RAM` and `MB_MASTER_TABLE`. See
the [Master guide](../MASTER_GUIDE_EN.md#separate-configuration-and-descriptor-storage). For both AVR
mechanisms that use `memcpy_P`, place descriptors within the first 64 KiB of flash. A desktop check
cannot verify the actual AVR memory layout.

## Arduino STM32

Select the board support package and UART option. Board settings, pin assignments, programming method
and memory sizes depend on the model. Running a map example does not validate the RS-485 or USB CDC
configuration.

## STM32 without Arduino

The `STM32_bare_metal` files are integration templates. The application configures clocks, GPIO, UART,
DMA, interrupts and RS-485 direction. It detects the end of each RTU frame and submits the frame to the
core. Calculate the gap time and buffer sizes for the selected baud rate and supported requests.

Do not process frames concurrently from an interrupt and the main task using the same `MbBase`.
Coordinate reply transmission by DMA with reuse of the reply buffer. Give each interface its own
`MbBase`. If two interfaces write shared data, use one `MbWriteGuard`.

## Example coverage

| Topics | Desktop | Arduino AVR | Arduino STM32 | STM32 without Arduino |
| --- | --- | --- | --- | --- |
| `01`–`07` | Source available | Source available | Source available | Template available |
| `08` | Source available | No example listed | No example listed | No example listed |

For each platform, select an [example by task](../../examples/README.en.md). On the board, check frame
boundaries, RS-485 direction control and buffer lifetime through DMA completion. For TCP, check handling
of unconsumed stream bytes and connection loss.

[RTU integration](09-rtu-stream-check.md) · [TCP integration](tcp-integration.md)
