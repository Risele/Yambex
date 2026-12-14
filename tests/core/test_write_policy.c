#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"

#if (MB_WRITE_POLICY != MB_WRITE_POLICY_BUFFERED) && defined(MB_WRITE_TRANSACTION_WINDOW_BYTES)
#error "non-buffered policies must not declare a transaction window"
#endif

typedef struct {
    uint16_t callback_value;
    uint8_t callback_coil;
} TestState;

static TestState g_state;
static uint16_t g_direct_value;
static uint32_t g_partial_value;
static uint8_t g_direct_coil;
static uint16_t g_sequence_direct[3];
static uint16_t g_sequence_callback[3];
static int g_sequence_fail_index;
static uint8_t g_sequence_fail_validation;
static uint8_t g_sequence_fail_apply;
static unsigned g_sequence_validation_calls[3];
static unsigned g_sequence_apply_calls[3];
static unsigned g_validation_calls;
static unsigned g_apply_calls;
static void* g_last_setter_ctx;
static unsigned g_bit_validation_calls;
static unsigned g_bit_apply_calls;
static void* g_last_bit_setter_ctx;
static uint8_t g_output[32];
static uint8_t g_tx[32];
static uint16_t g_tx_len;

static MbSendStatus send_response(const uint8_t* data, uint16_t length, void* send_ctx)
{
    (void)send_ctx;
    g_tx_len = length;
    if (length <= (uint16_t)sizeof(g_tx)) {
        memcpy(g_tx, data, length);
    }
    return MB_SEND_OK;
}

static uint16_t append_crc(uint8_t* frame, uint16_t length)
{
    uint16_t crc = mbCalculateCrc(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[length + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    return (uint16_t)(length + 2u);
}

static uint16_t make_fc16(uint8_t* frame, uint16_t start_addr, uint16_t first, uint16_t second)
{
    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_MULTIPLE_REGISTERS;
    frame[2] = (uint8_t)(start_addr >> 8);
    frame[3] = (uint8_t)(start_addr & 0xFFu);
    frame[4] = 0u;
    frame[5] = 2u;
    frame[6] = 4u;
    frame[7] = (uint8_t)(first >> 8);
    frame[8] = (uint8_t)(first & 0xFFu);
    frame[9] = (uint8_t)(second >> 8);
    frame[10] = (uint8_t)(second & 0xFFu);
    return append_crc(frame, 11u);
}

static uint16_t make_fc15(uint8_t* frame, uint8_t packed_bits)
{
    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_MULTIPLE_COILS;
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = 0u;
    frame[5] = 2u;
    frame[6] = 1u;
    frame[7] = packed_bits;
    return append_crc(frame, 8u);
}

static uint16_t make_fc6(uint8_t* frame, uint16_t addr, uint16_t value)
{
    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_SINGLE_REGISTER;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(value >> 8);
    frame[5] = (uint8_t)(value & 0xFFu);
    return append_crc(frame, 6u);
}

static uint16_t make_fc5(uint8_t* frame, uint16_t addr, uint16_t value)
{
    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_SINGLE_COIL;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(value >> 8);
    frame[5] = (uint8_t)(value & 0xFFu);
    return append_crc(frame, 6u);
}

static uint16_t make_fc16_sequence(uint8_t* frame)
{
    uint16_t i;

    frame[0] = 1u;
    frame[1] = MB_FC_WRITE_MULTIPLE_REGISTERS;
    frame[2] = 0u;
    frame[3] = 10u;
    frame[4] = 0u;
    frame[5] = 6u;
    frame[6] = 12u;
    for (i = 0u; i < 6u; i++) {
        uint16_t value = (uint16_t)(0x5100u + i);
        frame[7u + 2u * i] = (uint8_t)(value >> 8);
        frame[8u + 2u * i] = (uint8_t)(value & 0xFFu);
    }
    return append_crc(frame, 19u);
}

static int second_value_setter(uint16_t base_addr,
                               uint16_t offset,
                               const MbValue* in,
                               uint16_t word_count,
                               uint8_t is_validation_pass,
                               void* ctx)
{
    (void)base_addr;
    (void)offset;
    TestState* state = (TestState*)ctx;

    if (!in || !state || word_count != 1u) {
        return MB_SETTER_ERROR;
    }
    g_last_setter_ctx = ctx;
    if (is_validation_pass) {
        g_validation_calls++;
    } else {
        g_apply_calls++;
    }
    if (in->u16 == 0x2222u) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }
    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        state->callback_value = in->u16;
    }
    return MB_SETTER_OK;
}

