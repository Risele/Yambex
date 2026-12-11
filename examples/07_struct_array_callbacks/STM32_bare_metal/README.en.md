# Bare-metal STM32 template

[Русский](README.md)

[structure_array_callbacks_stm32.c](structure_array_callbacks_stm32.c) shows how to bind the map to the
core and where to submit a complete RTU frame. Supply the driver for your board. Implement the platform
functions in the application. The C file gives their exact signatures.

The application configures clocks, GPIO, UART, interrupts, DMA and RS-485 direction control. Coordinate
ownership of the receive buffer between the byte receiver and the main handler. Check the example gap
time and buffer sizes against your baud rate and supported requests.

If the send callback starts DMA, retain the buffer until transmission completes. Alternatively, copy the
reply into the transport queue. Keep diagnostic output off the Modbus channel so that log bytes cannot
enter a reply.

For multiple interfaces, use separate `MbBase` instances and a shared write guard where required. See
[integration](../../../docs/en/02-integration-model.md). For the purpose and map of this example, see
the [parent chapter](../README.en.md).
