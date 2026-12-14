#include <stdio.h>
#include "yambex/mb_log.h"

#if defined(MB_LOG_ENABLE)
void MB_LogRecord(const MbLogRecord* rec)
{
    (void)rec;
    /* Stub for test builds; keep silent by default. */
}
#endif