static int second_coil_setter(uint16_t base_addr,
                              uint16_t offset,
                              const MbBitValue* in,
                              uint16_t bit_count,
                              uint8_t is_validation_pass,
                              void* ctx)
{
    TestState* state = (TestState*)ctx;

    (void)base_addr;
    (void)offset;
    if (!in || !state || bit_count != 1u) {
        return MB_SETTER_ERROR;
    }
    g_last_bit_setter_ctx = ctx;
    if (is_validation_pass) {
        g_bit_validation_calls++;
    } else {
        g_bit_apply_calls++;
    }
    if (in->bit) {
        return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
    }
    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        state->callback_coil = 0u;
    }
    return MB_SETTER_OK;
}

static int sequence_setter(uint16_t base_addr,
                           uint16_t offset,
                           const MbValue* in,
                           uint16_t word_count,
                           uint8_t is_validation_pass,
                           void* ctx)
{
    unsigned index;

    (void)offset;
    (void)ctx;
    if (!in || word_count != 1u || base_addr < 11u || base_addr > 15u) {
        return MB_SETTER_ERROR;
    }
    index = (unsigned)((base_addr - 11u) / 2u);
    if (is_validation_pass) {
        g_sequence_validation_calls[index]++;
        if (g_sequence_fail_validation && (int)index == g_sequence_fail_index) {
            return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
        }
    } else {
        g_sequence_apply_calls[index]++;
        if (g_sequence_fail_apply && (int)index == g_sequence_fail_index) {
            return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
        }
        g_sequence_callback[index] = in->u16;
    }
    return MB_SETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_direct_value),
    HREG(1u, 1u, MB_TYPE_UINT16, NULL, NULL, second_value_setter),
    HREG(2u, 2u, MB_TYPE_UINT32_CDAB, &g_partial_value),
    HREG(4u, 1u, MB_TYPE_UINT16, NULL, NULL, second_value_setter),
    HREG(10u, 1u, MB_TYPE_UINT16, &g_sequence_direct[0]),
    HREG(11u, 1u, MB_TYPE_UINT16, NULL, NULL, sequence_setter),
    HREG(12u, 1u, MB_TYPE_UINT16, &g_sequence_direct[1]),
    HREG(13u, 1u, MB_TYPE_UINT16, NULL, NULL, sequence_setter),
    HREG(14u, 1u, MB_TYPE_UINT16, &g_sequence_direct[2]),
    HREG(15u, 1u, MB_TYPE_UINT16, NULL, NULL, sequence_setter),
};

static MB_TABLE_PRE MbCoilItem g_coils[] MB_TABLE_POST = {
    COIL(0u, 1u, MB_BIT_TYPE_BOOL, &g_direct_coil),
    COIL(1u, 1u, MB_BIT_TYPE_BOOL, NULL, NULL, second_coil_setter),
};

static int check(int condition, const char* message)
{
    if (condition) {
        printf("  [PASS] %s\n", message);
        return 0;
    }
    printf("  [FAIL] %s\n", message);
    return 1;
}

#if MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED
static uint8_t getter_first, getter_fields[2];
static unsigned getter_calls;
static int fail_at;

static int read_snapshot(uint16_t base, uint16_t offset, MbBitValue *out,
                         uint16_t count, void *ctx)
{
    (void)offset;
    (void)ctx;
    ++getter_calls;
    if (count != 8u || (int)base == fail_at) {
        return -1;
    }
    out->u8 = 0xa4u;
    return 0;
}

