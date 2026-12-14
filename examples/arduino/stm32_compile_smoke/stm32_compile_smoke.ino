#include <Arduino.h>
#include <yambex.h>

extern "C" void MB_LogRecord(const MbLogRecord* rec)
{
    (void)rec;
}

struct Stm32SmokeState {
    uint16_t setpoint;
    uint16_t counter;
    uint8_t coil_bits;
    uint8_t allow_writes;
};

static Stm32SmokeState g_state = {
    100u,
    1u,
    0x01u,
    1u
};

static MbBase g_mb;
static MbTableMap g_map;
static uint8_t g_output_buffer[96];
static uint8_t g_last_tx[96];
static uint16_t g_last_tx_len;
static uint8_t g_status_code;

static MbSendStatus smoke_send(const uint8_t* data, uint16_t len, void* send_ctx)
{
    (void)send_ctx;
    uint16_t i;

    g_last_tx_len = len;
    for (i = 0u; i < len && i < (uint16_t)sizeof(g_last_tx); i++) {
        g_last_tx[i] = data[i];
    }
    return MB_SEND_OK;
}

static int smoke_ctx_validator(void* ctx)
{
    Stm32SmokeState* state = (Stm32SmokeState*)ctx;
    return (state && state->allow_writes) ? 0 : MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
}

static int smoke_coil_validator(uint16_t addr, void* ctx, uint8_t value)
{
    Stm32SmokeState* state = (Stm32SmokeState*)ctx;

    (void)addr;
    if (!state || !state->allow_writes) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }
    return (value <= 1u) ? 0 : MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
}

MB_TABLE_PRE constexpr MbHoldingRegItem g_holding_regs[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_state.setpoint),
    HREG(1u, 1u, MB_TYPE_UINT16, &g_state.counter),
};

MB_TABLE_PRE constexpr MbRegValidationRule g_holding_validations[] MB_TABLE_POST = {
    VREG_RANGE_U(0u, 1u, 0u, 1000u),
    VREG_CTX(1u, 1u, smoke_ctx_validator),
};

MB_TABLE_PRE constexpr MbCoilItem g_coils[] MB_TABLE_POST = {
    COIL(0u, 8u, MB_BIT_TYPE_BITFIELD8, &g_state.coil_bits),
};

MB_TABLE_PRE constexpr MbCoilValidationRule g_coil_validations[] MB_TABLE_POST = {
    VCOIL(0u, 1u, smoke_coil_validator),
    VCOIL_CTX(1u, 1u, smoke_ctx_validator),
};

static uint16_t append_crc(uint8_t* frame, uint16_t len)
{
    uint16_t crc = mbCalculateCrc(frame, len);
    frame[len] = (uint8_t)(crc & 0xFFu);
    frame[len + 1u] = (uint8_t)(crc >> 8);
    return (uint16_t)(len + 2u);
}

static void run_local_smoke_requests(void)
{
    uint8_t frame[8];
    uint16_t len;

    frame[0] = 1u;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = 0u;
    frame[5] = 2u;
    len = append_crc(frame, 6u);
    mbProcessFrame(&g_mb, frame, len);

    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_SINGLE_COIL;
    frame[2] = 0u;
    frame[3] = 1u;
    frame[4] = 0xFFu;
    frame[5] = 0u;
    len = append_crc(frame, 6u);
    mbProcessFrame(&g_mb, frame, len);
}

void setup(void)
{
    MbTableRefs refs;

    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);

    if (mbInit(&g_mb, 1u, g_output_buffer, sizeof(g_output_buffer), smoke_send, NULL, &g_state) != 0) {
        g_status_code = 1u;
        return;
    }

    refs = mbTableRefsInit();
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holding_regs), NULL, 0u, NULL, 0u);
    mbTableRefsSetHoldingRegValidations(&refs, g_holding_validations);
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(g_coils), NULL, 0u, NULL, 0u);
    mbTableRefsSetCoilValidations(&refs, g_coil_validations);

    if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
        g_status_code = 2u;
        return;
    }

    run_local_smoke_requests();
    g_status_code = (g_last_tx_len != 0u) ? 0u : 3u;
}

void loop(void)
{
    digitalWrite(LED_BUILTIN, (g_status_code == 0u) ? LOW : HIGH);
    delay((g_status_code == 0u) ? 100u : 500u);
    digitalWrite(LED_BUILTIN, (g_status_code == 0u) ? HIGH : LOW);
    delay((g_status_code == 0u) ? 900u : 500u);
}
