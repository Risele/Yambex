#pragma once

#include <stdint.h>
#include "mb_log_format.h"

/* Define YAMBEX_MCU_LOG_IMPLEMENTATION in exactly one translation unit before
 * including this header. Other translation units may include the header
 * without the macro. */
#if defined(YAMBEX_MCU_LOG_IMPLEMENTATION)

#if MB_LOG_COMPILE_ACTIVE
/* Platform hook */
extern void UART_WriteBytes(const uint8_t* data, uint16_t len);

static void putc_uart(char c) { UART_WriteBytes((const uint8_t*)&c, 1); }

static void uart_log_write_char(void* ctx, char c)
{
    (void)ctx;
    putc_uart(c);
}

void MB_LogRecord(const MbLogRecord* rec)
{
    if (!rec) {
        return;
    }
    mbLogFormatRecord(rec, uart_log_write_char, NULL);
}
#endif

#endif /* YAMBEX_MCU_LOG_IMPLEMENTATION */
