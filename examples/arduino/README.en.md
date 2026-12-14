# Additional Arduino examples

[Русский](README.md)

For your first run, use the separate `Arduino_AVR` or `Arduino_STM32` directory in
[example 01](../01_minimal_registers/README.en.md). This directory also contains
[minimal_two_registers_arduino.ino](minimal_two_registers_arduino/minimal_two_registers_arduino.ino) and [minimal_datatypes_arduino.ino](minimal_datatypes_arduino/minimal_datatypes_arduino.ino) with their respective map files.

The minimal version exposes `uint16_t` at `0` and `float` at `1..2`. The full version demonstrates
built-in types, callbacks, strings and assignment of access levels through a register. Supply
authentication separately for the device.

Each `.ino` is a separate sketch. Choose one example and its map files. Arduino compiles the library’s
`.c` files. Include `yambex.h` without including `.c` implementation files.

The AVR examples use NeoSWSerial. Check the selected source for pins, baud rate and the role of the
auxiliary serial port. Pass profile settings to the whole C and C++ build. A macro in `.ino` alone does
not affect the core.

The application configures the board and RS-485 interface and manages buffer ownership. For board
preparation and build settings, see [platforms](../../docs/en/07-platforms.md) and
[configuration](../../docs/en/06-configuration.md).

Compile check [STM32](stm32_compile_smoke/stm32_compile_smoke.ino).