static int test_buffered_getters(void)
{
    static MB_TABLE(MbCoilItem, items) = {
        COIL(0, 1, MB_BIT_TYPE_BOOL, &getter_first),
        COIL(1, 1, MB_BIT_TYPE_BITFIELD8, &getter_fields[0], read_snapshot, NULL),
        COIL(2, 8, MB_BIT_TYPE_BITFIELD8, &getter_fields[1], read_snapshot, NULL),
        COIL(65535, 1, MB_BIT_TYPE_BITFIELD8, &getter_fields[0], read_snapshot, NULL)
    };
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[10] = {1, 15, 0, 0, 0, 3, 1, 7};
    uint16_t length = append_crc(frame, 8);
    int failed = 0;
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(items), NULL, 0, NULL, 0);
    if (mbBuildMap(&map, &refs) || mbInit(&mb, 1, g_output, sizeof(g_output), send_response, NULL, NULL)) {
        return 1;
    }
    mbBindMap(&mb, &map);

    getter_calls = 0;
    fail_at = 2;
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 5 && g_tx[1] == 0x8f && g_tx[2] == 4 &&
                    !getter_first && !getter_fields[0] && !getter_fields[1] && getter_calls == 2,
                    "FC15 late getter failure preserves BOOL and both direct bitfields");
    fail_at = -1;
    getter_calls = 0;
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 8 && g_tx[1] == 15 && getter_first == 1 &&
                    getter_fields[0] == 0xa5 && getter_fields[1] == 0xa5 && getter_calls == 2,
                    "FC15 retry preserves seven bits from each getter and reads each field once");
    getter_calls = 0;
    length = make_fc5(frame, 65535, 0);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 8 && g_tx[1] == 5 && getter_fields[0] == 0xa4 && getter_calls == 1,
                    "FC05 partial field at address 65535 preserves the unused high bits");
    frame[1] = MB_FC_WRITE_MULTIPLE_COILS;
    frame[2] = 0;
    frame[3] = 2;
    frame[4] = 0;
    frame[5] = 8;
    frame[6] = 1;
    frame[7] = 0x53;
    length = append_crc(frame, 8);
    fail_at = 2;
    getter_calls = 0;
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 5 && g_tx[2] == 4 && getter_fields[1] == 0xa5 && getter_calls == 1,
                    "full overwrite honors getter failure");
    fail_at = -1;
    getter_calls = 0;
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 8 && g_tx[1] == 15 && getter_fields[1] == 0x53 && getter_calls == 1,
                    "full overwrite takes all eight bits from the request and reads once");
    frame[3] = 9;
    frame[5] = 2;
    frame[7] = 0;
    length = append_crc(frame, 8);
    getter_calls = 0;
    mbProcessFrame(&mb, frame, length);
#if defined(MB_FEATURE_HOLES) && defined(MB_HOLES_WRITE_IGNORE)
    failed |= check(g_tx_len == 8 && g_tx[1] == 15 && getter_fields[1] == 0x24 && getter_calls == 1,
                    "an ignored trailing gap allows the mapped bit to be committed");
#else
    failed |= check(g_tx_len == 5 && g_tx[2] == 2 && getter_fields[1] == 0x53 && getter_calls == 0,
                    "a forbidden trailing gap leaves the mapped bit unchanged");
#endif
    return failed;
}

static int test_buffered_getter_capacity(void)
{
    enum { count = 256, packed_bytes = count / 8 };
    static MbCoilItem items[count];
    static uint8_t values[count];
    uint8_t frame[9 + packed_bytes] = {1, 15, 0, 0, 1, 0, packed_bytes};
    MbTableRefs refs = mbTableRefsInit();
    MbTableMap map;
    MbBase mb;
    const int fits = sizeof(mb.write_transaction_window) >= packed_bytes + count;
    int failed;
    uint16_t i;
    for (i = 0; i < count; ++i) {
        items[i] = (MbCoilItem)COIL(i, 1, MB_BIT_TYPE_BITFIELD8, &values[i], read_snapshot, NULL);
    }
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(items), NULL, 0, NULL, 0);
    if (mbBuildMap(&map, &refs) || mbInit(&mb, 1, g_output, sizeof(g_output), send_response, NULL, NULL)) {
        return 1;
    }
    mbBindMap(&mb, &map);
    fail_at = -1;
    getter_calls = 0;
    memset(frame + 7, 0xff, packed_bytes);
    mbProcessFrame(&mb, frame, append_crc(frame, 7 + packed_bytes));
    failed = check(fits ? (g_tx_len == 8 && g_tx[1] == 15 && getter_calls == count)
                        : (g_tx_len == 5 && g_tx[1] == 0x8f && g_tx[2] == 4),
                   "FC15 accepts a fitting snapshot or reports insufficient space");
    for (i = 0; i < count && values[i] == (fits ? 0xa5 : 0); ++i) {
        /* Check every direct field, including the last one. */
    }
    return failed | check(i == count, "capacity result applies to all 256 direct fields");
}
#endif

