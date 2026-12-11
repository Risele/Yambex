#include <stdint.h>

#include "yambex.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

enum {
    REG_SENSOR_CHANNELS = 300u,
    SENSOR_CHANNEL_WORDS = (unsigned)(sizeof(SensorChannel) / sizeof(uint16_t))
};

static SensorChannel g_sensors[] = {
    { 101u, 12.5f, 45.25f, 0x11223344u },
    { 102u, -3.25f, 50.5f, 0x55667788u },
    { 103u, 21.75f, 55.0f, 0x99AABBCCu }
};

static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[128], g_rx[128];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static uint16_t sensor_index_from_offset(uint16_t offset)
{
    return (uint16_t)(offset / (uint16_t)SENSOR_CHANNEL_WORDS);
}

static int read_sensor_channel(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index = sensor_index_from_offset(offset);
    (void)base_addr;
    (void)words;

    if (!sensors || !out || index >= (uint16_t)(sizeof(g_sensors) / sizeof(g_sensors[0]))) {
        return MB_GETTER_ERROR;
    }
    out->sensor_channel = sensors[index];
    return MB_GETTER_OK;
}

static int write_sensor_channel(uint16_t base_addr,
                                uint16_t offset,
                                const MbValue* in,
                                uint16_t words,
                                uint8_t pass,
                                void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index = sensor_index_from_offset(offset);
    SensorChannel next;
    (void)base_addr;
    (void)words;

    if (!sensors || !in || index >= (uint16_t)(sizeof(g_sensors) / sizeof(g_sensors[0]))) {
        return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    }

    next = in->sensor_channel;
    if (MB_SETTER_SHOULD_VALIDATE(pass) &&
        (next.humidity_percent < 0.0f || next.humidity_percent > 100.0f)) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }

    if (MB_SETTER_SHOULD_APPLY(pass)) {
        sensors[index] = next;
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(REG_SENSOR_CHANNELS,
         (uint16_t)((sizeof(g_sensors) / sizeof(g_sensors[0])) * SENSOR_CHANNEL_WORDS),
         MB_TYPE_EXAMPLE_SENSOR_CHANNEL,
         NULL,
         read_sensor_channel,
         write_sensor_channel),
};

static MbSendStatus send_modbus(const uint8_t* data, uint16_t len, void* send_ctx)
{
    (void)send_ctx;
    if (data && len) {
        YambexPlatform_UartWrite(data, len);
    }
    return MB_SEND_OK;
}

int YambexStructArrayCallbacksExample_Init(void)
{
    MbTableRefs refs = mbTableRefsInit();
    if (mbInit(&g_mb, 1u, g_tx, sizeof(g_tx), send_modbus, NULL, g_sensors) != 0) {
        return -1;
    }
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    return mbBuildAndBindMap(&g_mb, &g_map, &refs);
}

void YambexStructArrayCallbacksExample_OnRxByte(uint8_t b)
{
    if (g_rx_len >= sizeof(g_rx)) {
        g_rx_len = 0u;
    }
    g_rx[g_rx_len++] = b;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexStructArrayCallbacksExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();
    if (g_rx_len && (uint32_t)(now - g_last_rx_ms) >= 3u) {
        mbProcessFrame(&g_mb, g_rx, g_rx_len);
        g_rx_len = 0u;
    }
}
