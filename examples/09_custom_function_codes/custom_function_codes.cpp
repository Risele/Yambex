#include "yambex.h"

struct DeviceCommands {
    uint16_t accepted;
};

static uint8_t accept_command(MbCustomFunctionContext* request, void* ctx)
{
    DeviceCommands* commands = static_cast<DeviceCommands*>(ctx);
    uint16_t command;

    if (commands == nullptr ||
        mbCustomRequestReadU16(request, 0u, &command) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    commands->accepted = command;
    if (mbCustomResponseBegin(request) != 0 ||
        mbCustomResponseWriteU16(request, command) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    return MB_STATUS_OK;
}

static DeviceCommands device_commands = {};
static MB_TABLE_PRE MbCustomFunctionItem custom_functions[] MB_TABLE_POST = {
    MB_CUSTOM_FUNCTION(65u, 2u, 2u, accept_command, &device_commands),
};

int example_bind_custom_functions(MbBase& mb)
{
    return mbBindCustomFunctions(&mb, MB_TABLE_ARRAY(custom_functions));
}
