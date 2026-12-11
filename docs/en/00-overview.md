# How Yambex connects device data to Modbus

[Русский](../ru/00-overview.md)

The Master starts the exchange. The Slave accepts the request and exposes device data through a Modbus
map. Choose Slave if a supervisory controller needs to read your measurements or change settings. Choose
Master if your firmware polls another device. A device can use both roles.

## One FC03 read request

FC stands for Modbus function code. Suppose device 1 stores a temperature in a `uint16_t` field in
tenths of a degree. A field value of 235 represents 23.5 °C.

1. The Master requests one Holding Register at address 0. The device address selects the device. The
   register address selects the data within that device.
2. The Slave adapter passes the complete frame to the core. The core checks the request and finds the
   entry for Holding Registers at address 0 with type `MB_TYPE_UINT16`.
3. The core reads the field bound to that entry. In the FC03 reply, the core writes the byte count `02`
   followed by the value bytes `00 EB`. The application’s send callback receives the complete frame.
4. The Master adapter receives the reply. The core matches it to the request. The application receives
   the value or the reason the operation ended.

Register addresses in requests start at zero. The function code selects the address space. Address 0 in
Coils and address 0 in Holding Registers refer to different data.

## Four Modbus address spaces

| Address space | Data | Function codes |
| --- | --- | --- |
| Holding Registers | 16-bit registers with read and write access | FC03, FC06, FC16 |
| Input Registers | Read-only 16-bit registers | FC04 |
| Coils | Bits with read and write access | FC01, FC05, FC15 |
| Discrete Inputs | Read-only bits | FC02 |

Table addresses range from `0` to `65535`. Device manuals can use register numbers such as `40001`. The
frame carries the register address. The device map specifies how to convert these numbers to addresses.

## What the firmware supplies

For RTU, the firmware controls the serial line, detects the end of each frame and reports when
transmission completes. For TCP, it manages the connection and extracts frames from the byte stream
using the length in the Modbus Application Protocol (MBAP) header. For both roles, the application
provides buffers and coordinates access to shared data. The core processes protocol functions without
dynamic memory allocation.

Start with [First Slave reply](01-quick-start.md) or [First Master request](01-master-quick-start.md).
See the [specification](../SPECIFICATION.en.md) for supported functions and request limits.

[Slave component diagram](../UML_DIAGRAMS.en.md#slave-components).