/* A descriptor may expose only the first bit of its backing byte. */
static int check_last_address_reads(void)
{
    static uint8_t value = 0xa5u;
    static MB_TABLE(MbCoilItem, coils) = {
        COIL(65535u, 1u, MB_BIT_TYPE_BITFIELD8, &value)
    };
    static MB_TABLE(MbDiscreteInputItem, inputs) = {
        DI(65535u, 1u, MB_BIT_TYPE_BITFIELD8, &value)
    };
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    int failed = 0;
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(coils), NULL, 0u, NULL, 0u);
    mbTableRefsSetDiscreteInputs(&refs, MB_TABLE_ARRAY(inputs), NULL, 0u);
    if (mbBuildMap(&map, &refs) ||
        mbInit(&mb, 1u, g_output, sizeof(g_output), send_response, NULL, NULL)) {
        return check(0, "last-address bit map builds");
    }
    mbBindMap(&mb, &map);
    for (uint8_t fc = 1u; fc <= 2u; ++fc) {
        uint8_t frame[] = {1u, fc, 0xffu, 0xffu, 0u, 1u, 0u, 0u};
        uint16_t length = append_crc(frame, 6u);
        g_tx_len = 0u;
        mbProcessFrame(&mb, frame, length);
        failed |= check(g_tx_len == 6u && g_tx[1] == fc && g_tx[2] == 1u && g_tx[3] == 1u,
                        fc == 1u ? "FC01 partial bitfield at 65535" : "FC02 partial bitfield at 65535");
    }
    return failed;
}

int main(void)
{
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frame[32];
    uint16_t length;
    int failed = 0;
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    const size_t expected_window = (size_t)(2u * MB_MAX_WRITE_REGS_PER_REQ +
                                            2u * MB_LONGEST_TYPE_BYTES - 4u);
#endif

    failed |= check_last_address_reads();
    printf("Write policy %d\n", (int)MB_WRITE_POLICY);
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(g_coils), NULL, 0u, NULL, 0u);
    failed |= check(mbBuildMap(&map, &refs) == 0, "map builds");
    failed |= check(mbInit(&mb, 1u, g_output, (uint16_t)sizeof(g_output), send_response, NULL, &g_state) == 0,
                    "instance initializes");
    mbBindMap(&mb, &map);
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    failed |= check(MB_WRITE_TRANSACTION_REGISTER_WINDOW_BYTES == expected_window &&
                        MB_WRITE_TRANSACTION_WINDOW_BYTES >= expected_window &&
                        sizeof(mb.write_transaction_window) == MB_WRITE_TRANSACTION_WINDOW_BYTES,
                    "buffered policy uses only the fixed compile-time snapshot window");
#endif

    g_direct_value = 0u;
    g_state.callback_value = 0u;
    g_validation_calls = 0u;
    g_apply_calls = 0u;
    g_last_setter_ctx = NULL;
    g_tx_len = 0u;
    length = make_fc16(frame, 0u, 0x1111u, 0x2222u);
    mbProcessFrame(&mb, frame, length);

    failed |= check(g_tx_len >= 3u && g_tx[1] == (uint8_t)(MB_FC_WRITE_MULTIPLE_REGISTERS | 0x80u) &&
                        g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE,
                    "late setter failure returns Illegal Data Value");

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_DIRECT)
    failed |= check(g_direct_value == 0x1111u,
                    "direct policy keeps the earlier applied direct write");
    failed |= check(g_validation_calls == 0u && g_apply_calls == 1u,
                    "direct policy calls the failing setter once in apply mode");
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_direct_value == 0u,
                    "prevalidate policy does not apply an earlier direct write after validation failure");
    failed |= check(g_validation_calls == 1u && g_apply_calls == 0u,
                    "prevalidate policy stops after the failing validation call");
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    failed |= check(g_direct_value == 0u,
                    "buffered policy rolls back the earlier direct write");
    failed |= check(g_validation_calls == 0u && g_apply_calls == 1u,
                    "buffered policy calls the failing setter once in apply mode");
    failed |= check(g_last_setter_ctx == &g_state,
                    "buffered setter keeps the application context address");
