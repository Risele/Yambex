#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "yambex.h"

#define CHANNELS 6
struct Device {
    uint16_t unit, gas;
    float threshold[2];
    uint32_t untouched;
};
static struct Device channels[CHANNELS];
static const struct Device read_only[2] = {
    {7, 8, {1.0f, 2.0f}, 0}, {9, 10, {3.0f, 4.0f}, 0}
};
static uint8_t output[256];
static MB_TABLE_PRE MbHoldingRegItem registers[] MB_TABLE_POST = {
    HREG_FIELD_A(38, MB_TYPE_UINT16, channels, unit, CHANNELS),
    HREG_FIELD_A(44, MB_TYPE_UINT16, channels, gas, CHANNELS),
    HREG_FIELD_A(50, MB_TYPE_FLOAT, channels, threshold[0], CHANNELS),
    HREG_FIELD_A(62, MB_TYPE_FLOAT, channels, threshold[1], CHANNELS),
    HREG_FIELD_A_FROM(100, MB_TYPE_UINT16, channels, unit, 2, 3),
    HREG_FIELD_A_F(200, MB_TYPE_FLOAT, channels, threshold[0], 2, 1),
    HREG_FIELD_A_F_FROM(210, MB_TYPE_FLOAT, channels, threshold[1], 1, 2, 1),
    HREG_FIELD_A_FROM(65535, MB_TYPE_UINT16, channels, unit, 5, 1),
};
static MB_TABLE_PRE MbInputRegItem inputs[] MB_TABLE_POST = {
    IREG_FIELD_A(0, MB_TYPE_UINT16, read_only, unit, 2),
    IREG_FIELD_A_FROM(10, MB_TYPE_FLOAT, read_only, threshold[0], 1, 1),
};
/* Independent, explicit reference table for the user's original 24 rows. */
static MB_TABLE_PRE MbHoldingRegItem explicit_map[] MB_TABLE_POST = {
    HREG(38, 1, MB_TYPE_UINT16, &channels[0].unit),
    HREG(39, 1, MB_TYPE_UINT16, &channels[1].unit),
    HREG(40, 1, MB_TYPE_UINT16, &channels[2].unit),
    HREG(41, 1, MB_TYPE_UINT16, &channels[3].unit),
    HREG(42, 1, MB_TYPE_UINT16, &channels[4].unit),
    HREG(43, 1, MB_TYPE_UINT16, &channels[5].unit),
    HREG(44, 1, MB_TYPE_UINT16, &channels[0].gas),
    HREG(45, 1, MB_TYPE_UINT16, &channels[1].gas),
    HREG(46, 1, MB_TYPE_UINT16, &channels[2].gas),
    HREG(47, 1, MB_TYPE_UINT16, &channels[3].gas),
    HREG(48, 1, MB_TYPE_UINT16, &channels[4].gas),
    HREG(49, 1, MB_TYPE_UINT16, &channels[5].gas),
    HREG(50, 2, MB_TYPE_FLOAT, &channels[0].threshold[0]),
    HREG(52, 2, MB_TYPE_FLOAT, &channels[1].threshold[0]),
    HREG(54, 2, MB_TYPE_FLOAT, &channels[2].threshold[0]),
    HREG(56, 2, MB_TYPE_FLOAT, &channels[3].threshold[0]),
    HREG(58, 2, MB_TYPE_FLOAT, &channels[4].threshold[0]),
    HREG(60, 2, MB_TYPE_FLOAT, &channels[5].threshold[0]),
    HREG(62, 2, MB_TYPE_FLOAT, &channels[0].threshold[1]),
    HREG(64, 2, MB_TYPE_FLOAT, &channels[1].threshold[1]),
    HREG(66, 2, MB_TYPE_FLOAT, &channels[2].threshold[1]),
    HREG(68, 2, MB_TYPE_FLOAT, &channels[3].threshold[1]),
    HREG(70, 2, MB_TYPE_FLOAT, &channels[4].threshold[1]),
    HREG(72, 2, MB_TYPE_FLOAT, &channels[5].threshold[1]),
};

