/* One application object, four independent Modbus address spaces. */
#include "yambex.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define NCH 3
typedef struct {
    uint16_t status;
    float value;
    uint8_t enabled, alarm;
    struct { float limit[2]; uint16_t delay; } config;
} Channel;

static struct {
    uint16_t mode;
    uint16_t offsets[NCH];
    Channel ch[NCH];
} device;

static MB_TABLE(MbInputRegItem, inputs) = {
    IREG_FIELD_A(0, MB_TYPE_UINT16, device.ch, status, NCH),
    IREG_FIELD_A(3, MB_TYPE_FLOAT, device.ch, value, NCH),
};
static MB_TABLE(MbHoldingRegItem, settings) = {
    HREG(0, 1, MB_TYPE_UINT16, &device.mode),
    HREG_A(1, MB_TYPE_UINT16, device.offsets, NCH),
    HREG_FIELD_A_F(4, MB_TYPE_FLOAT, device.ch, config.limit[0], NCH, 1),
    HREG_FIELD_A_F(10, MB_TYPE_FLOAT, device.ch, config.limit[1], NCH, 1),
    HREG_FIELD_A_FROM(16, MB_TYPE_UINT16, device.ch, config.delay, 1, 2),
};
static MB_TABLE(MbCoilItem, coils) = {
    COIL_FIELD_A(0, MB_BIT_TYPE_BOOL, device.ch, enabled, NCH),
};
static MB_TABLE(MbDiscreteInputItem, alarms) = {
    DI_FIELD_A(0, MB_BIT_TYPE_BOOL, device.ch, alarm, NCH),
};
static MB_TABLE(MbRegValidationRule, checks) = {
    MB_RULE_REPEAT(NCH, VREG_RANGE_F, 4, 2, 2, 0.0f, 100.0f),
};
MB_DEFINE_MAP(channelMap, MB_MAP_INPUT(inputs), MB_MAP_HOLDING(settings),
    MB_MAP_COILS(coils), MB_MAP_DISCRETE_INPUTS(alarms),
    MB_MAP_HOLDING_VALIDATIONS(checks));

int bind_channels(MbBase *slave)
{
    return MB_BIND_MAP(slave, channelMap);
}

/* In-memory RTU transport for the checks below. */
static uint8_t output[64], reply[64];
static uint16_t received;

static MbSendStatus capture(const uint8_t *p, uint16_t n, void *ctx)
{
    (void)ctx;
    assert(n <= sizeof reply);
    memcpy(reply, p, n);
    received = n;
    return MB_SEND_OK;
}

static void request(MbBase *mb, uint8_t fc, uint16_t address,
                    uint16_t arg, const uint8_t *data, uint8_t count, int ok)
{
    uint8_t frame[32] = {1, fc, (uint8_t)(address >> 8), (uint8_t)address,
                         (uint8_t)(arg >> 8), (uint8_t)arg};
    uint16_t n = 6;
    if (count) {
        assert(data && count <= sizeof frame - 9);
        frame[n++] = count;
        memcpy(frame + n, data, count);
        n += count;
    }
    uint16_t crc = mbCalculateCrc(frame, n);
    frame[n++] = (uint8_t)crc;
    frame[n++] = (uint8_t)(crc >> 8);
    received = 0;
    MbProcessResult r = mbProcessFrame(mb, frame, n);
    assert(r.send_status == MB_SEND_OK && received >= 5 && reply[0] == 1);
    assert(mbCalculateCrc(reply, received) == 0);
    if (ok) {
        assert(r.application_success && reply[1] == fc);
        if (fc <= 4) assert(received == 5 + reply[2]);
    } else {
        assert(!r.application_success && r.exception_code != 0);
        assert(received == 5 && reply[1] == (fc | 0x80) && reply[2] == r.exception_code);
    }
}

int main(void)
{
    MbBase mb;
    static const uint8_t values[] = {0x3f,0x80,0,0, 0x40,0,0,0, 0x40,0x40,0,0};
    static const uint8_t limit[] = {0x41,0x48,0,0}; /* 12.5 */
    static const uint8_t high[] = {0x42,0xca,0,0};  /* 101 */
    int result = mbInit(&mb, 1, output, sizeof output, capture, NULL, NULL);
    assert(result == 0);
    result = bind_channels(&mb);
    assert(result == 0);
    for (unsigned i = 0; i < NCH; ++i) {
        device.ch[i].value = (float)(i+1);
        device.ch[i].config.limit[0] = 5.0f;
        device.ch[i].config.limit[1] = 50.0f;
    }
    request(&mb, 4, 3, 6, NULL, 0, 1);
    assert(reply[2] == 12 && !memcmp(reply+3, values, 12));
    request(&mb, 16, 6, 2, limit, 4, 1);
    request(&mb, 6, 6, 0, NULL, 0, 0);
    request(&mb, 16, 6, 2, high, 4, 0);
    for (unsigned i = 0; i < NCH; ++i) {
        assert(device.ch[i].config.limit[0] == (i == 1 ? 12.5f : 5.0f));
        assert(device.ch[i].config.limit[1] == 50.0f);
    }
    request(&mb, 3, 6, 2, NULL, 0, 1);
    assert(reply[2] == 4 && !memcmp(reply+3, limit, 4));
    request(&mb, 6, 16, 25, NULL, 0, 1);
    assert(device.ch[1].config.delay == 25 && device.ch[0].config.delay == 0);
    request(&mb, 6, 2, 7, NULL, 0, 1);
    assert(device.offsets[1] == 7 && device.offsets[2] == 0);
    request(&mb, 5, 1, 0xff00, NULL, 0, 1);
    assert(device.ch[1].enabled);
    device.ch[2].alarm = 1;
    request(&mb, 1, 0, NCH, NULL, 0, 1);
    assert(reply[2] == 1 && reply[3] == 2);
    request(&mb, 2, 0, NCH, NULL, 0, 1);
    assert(reply[2] == 1 && reply[3] == 4);
    puts("FC04: 1, 2, 3 | HR6-7: 12.5 | rejected: partial, 101 | HR16: ch[1].delay=25");
    return 0;
}
