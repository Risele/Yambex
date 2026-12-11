#include <stdint.h>
#include "yambex.h"

extern void YambexPlatform_UartWrite(const uint8_t* data, uint16_t length);
extern uint32_t YambexPlatform_Millis(void);

typedef struct { uint16_t measurement; uint16_t setpoint; } AppState;
static AppState g_app = { 321u, 400u };
static uint16_t g_setpoint_shadow = 400u;
static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_tx[96], g_rx[96];
static uint16_t g_rx_len = 0u;
static uint32_t g_last_rx_ms = 0u;

static int read_measurement(uint16_t a, uint16_t o, MbValue* out, uint16_t w, void* ctx)
{
    AppState* app = (AppState*)ctx; (void)a; (void)o;
    if (!app || !out || w != 1u) return MB_GETTER_ERROR;
    out->u16 = app->measurement; return MB_GETTER_OK;
}

static int write_setpoint(uint16_t a, uint16_t o, const MbValue* in, uint16_t w, uint8_t pass, void* ctx)
{
    AppState* app = (AppState*)ctx; (void)a; (void)o;
    if (!app || !in || w != 1u) return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
    if (MB_SETTER_SHOULD_VALIDATE(pass) && in->u16 > 1000u) return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    if (MB_SETTER_SHOULD_APPLY(pass)) app->setpoint = in->u16;
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, NULL, read_measurement, NULL),
    HREG(1u, 1u, MB_TYPE_UINT16, &g_setpoint_shadow, NULL, write_setpoint),
};

static MbSendStatus send_modbus(const uint8_t* data, uint16_t len, void* send_ctx)
{
    (void)send_ctx;
    if (!data || len == 0u) {
        return MB_SEND_FAILED;
    }
    YambexPlatform_UartWrite(data, len);
    return MB_SEND_OK;
}

int YambexCallbacksExample_Init(void)
{
    MbTableRefs refs = mbTableRefsInit();
    if (mbInit(&g_mb, 1u, g_tx, sizeof(g_tx), send_modbus, NULL, &g_app) != 0) return -1;
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    return mbBuildAndBindMap(&g_mb, &g_map, &refs);
}

void YambexCallbacksExample_OnRxByte(uint8_t b)
{
    if (g_rx_len >= sizeof(g_rx)) g_rx_len = 0u;
    g_rx[g_rx_len++] = b;
    g_last_rx_ms = YambexPlatform_Millis();
}

void YambexCallbacksExample_Poll(void)
{
    uint32_t now = YambexPlatform_Millis();
    if (g_rx_len && (uint32_t)(now - g_last_rx_ms) >= 3u) { mbProcessFrame(&g_mb, g_rx, g_rx_len); g_rx_len = 0u; }
}
