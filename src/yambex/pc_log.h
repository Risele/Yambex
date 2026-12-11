#pragma once

#include <stdio.h>
#include "mb_log_format.h"

/* Define YAMBEX_PC_LOG_IMPLEMENTATION in exactly one translation unit before
 * including this header. Other translation units may include the header
 * without the macro. */
#if defined(YAMBEX_PC_LOG_IMPLEMENTATION)

#if MB_LOG_COMPILE_ACTIVE
static void pc_log_write_char(void* ctx, char c)
{
    FILE* out = (FILE*)ctx;
    fputc((int)c, out ? out : stdout);
}

void MB_LogRecord(const MbLogRecord* rec)
{
    if (!rec) {
        return;
    }
    mbLogFormatRecord(rec, pc_log_write_char, stdout);
}
#endif

#endif /* YAMBEX_PC_LOG_IMPLEMENTATION */
