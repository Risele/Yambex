#include "yambex.h"

static uint8_t echo_command(MbCustomFunctionContext* request, void* ctx)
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

static MB_TABLE_PRE MbCustomFunctionItem custom_functions[] MB_TABLE_POST = {
    MB_CUSTOM_FUNCTION(65u, 2u, 2u, echo_command, NULL),
};

int8_t example_bind_custom_functions(MbBase* mb)
{
    return mbBindCustomFunctions(mb, MB_TABLE_ARRAY(custom_functions));
}
