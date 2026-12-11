#include "device.h"

/* Ordinary aligned structures; RAM padding does not enter the Modbus map. */
static MB_TABLE(MbHoldingRegItem, holdings) = {
    HREG_FIELD_A(38, MB_TYPE_UINT16, deviceData.sensors, unit, 2),
    HREG_FIELD_A(50, MB_TYPE_FLOAT, deviceData.sensors, threshold, 2),
    HREG(65535, 1, MB_TYPE_UINT16, &deviceData.command),
};
static MB_TABLE(MbRegAccessRule, access) = {
    AREG(38, 2, 0, 0),
    AREG(50, 4, 0, RO),
    AREG(65535, 1, 0, 0),
};
static MB_TABLE(MbRegValidationRule, checks) = {
    VREG_RANGE_U(38, 2, 0, 100),
    VREG_RANGE_U(65535, 1, 0, 10),
};
static MB_TABLE(MbBroadcastRegRule, broadcast) = {
    MB_BROADCAST_REG(65535, 1),
};
static MB_TABLE(MbPostWriteHandlerItem, handlers) = {
    MB_POST_HANDLER(configurationWritten, NULL),
};
static MB_TABLE(MbRegPostWriteRule, actions) = {
    MB_REG_POST_WRITE(65535, 1, MB_POST_MASK(0)),
};

MB_DEFINE_MAP(deviceMap,
    MB_MAP_HOLDING(holdings),
    MB_MAP_HOLDING_ACCESS(access),
    MB_MAP_HOLDING_VALIDATIONS(checks),
    MB_MAP_HOLDING_BROADCAST(broadcast),
    MB_MAP_POST_HANDLERS(handlers),
    MB_MAP_HOLDING_POST_WRITES(actions));