#endif
    failed |= check(g_state.callback_value == 0u, "failing setter does not update live callback state");

    g_state.callback_value = 0u;
    g_validation_calls = 0u;
    g_apply_calls = 0u;
    g_tx_len = 0u;
    length = make_fc6(frame, 1u, 0x2222u);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 3u && g_tx[1] == (uint8_t)(MB_FC_WRITE_SINGLE_REGISTER | 0x80u) &&
                        g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE && g_state.callback_value == 0u,
                    "FC6 setter failure returns Illegal Data Value without applying the value");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_validation_calls == 1u && g_apply_calls == 0u,
                    "prevalidate FC6 rejects during validation");
#else
    failed |= check(g_validation_calls == 0u && g_apply_calls == 1u,
                    "single-pass FC6 invokes the setter once");
#endif

    g_validation_calls = 0u;
    g_apply_calls = 0u;
    g_tx_len = 0u;
    length = make_fc6(frame, 1u, 0x6666u);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 2u && g_tx[1] == MB_FC_WRITE_SINGLE_REGISTER &&
                        g_state.callback_value == 0x6666u,
                    "successful FC6 applies the callback value");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_validation_calls == 1u && g_apply_calls == 1u,
                    "prevalidate FC6 invokes validation and apply");
#else
    failed |= check(g_validation_calls == 0u && g_apply_calls == 1u,
                    "single-pass FC6 success invokes the setter once");
#endif

    g_partial_value = UINT32_C(0x11223344);
    g_validation_calls = 0u;
    g_apply_calls = 0u;
    g_tx_len = 0u;
    length = make_fc16(frame, 3u, 0xABCDu, 0x2222u);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 3u && g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE,
                    "failure after partial register RMW returns Illegal Data Value");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_DIRECT)
    failed |= check(g_partial_value == UINT32_C(0xABCD3344),
                    "direct policy keeps layout-aware partial RMW before a late failure");
#else
    failed |= check(g_partial_value == UINT32_C(0x11223344),
                    "atomic policy rolls back layout-aware partial RMW after a late failure");
#endif

    g_direct_coil = 0u;
    g_state.callback_coil = 0u;
    g_bit_validation_calls = 0u;
    g_bit_apply_calls = 0u;
    g_last_bit_setter_ctx = NULL;
    g_tx_len = 0u;
    length = make_fc15(frame, 0x03u);
    mbProcessFrame(&mb, frame, length);

    failed |= check(g_tx_len >= 3u && g_tx[1] == (uint8_t)(MB_FC_WRITE_MULTIPLE_COILS | 0x80u) &&
                        g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE,
                    "late FC15 setter failure returns Illegal Data Value");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_DIRECT)
    failed |= check(g_direct_coil == 1u && g_bit_validation_calls == 0u && g_bit_apply_calls == 1u,
                    "direct FC15 keeps the earlier coil write");
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_direct_coil == 0u && g_bit_validation_calls == 1u && g_bit_apply_calls == 0u,
                    "prevalidate FC15 stops before applying coils");
#else
    failed |= check(g_direct_coil == 0u && g_bit_validation_calls == 0u && g_bit_apply_calls == 1u,
                    "buffered FC15 rolls back the earlier coil write");
    failed |= check(g_last_bit_setter_ctx == &g_state,
                    "buffered bit setter keeps the application context address");
#endif
    failed |= check(g_state.callback_coil == 0u,
                    "failing bit setter leaves live callback state unchanged");

    g_state.callback_coil = 0u;
    g_bit_validation_calls = 0u;
    g_bit_apply_calls = 0u;
    g_tx_len = 0u;
    length = make_fc5(frame, 1u, 0xFF00u);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 3u && g_tx[1] == (uint8_t)(MB_FC_WRITE_SINGLE_COIL | 0x80u) &&
                        g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE && g_state.callback_coil == 0u,
                    "FC5 setter failure returns Illegal Data Value without applying the bit");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_bit_validation_calls == 1u && g_bit_apply_calls == 0u,
                    "prevalidate FC5 rejects during validation");
