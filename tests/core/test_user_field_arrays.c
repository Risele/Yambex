#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "yambex.h"
struct Channel { uint32_t guard; DeviceMeasurement measurement; uint16_t tail; };
static struct Channel channels[6];
static const struct Channel immutable[2] = {{0, {2, 3, 4}, 0}, {0, {5, 6, 7}, 0}};
static const MbHoldingRegItem holding[] = {
    HREG_FIELD_A(5, MB_TYPE_MEASUREMENT, channels, measurement, 6),
    HREG_FIELD_A_FROM(40, MB_TYPE_MEASUREMENT, channels, measurement, 3, 2),
    HREG_FIELD_A_F(60, MB_TYPE_MEASUREMENT, channels, measurement, 2, 1),
    HREG_FIELD_A_F_FROM(80, MB_TYPE_MEASUREMENT, channels, measurement, 2, 2, 1),
    HREG_FIELD_A(100, MB_TYPE_MEASUREMENT_V2, channels, measurement, 2),
    HREG_FIELD_A_FROM(65532, MB_TYPE_MEASUREMENT, channels, measurement, 5, 1),
};
#define MEASUREMENT_ROW(index, base) HREG((base) + 4u * (index), 4, MB_TYPE_MEASUREMENT, &channels[index].measurement)
static const MbHoldingRegItem manual[] = {MB_TABLE_REPEAT(6, MEASUREMENT_ROW, 5)};
#undef MEASUREMENT_ROW
static const MbInputRegItem inputs[] = {
    IREG_FIELD_A(0, MB_TYPE_MEASUREMENT, immutable, measurement, 2),
    IREG_FIELD_A_FROM(10, MB_TYPE_MEASUREMENT, immutable, measurement, 1, 1),
};
static uint8_t output[256];
static MbSendStatus sent(const uint8_t* data, uint16_t n, void* ctx)
{ (void)data; (void)n; (void)ctx; return MB_SEND_OK; }
static MbProcessResult request(MbBase* mb, uint8_t fc, uint16_t addr, uint16_t value, const uint8_t* bytes, uint8_t n)
{
    uint8_t frame[256] = {1, fc, (uint8_t)(addr >> 8), (uint8_t)addr, (uint8_t)(value >> 8), (uint8_t)value};
    uint16_t len = 6;
    if (bytes) { frame[len++] = n; memcpy(frame+len, bytes, n); len += n; }
    uint16_t crc = mbCalculateCrc(frame, len); frame[len++] = (uint8_t)crc; frame[len++] = (uint8_t)(crc >> 8);
    return mbProcessFrame(mb, frame, len);
}
int main(void)
{
    MbBase mb; MbTableMap map; MbTableRefs refs = mbTableRefsInit();
    assert(sizeof(DeviceMeasurement) == 6 && sizeof(struct Channel) != 8);
    assert(MB_ARRAY_ELEMS(holding) == 15);
    for (unsigned i = 0; i < 6; ++i) {
        assert(holding[i].addr == 5+4*i && holding[i].len == 4);
        assert(holding[i].addr == manual[i].addr && holding[i].value_ptr == manual[i].value_ptr);
        channels[i].guard = UINT32_C(0xAABBCCDD); channels[i].tail = 0x1234;
        channels[i].measurement.value = (uint16_t)i;
    }
    assert(holding[13].addr == 105 && holding[13].len == 5);
    assert(mbInit(&mb, 1, output, sizeof(output), sent, NULL, NULL) == 0);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(holding), NULL, 0, NULL, 0);
    mbTableRefsSetInputRegs(&refs, MB_TABLE_ARRAY(inputs), NULL, 0);
    assert(mbBuildAndBindMap(&mb, &map, &refs) == 0);
    assert(request(&mb, 3, 5, 24, NULL, 0).application_success);
    for (unsigned i = 0; i < 6; ++i) {
        assert(output[3+8*i] == 0 && output[4+8*i] == i+1);
        assert(output[9+8*i] == 0xA5 && output[10+8*i] == 0x5A);
    }
    const uint8_t wire[] = {0,8, 0,3, 0,9, 0xA5,0x5A};
    assert(request(&mb, 16, 5, 4, wire, 8).application_success);
    assert(channels[0].measurement.value == 7 && channels[0].measurement.status == 3 && channels[0].measurement.unit == 9);
    assert(request(&mb, 6, 6, 10, NULL, 0).application_success);
    assert(channels[0].measurement.status == 10 && channels[0].measurement.value == 7);
    assert(request(&mb, 6, 60, 9, NULL, 0).exception_code != 0 && channels[0].measurement.value == 7);
    assert(request(&mb, 16, 64, 4, wire, 8).application_success && channels[1].measurement.value == 7);
    assert(request(&mb, 16, 80, 4, wire, 8).application_success && channels[2].measurement.value == 7);
    assert(request(&mb, 16, 40, 4, wire, 8).application_success && channels[3].measurement.value == 7);
    assert(request(&mb, 16, 65532, 4, wire, 8).application_success && channels[5].measurement.value == 7);
    assert(request(&mb, 4, 10, 4, NULL, 0).application_success && output[4] == 6 && output[8] == 7);
    assert(request(&mb, 3, 100, 5, NULL, 0).application_success && output[11] == 0x12 && output[12] == 0x34);
    for (unsigned i = 0; i < 6; ++i) assert(channels[i].guard == UINT32_C(0xAABBCCDD) && channels[i].tail == 0x1234);
    puts("PASS custom field arrays: native/wire sizes, codecs, partial and full writes, boundary and direct pointers");
    return 0;
}
