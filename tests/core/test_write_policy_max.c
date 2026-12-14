#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"

enum {
    MAX_FC16_REGISTERS = 123u,
    MAX_FC15_COILS = 1968u,
    MAX_FC15_BYTES = (MAX_FC15_COILS + 7u) / 8u
};

static uint16_t g_registers[MAX_FC16_REGISTERS];
static uint8_t g_coils[MAX_FC15_COILS];
static uint8_t g_output[16];
static uint8_t g_tx[16];
static uint16_t g_tx_len;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_A(0u, MB_TYPE_UINT16, g_registers, MAX_FC16_REGISTERS),
};

static MB_TABLE_PRE MbCoilItem g_coil_items[] MB_TABLE_POST = {
    COIL_A_FROM(0u, MB_BIT_TYPE_BOOL, g_coils, 0u, 123u),
    COIL_A_FROM(123u, MB_BIT_TYPE_BOOL, g_coils, 123u, 123u),
    COIL_A_FROM(246u, MB_BIT_TYPE_BOOL, g_coils, 246u, 123u),
    COIL_A_FROM(369u, MB_BIT_TYPE_BOOL, g_coils, 369u, 123u),
    COIL_A_FROM(492u, MB_BIT_TYPE_BOOL, g_coils, 492u, 123u),
    COIL_A_FROM(615u, MB_BIT_TYPE_BOOL, g_coils, 615u, 123u),
    COIL_A_FROM(738u, MB_BIT_TYPE_BOOL, g_coils, 738u, 123u),
    COIL_A_FROM(861u, MB_BIT_TYPE_BOOL, g_coils, 861u, 123u),
    COIL_A_FROM(984u, MB_BIT_TYPE_BOOL, g_coils, 984u, 123u),
    COIL_A_FROM(1107u, MB_BIT_TYPE_BOOL, g_coils, 1107u, 123u),
    COIL_A_FROM(1230u, MB_BIT_TYPE_BOOL, g_coils, 1230u, 123u),
    COIL_A_FROM(1353u, MB_BIT_TYPE_BOOL, g_coils, 1353u, 123u),
    COIL_A_FROM(1476u, MB_BIT_TYPE_BOOL, g_coils, 1476u, 123u),
    COIL_A_FROM(1599u, MB_BIT_TYPE_BOOL, g_coils, 1599u, 123u),
    COIL_A_FROM(1722u, MB_BIT_TYPE_BOOL, g_coils, 1722u, 123u),
    COIL_A_FROM(1845u, MB_BIT_TYPE_BOOL, g_coils, 1845u, 123u),
};

static MbSendStatus send_response(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    g_tx_len = length;
    if (data && length <= (uint16_t)sizeof(g_tx)) {
        memcpy(g_tx, data, length);
    }
    return MB_SEND_OK;
}

static uint16_t append_crc(uint8_t* frame, uint16_t length)
{
    uint16_t crc = mbCalculateCrc(frame, length);

    frame[length] = (uint8_t)crc;
    frame[length + 1u] = (uint8_t)(crc >> 8);
    return (uint16_t)(length + 2u);
}

static uint16_t make_max_fc16(uint8_t* frame)
{
    uint16_t i;

    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_MULTIPLE_REGISTERS;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = 0u;
    frame[5] = MAX_FC16_REGISTERS;
    frame[6] = (uint8_t)(2u * MAX_FC16_REGISTERS);
    for (i = 0u; i < MAX_FC16_REGISTERS; i++) {
        uint16_t value = (uint16_t)(0x6000u + i);
        frame[7u + 2u * i] = (uint8_t)(value >> 8);
        frame[8u + 2u * i] = (uint8_t)value;
    }
    return append_crc(frame, (uint16_t)(7u + 2u * MAX_FC16_REGISTERS));
}

static uint16_t make_max_fc15(uint8_t* frame)
{
    uint16_t i;

    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_MULTIPLE_COILS;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = (uint8_t)(MAX_FC15_COILS >> 8);
    frame[5] = (uint8_t)MAX_FC15_COILS;
    frame[6] = MAX_FC15_BYTES;
    for (i = 0u; i < MAX_FC15_BYTES; i++) {
        frame[7u + i] = 0xA5u;
    }
    return append_crc(frame, (uint16_t)(7u + MAX_FC15_BYTES));
}

static int check(int condition, const char* message)
{
    if (condition) {
        printf("  [PASS] %s\n", message);
        return 0;
    }
    printf("  [FAIL] %s\n", message);
    return 1;
}

int main(void)
{
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[256];
    uint16_t length;
    int failed = 0;

    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(g_coil_items), NULL, 0u, NULL, 0u);
    failed |= check(mbBuildMap(&map, &refs) == 0, "maximum-size map builds");
    failed |= check(mbInit(&mb, 1u, g_output, (uint16_t)sizeof(g_output), send_response, NULL, NULL) == 0,
                    "instance initializes");
    mbBindMap(&mb, &map);

    failed |= check(MB_WRITE_TRANSACTION_REGISTER_WINDOW_BYTES ==
                        (size_t)(2u * MB_MAX_WRITE_REGS_PER_REQ +
                                 2u * MB_LONGEST_TYPE_BYTES - 4u),
                    "register snapshot window follows the edge-overlap formula");
    failed |= check(MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES >= MAX_FC15_BYTES,
                    "coil snapshot window covers the maximum packed FC15 payload");

    memset(g_registers, 0, sizeof(g_registers));
    g_tx_len = 0u;
    length = make_max_fc16(frame);
    failed |= check(length == 255u, "maximum FC16 RTU ADU is 255 bytes");
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 8u && g_tx[1] == MB_FC_WRITE_MULTIPLE_REGISTERS,
                    "maximum FC16 succeeds");
    failed |= check(g_registers[0] == 0x6000u &&
                        g_registers[MAX_FC16_REGISTERS / 2u] ==
                            (uint16_t)(0x6000u + MAX_FC16_REGISTERS / 2u) &&
                        g_registers[MAX_FC16_REGISTERS - 1u] ==
                            (uint16_t)(0x6000u + MAX_FC16_REGISTERS - 1u),
                    "maximum FC16 commits first, middle, and last registers");

    memset(g_coils, 0, sizeof(g_coils));
    g_tx_len = 0u;
    length = make_max_fc15(frame);
    failed |= check(length == 255u, "maximum FC15 RTU ADU is 255 bytes");
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 8u && g_tx[1] == MB_FC_WRITE_MULTIPLE_COILS,
                    "maximum FC15 succeeds");
    failed |= check(g_coils[0] == 1u && g_coils[1] == 0u && g_coils[2] == 1u &&
                        g_coils[MAX_FC15_COILS - 1u] == 1u,
                    "maximum FC15 commits the packed bit pattern through the final coil");

    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