#else
    failed |= check(g_bit_validation_calls == 0u && g_bit_apply_calls == 1u,
                    "single-pass FC5 invokes the setter once");
#endif

    g_state.callback_coil = 1u;
    g_bit_validation_calls = 0u;
    g_bit_apply_calls = 0u;
    g_tx_len = 0u;
    length = make_fc5(frame, 1u, 0x0000u);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 2u && g_tx[1] == MB_FC_WRITE_SINGLE_COIL &&
                        g_state.callback_coil == 0u,
                    "successful FC5 applies the callback bit");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_bit_validation_calls == 1u && g_bit_apply_calls == 1u,
                    "prevalidate FC5 invokes validation and apply");
#else
    failed |= check(g_bit_validation_calls == 0u && g_bit_apply_calls == 1u,
                    "single-pass FC5 success invokes the setter once");
#endif

    g_state.callback_coil = 1u;
    g_bit_validation_calls = 0u;
    g_bit_apply_calls = 0u;
    g_tx_len = 0u;
    length = make_fc15(frame, 0x01u);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 2u && g_tx[1] == MB_FC_WRITE_MULTIPLE_COILS,
                    "successful FC15 returns a normal response");
    failed |= check(g_direct_coil == 1u && g_state.callback_coil == 0u,
                    "successful FC15 commits direct and callback coils");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_bit_validation_calls == 1u && g_bit_apply_calls == 1u,
                    "prevalidate FC15 uses validation and apply calls");
#else
    failed |= check(g_bit_validation_calls == 0u && g_bit_apply_calls == 1u,
                    "single-pass FC15 uses one apply-mode setter call");
#endif

    g_validation_calls = 0u;
    g_apply_calls = 0u;
    g_last_setter_ctx = NULL;
    g_tx_len = 0u;
    length = make_fc16(frame, 0u, 0x3333u, 0x4444u);
    mbProcessFrame(&mb, frame, length);

    failed |= check(g_tx_len >= 2u && g_tx[1] == MB_FC_WRITE_MULTIPLE_REGISTERS,
                    "successful FC16 returns a normal response");
    failed |= check(g_direct_value == 0x3333u && g_state.callback_value == 0x4444u,
                    "successful request applies direct and callback values");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_DIRECT)
    failed |= check(g_validation_calls == 0u && g_apply_calls == 1u,
                    "direct success uses one setter call");
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    failed |= check(g_validation_calls == 1u && g_apply_calls == 1u,
                    "prevalidate success uses validation and apply calls");
#else
    failed |= check(g_validation_calls == 0u && g_apply_calls == 1u,
                    "buffered success uses one apply-mode setter call");
    failed |= check(g_last_setter_ctx == &g_state,
                    "successful buffered setter keeps the application context");
#endif

    g_direct_value = 0u;
    g_state.callback_value = 0u;
    g_tx_len = 0u;
    length = make_fc16(frame, 0u, 0x7777u, 0x8888u);
    frame[0] = 0u;
    (void)append_crc(frame, (uint16_t)(length - 2u));
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 0u && g_direct_value == 0x7777u &&
                        g_state.callback_value == 0x8888u,
                    "successful broadcast FC16 commits without a response");

    g_direct_value = 0u;
    g_state.callback_value = 0u;
    g_tx_len = 0u;
    length = make_fc16(frame, 0u, 0x9999u, 0x2222u);
    frame[0] = 0u;
    (void)append_crc(frame, (uint16_t)(length - 2u));
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len == 0u && g_state.callback_value == 0u,
                    "failing broadcast FC16 stays silent and does not apply the failing setter");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_DIRECT)
    failed |= check(g_direct_value == 0x9999u,
                    "direct broadcast keeps the write before a late setter failure");
#else
    failed |= check(g_direct_value == 0u,
                    "atomic broadcast policy leaves direct storage unchanged on failure");
