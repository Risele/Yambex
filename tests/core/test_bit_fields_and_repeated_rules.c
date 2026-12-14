#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "yambex.h"

#define DEVICE_COUNT 6
struct Device {
    uint8_t enabled;
    bool alarm;
    uint16_t flags;
    uint16_t limit;
    uint32_t guard;
};
static struct Device devices[DEVICE_COUNT];
static const struct Device constants[2] = {
    {1, true, 0x8001, 3, 0}, {0, false, 0x0102, 4, 0}
};
static MB_TABLE(MbCoilItem, coils) = {
    COIL_FIELD_A(0, MB_BIT_TYPE_BOOL, devices, enabled, DEVICE_COUNT),
    COIL_FIELD_A(10, MB_BIT_TYPE_BOOL, devices, alarm, DEVICE_COUNT),
    COIL_FIELD_A(32, MB_BIT_TYPE_BITFIELD16, devices, flags, DEVICE_COUNT),
    COIL_FIELD_A_F(200, MB_BIT_TYPE_BITFIELD16, devices, flags, 2, 1),
    COIL_FIELD_A_F_FROM(240, MB_BIT_TYPE_BITFIELD16, devices, flags, 2, 2, 1),
    COIL_FIELD_A_FROM(65535, MB_BIT_TYPE_BOOL, devices, enabled, 5, 1),
};
static MB_TABLE(MbDiscreteInputItem, inputs) = {
    DI_FIELD_A(0, MB_BIT_TYPE_BOOL, constants, alarm, 2),
    DI_FIELD_A_FROM(16, MB_BIT_TYPE_BITFIELD16, constants, flags, 1, 1),
};
static MB_TABLE(MbHoldingRegItem, holding) = {
    HREG_FIELD_A(100, MB_TYPE_UINT16, devices, limit, DEVICE_COUNT),
};
static MB_TABLE(MbBitAccessRule, access_bits) = {
    MB_RULE_REPEAT(6, ABIT, 0, 1, 1, 0, 1),
};
static MB_TABLE(MbRegAccessRule, access_regs) = {
    MB_RULE_REPEAT(6, AREG, 100, 1, 1, 0, 1),
};
struct PostState { unsigned calls, failures; };
static struct PostState post_states[DEVICE_COUNT];
static void completed(bool success, void* ctx)
{
    struct PostState* state = (struct PostState*)ctx;
    ++state->calls;
    if (!success) ++state->failures;
}
#define DEVICE_HANDLER(index, states) MB_POST_HANDLER(completed, &(states)[index])
static MB_TABLE(MbPostWriteHandlerItem, handlers) = {
    MB_TABLE_REPEAT(DEVICE_COUNT, DEVICE_HANDLER, post_states),
};
#undef DEVICE_HANDLER
#define DEVICE_REG_POST(index, base) MB_REG_POST_WRITE((base) + (index), 1, MB_POST_MASK(index))
static MB_TABLE(MbRegPostWriteRule, reg_post) = {
    MB_TABLE_REPEAT(DEVICE_COUNT, DEVICE_REG_POST, 100),
};
#undef DEVICE_REG_POST
static MB_TABLE(MbCoilPostWriteRule, coil_post) = {
    MB_RULE_REPEAT(6, MB_COIL_POST_WRITE, 0, 1, 1, MB_POST_MASK(0)),
};
static MB_TABLE(MbBroadcastRegRule, reg_broadcast) = {
    MB_RANGE_REPEAT(3, MB_BROADCAST_REG, 100, 1, 2),
};
static MB_TABLE(MbBroadcastBitRule, bit_broadcast) = {
    MB_RANGE_REPEAT(3, MB_BROADCAST_COIL, 0, 1, 2),
};
static unsigned bit_validator_calls;
static int validate_bit(uint16_t addr, void* ctx, uint8_t value)
{
    (void)ctx; (void)value;
    assert(addr <= 5);
    ++bit_validator_calls;
    return 0;
}
static int validate_bit_context(const MbCoilValidationContext* ctx)
{
    assert(ctx->item_addr <= 5);
    ++bit_validator_calls;
    return 0;
}
static MB_TABLE(MbCoilValidationRule, bit_checks) = {
    MB_RULE_REPEAT(2, VCOIL, 0, 1, 1, validate_bit),
    MB_RULE_REPEAT(2, VCOIL_USER, 2, 1, 1, validate_bit_context),
    MB_RULE_REPEAT(2, VCOIL_MASK, 4, 1, 1, 1),
};
static uint8_t output[256];
static unsigned sends;
static MbSendStatus sent(const uint8_t* data, uint16_t len, void* ctx)
{
    (void)data; (void)len; (void)ctx;
    ++sends;
    return MB_SEND_OK;
}
static MbProcessResult request(MbBase* mb, uint8_t slave, uint8_t fc, uint16_t addr,
                               uint16_t value, const uint8_t* bytes, uint8_t count)
{
    uint8_t frame[256] = {slave, fc, (uint8_t)(addr >> 8), (uint8_t)addr,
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
static void ok(MbProcessResult result)
{
    assert(result.application_success && result.exception_code == 0);
    assert(result.send_status == MB_SEND_OK);
}
static void denied(MbProcessResult result)
{
    assert(!result.application_success && result.exception_code != 0);
}
int main(void)
{
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    /* Automatic lifetime avoids the pre-existing C static compound-literal
       extension in VREG constructors under strict -pedantic. */
    const MbRegValidationRule reg_checks[] = {
        MB_RULE_REPEAT(6, VREG_RANGE_U_EXC, 100, 1, 1, 1, 10, 3),
    };
    assert(MB_ARRAY_ELEMS(coils) == 23);
    for (unsigned i = 0; i < DEVICE_COUNT; ++i) {
        devices[i].guard = UINT32_C(0xAABBCCDD);
        devices[i].limit = 1;
        assert(coils[i].addr == i && MB_COIL_ITEM_LEN(coils[i]) == 1);
        assert(coils[i].value_ptr == &devices[i].enabled);
        assert(coils[12+i].addr == 32 + 16*i && MB_COIL_ITEM_LEN(coils[12+i]) == 16);
        assert(coils[12+i].value_ptr == &devices[i].flags);
        assert(access_bits[i].first_addr == i && access_regs[i].first_addr == 100+i);
        assert(handlers[i].ctx == &post_states[i]);
        assert(reg_post[i].post_mask == MB_POST_MASK(i));
    }
    assert(mbInit(&mb, 1, output, sizeof(output), sent, NULL, NULL) == 0);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(holding),
                             MB_TABLE_ARRAY(access_regs), MB_TABLE_ARRAY(reg_checks));
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(coils),
                       MB_TABLE_ARRAY(access_bits), MB_TABLE_ARRAY(bit_checks));
    mbTableRefsSetDiscreteInputs(&refs, MB_TABLE_ARRAY(inputs), NULL, 0);
    mbTableRefsSetPostWriteHandlers(&refs, handlers);
    mbTableRefsSetHoldingRegPostWrites(&refs, reg_post);
    mbTableRefsSetCoilPostWrites(&refs, coil_post);
    mbTableRefsSetHoldingRegBroadcast(&refs, reg_broadcast);
    mbTableRefsSetCoilBroadcast(&refs, bit_broadcast);
    assert(mbBuildAndBindMap(&mb, &map, &refs) == 0);

    denied(request(&mb, 1, 5, 0, 0xFF00, NULL, 0));
    denied(request(&mb, 1, 6, 100, 5, NULL, 0));
    assert(devices[0].enabled == 0 && devices[0].limit == 1);
    mbSetWriteAccessLevel(&mb, 1);
    const uint8_t bits[] = {0x2D};
    unsigned calls_before = post_states[0].calls;
    ok(request(&mb, 1, 15, 0, 6, bits, sizeof(bits)));
    assert(post_states[0].calls == calls_before + 1); /* shared handler deduplicated */
    assert(bit_validator_calls >= 4);
    ok(request(&mb, 1, 1, 0, 6, NULL, 0));
    assert(output[2] == 1 && output[3] == 0x2D);
    ok(request(&mb, 1, 5, 11, 0xFF00, NULL, 0));
    assert(devices[1].alarm && !devices[0].alarm);
    ok(request(&mb, 1, 2, 0, 2, NULL, 0));
    assert(output[3] == 1);
    ok(request(&mb, 1, 2, 16, 16, NULL, 0));
    assert(output[3] == 2 && output[4] == 1);

    /* Partial mask update crosses a byte and then two structure descriptors. */
    devices[0].flags = 0xA500;
    ok(request(&mb, 1, 5, 32, 0xFF00, NULL, 0));
    assert(devices[0].flags == 0xA501);
    const uint8_t three_bits[] = {7};
    ok(request(&mb, 1, 15, 39, 3, three_bits, 1));
    assert(devices[0].flags == 0xA781);
    devices[0].flags = 0; devices[1].flags = 0x8000;
    ok(request(&mb, 1, 15, 47, 3, three_bits, 1));
    assert(devices[0].flags == 0x8000 && devices[1].flags == 0x8003);
    denied(request(&mb, 1, 5, 200, 0xFF00, NULL, 0));
    assert(devices[0].flags == 0x8000);
    const uint8_t mask[] = {0x34, 0x12};
    ok(request(&mb, 1, 15, 200, 16, mask, 2));
    assert(devices[0].flags == 0x1234 && devices[1].flags == 0x8003);
    ok(request(&mb, 1, 15, 240, 16, mask, 2));
    assert(devices[2].flags == 0x1234 && devices[3].flags == 0);
    ok(request(&mb, 1, 5, 65535, 0, NULL, 0));
    assert(devices[5].enabled == 0);

    calls_before = post_states[2].calls;
    ok(request(&mb, 1, 6, 102, 7, NULL, 0));
    assert(devices[2].limit == 7 && post_states[2].calls == calls_before+1);
    unsigned failures_before = post_states[2].failures;
    denied(request(&mb, 1, 6, 102, 11, NULL, 0));
    assert(devices[2].limit == 7);
#if MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE
    /* Rejection precedes execution and must not schedule post-write handlers. */
    assert(post_states[2].failures == failures_before);
#else
    assert(post_states[2].failures == failures_before+1);
#endif

    unsigned sends_before = sends;
    request(&mb, 0, 5, 0, 0, NULL, 0); /* permitted broadcast */
    assert(devices[0].enabled == 0);
    request(&mb, 0, 5, 1, 0xFF00, NULL, 0); /* not in allowlist */
    assert(devices[1].enabled == 0);
    request(&mb, 0, 6, 104, 8, NULL, 0);
    request(&mb, 0, 6, 105, 8, NULL, 0);
    assert(devices[4].limit == 8 && devices[5].limit == 1 && sends == sends_before);
    for (unsigned i = 0; i < DEVICE_COUNT; ++i) assert(devices[i].guard == UINT32_C(0xAABBCCDD));
    puts("PASS bit fields and repeated rules: direct pointers, masks, access, validation, post-write, broadcast");
    return 0;
}