static MbSendStatus send_ok(const uint8_t* data, uint16_t len, void* ctx)
{
    (void)data; (void)len; (void)ctx;
    return MB_SEND_OK;
}
static MbProcessResult request(MbBase* mb, uint8_t fc, uint16_t address,
                               uint16_t value, const uint8_t* bytes, uint8_t count)
{
    uint8_t frame[256] = {1, fc, (uint8_t)(address >> 8), (uint8_t)address,
                         (uint8_t)(value >> 8), (uint8_t)value};
    uint16_t len = 6;
    if (bytes) {
        frame[len++] = count;
        memcpy(frame + len, bytes, count);
        len = (uint16_t)(len + count);
    }
    uint16_t crc = mbCalculateCrc(frame, len);
    frame[len++] = (uint8_t)crc;
    frame[len++] = (uint8_t)(crc >> 8);
    return mbProcessFrame(mb, frame, len);
}
static void success(MbProcessResult result)
{
    assert(result.application_success && result.exception_code == 0);
    assert(result.send_status == MB_SEND_OK);
}
int main(void)
{
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    assert(MB_ARRAY_ELEMS(registers) == 32);
    for (unsigned i = 0; i < 24; ++i) {
        assert(registers[i].addr == explicit_map[i].addr);
        assert(registers[i].len == explicit_map[i].len);
        assert(registers[i].type == explicit_map[i].type);
        assert(registers[i].value_ptr == explicit_map[i].value_ptr);
    }
    for (unsigned i = 0; i < CHANNELS; ++i) {
        channels[i].unit = (uint16_t)(100 + i);
        channels[i].gas = (uint16_t)(200 + i);
        channels[i].threshold[0] = 1.0f;
        channels[i].threshold[1] = 2.0f;
        channels[i].untouched = UINT32_C(0xAABBCCDD);
    }
    assert(mbInit(&mb, 1, output, sizeof(output), send_ok, NULL, NULL) == 0);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(registers), NULL, 0, NULL, 0);
    mbTableRefsSetInputRegs(&refs, MB_TABLE_ARRAY(inputs), NULL, 0);
    assert(mbBuildAndBindMap(&mb, &map, &refs) == 0);
    success(request(&mb, 3, 38, 6, NULL, 0));
    assert(output[2] == 12);
    for (unsigned i = 0; i < 6; ++i) {
        assert(output[3 + i * 2] == 0 && output[4 + i * 2] == 100 + i);
    }
    success(request(&mb, 6, 39, 700, NULL, 0));
    assert(channels[1].unit == 700 && channels[0].unit == 100);
    const uint8_t gas[] = {0,11, 0,12, 0,13, 0,14, 0,15, 0,16};
    success(request(&mb, 16, 44, 6, gas, sizeof(gas)));
    for (unsigned i = 0; i < 6; ++i) assert(channels[i].gas == 11 + i);
    const uint8_t floats[] = {
        0x3F,0x80,0,0, 0x40,0,0,0, 0x40,0x40,0,0,
        0x40,0x80,0,0, 0x40,0xA0,0,0, 0x40,0xC0,0,0
    };
    success(request(&mb, 16, 50, 12, floats, sizeof(floats)));
    for (unsigned i = 0; i < 6; ++i) assert(channels[i].threshold[0] == (float)(i + 1));
    success(request(&mb, 3, 50, 12, NULL, 0));
    assert(memcmp(output + 3, floats, sizeof(floats)) == 0);
    /* Partial first word and a request crossing two float descriptors. */
    success(request(&mb, 6, 62, 0x3F80, NULL, 0));
    assert(channels[0].threshold[1] == 1.0f);
    const uint8_t crossing[] = {0,0, 0x40,0x40};
    success(request(&mb, 16, 63, 2, crossing, sizeof(crossing)));
    assert(channels[0].threshold[1] == 1.0f && channels[1].threshold[1] == 3.0f);
    /* Full-write flag applies per emitted scalar, not to all fields at once. */
    MbProcessResult denied = request(&mb, 6, 200, 0x4080, NULL, 0);
    assert(!denied.application_success && denied.exception_code != 0);
    assert(channels[0].threshold[0] == 1.0f);
    const uint8_t four[] = {0x40,0x80,0,0};
    success(request(&mb, 16, 200, 2, four, sizeof(four)));
    assert(channels[0].threshold[0] == 4.0f && channels[1].threshold[0] == 2.0f);
    success(request(&mb, 16, 210, 2, four, sizeof(four)));
    assert(channels[1].threshold[1] == 4.0f && channels[2].threshold[1] == 2.0f);
    success(request(&mb, 6, 100, 1234, NULL, 0));
    assert(channels[2].unit == 1234 && channels[3].unit == 103);
    success(request(&mb, 6, 65535, 4321, NULL, 0));
    assert(channels[5].unit == 4321);
    success(request(&mb, 4, 0, 2, NULL, 0));
    const uint8_t expected[] = {0,7,0,9};
    assert(memcmp(output + 3, expected, sizeof(expected)) == 0);
    success(request(&mb, 4, 10, 2, NULL, 0));
    const uint8_t three[] = {0x40,0x40,0,0};
    assert(memcmp(output + 3, three, sizeof(three)) == 0);
    for (unsigned i = 0; i < 6; ++i) assert(channels[i].untouched == UINT32_C(0xAABBCCDD));
    puts("PASS field arrays: descriptors, direct access, read/write and partial values");
    return 0;
}