#endif


    {
        int fail_index;

        for (fail_index = 0; fail_index < 3; fail_index++) {
            unsigned i;

            for (i = 0u; i < 3u; i++) {
                g_sequence_direct[i] = 0u;
                g_sequence_callback[i] = 0u;
                g_sequence_validation_calls[i] = 0u;
                g_sequence_apply_calls[i] = 0u;
            }
            g_sequence_fail_index = fail_index;
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
            g_sequence_fail_validation = 1u;
            g_sequence_fail_apply = 0u;
#else
            g_sequence_fail_validation = 0u;
            g_sequence_fail_apply = 1u;
#endif
            g_tx_len = 0u;
            length = make_fc16_sequence(frame);
            mbProcessFrame(&mb, frame, length);
            failed |= check(g_tx_len >= 3u && g_tx[1] == (uint8_t)(MB_FC_WRITE_MULTIPLE_REGISTERS | 0x80u) &&
                                g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE,
                            "first/middle/last setter failure returns Illegal Data Value");
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_DIRECT)
            for (i = 0u; i < 3u; i++) {
                uint16_t expected_direct = (i <= (unsigned)fail_index) ? (uint16_t)(0x5100u + 2u * i) : 0u;
                uint16_t expected_callback = (i < (unsigned)fail_index) ? (uint16_t)(0x5101u + 2u * i) : 0u;
                failed |= check(g_sequence_direct[i] == expected_direct &&
                                    g_sequence_callback[i] == expected_callback,
                                "direct policy preserves only writes before the failing setter");
            }
#elif (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
            failed |= check(g_sequence_direct[0] == 0u && g_sequence_direct[1] == 0u &&
                                g_sequence_direct[2] == 0u && g_sequence_apply_calls[0] == 0u &&
                                g_sequence_apply_calls[1] == 0u && g_sequence_apply_calls[2] == 0u,
                            "prevalidate validation failure prevents the apply pass");
#else
            failed |= check(g_sequence_direct[0] == 0u && g_sequence_direct[1] == 0u &&
                                g_sequence_direct[2] == 0u,
                            "buffered failure keeps every direct-storage value unchanged");
            for (i = 0u; i < 3u; i++) {
                uint16_t expected_callback = (i < (unsigned)fail_index) ? (uint16_t)(0x5101u + 2u * i) : 0u;
                failed |= check(g_sequence_callback[i] == expected_callback,
                                "buffered mode does not promise rollback of earlier setter side effects");
            }
#endif
        }
    }

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_PREVALIDATE)
    memset(g_sequence_direct, 0, sizeof(g_sequence_direct));
    memset(g_sequence_callback, 0, sizeof(g_sequence_callback));
    memset(g_sequence_validation_calls, 0, sizeof(g_sequence_validation_calls));
    memset(g_sequence_apply_calls, 0, sizeof(g_sequence_apply_calls));
    g_sequence_fail_index = 1;
    g_sequence_fail_validation = 0u;
    g_sequence_fail_apply = 1u;
    g_tx_len = 0u;
    length = make_fc16_sequence(frame);
    mbProcessFrame(&mb, frame, length);
    failed |= check(g_tx_len >= 3u && g_tx[2] == MB_STATUS_ILLEGAL_DATA_VALUE,
                    "prevalidate apply-time setter failure is reported");
    failed |= check(g_sequence_validation_calls[0] == 1u &&
                        g_sequence_validation_calls[1] == 1u &&
                        g_sequence_validation_calls[2] == 1u,
                    "prevalidate completes validation before the apply-time failure");
    failed |= check(g_sequence_direct[0] == 0x5100u && g_sequence_direct[1] == 0x5102u &&
                        g_sequence_direct[2] == 0u && g_sequence_callback[0] == 0x5101u &&
                        g_sequence_callback[1] == 0u && g_sequence_callback[2] == 0u,
                    "prevalidate apply-time failure keeps already applied effects without rollback");
#endif

#if MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED
    failed |= test_buffered_getters();
    failed |= test_buffered_getter_capacity();
#endif
    printf("%s\n", failed ? "FAIL" : "OK");
    return failed ? 1 : 0;
}
