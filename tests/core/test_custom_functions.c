#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "yambex.h"
#include "custom_functions.h"

static unsigned g_failures;
static unsigned g_handler_calls;
static unsigned g_broadcast_calls;
static unsigned g_pre_calls;
static unsigned g_post_calls;
static unsigned g_order;
static unsigned g_handler_order;
static uint8_t g_capture[300];
static uint16_t g_capture_length;

static void check(int condition, const char* message)
{
    if (condition) {
        printf("  [PASS] %s\n", message);
    } else {
        printf("  [FAIL] %s\n", message);
        g_failures++;
    }
}

static MbSendStatus capture_send(const uint8_t* data, uint16_t length, void* ctx)
{
    (void)ctx;
    if (length <= (uint16_t)sizeof(g_capture)) {
        memcpy(g_capture, data, length);
        g_capture_length = length;
        return MB_SEND_OK;
    }
    return MB_SEND_FAILED;
}

static uint16_t append_crc(uint8_t* frame, uint16_t length)
{
    uint16_t crc = mbCalculateCrc(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[(uint16_t)(length + 1u)] = (uint8_t)(crc >> 8);
    return (uint16_t)(length + 2u);
}

static uint16_t make_rtu(uint8_t* frame,
                         uint8_t address,
                         uint8_t fc,
                         const uint8_t* payload,
                         uint8_t payload_length)
{
    frame[0] = address;
    frame[1] = fc;
    if (payload_length != 0u) {
        memcpy(&frame[2], payload, payload_length);
    }
    return append_crc(frame, (uint16_t)(2u + payload_length));
}

static uint16_t make_tcp(uint8_t* frame,
                         uint16_t transaction_id,
                         uint8_t unit_id,
                         uint8_t fc,
                         const uint8_t* payload,
                         uint8_t payload_length)
{
    uint16_t mbap_length = (uint16_t)(2u + payload_length);
    frame[0] = (uint8_t)(transaction_id >> 8);
    frame[1] = (uint8_t)(transaction_id & 0xFFu);
    frame[2] = 0u;
    frame[3] = 0u;
    frame[4] = (uint8_t)(mbap_length >> 8);
    frame[5] = (uint8_t)(mbap_length & 0xFFu);
    frame[6] = unit_id;
    frame[7] = fc;
    if (payload_length != 0u) {
        memcpy(&frame[8], payload, payload_length);
    }
    return (uint16_t)(8u + payload_length);
}

static uint8_t echo_handler(MbCustomFunctionContext* request, void* ctx)
{
    uint8_t first = 0u;
    uint16_t second = 0u;
    uint8_t span[3];

    check(ctx == (void*)0x1234, "Handler receives descriptor context");
    check(mbCustomFunctionCode(request) == MB_FC_READ_FILE_RECORD,
          "Handler sees the bound standard function code");
    check(mbCustomRequestLength(request) == 3u,
          "Handler sees request payload length without transport bytes");
    check(mbCustomRequestReadU8(request, 0u, &first) == 0 && first == 0xAAu,
          "Checked request read_u8 reads payload");
    check(mbCustomRequestReadU16(request, 1u, &second) == 0 && second == 0x1234u,
          "Checked request read_u16 uses Modbus byte order");
    check(mbCustomRequestReadSpan(request, 0u, span, 3u) == 0 &&
          span[0] == 0xAAu && span[1] == 0x12u && span[2] == 0x34u,
          "Checked request read_span reads the full payload");
    check(g_pre_calls == 1u && g_order == 1u,
          "Pre-request hook runs before custom handler");
    g_handler_order = ++g_order;
    g_handler_calls++;

    if (mbCustomResponseBegin(request) != 0 ||
        mbCustomResponseWriteU8(request, first) != 0 ||
        mbCustomResponseWriteU16(request, second) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    return MB_STATUS_OK;
}

static uint8_t exception_handler(MbCustomFunctionContext* request, void* ctx)
{
    (void)request;
    (void)ctx;
    g_handler_calls++;
    return MB_STATUS_ILLEGAL_DATA_ADDRESS;
}

static uint8_t broadcast_handler(MbCustomFunctionContext* request, void* ctx)
{
    uint8_t value = 0u;
    (void)ctx;
    g_broadcast_calls++;
    if (!mbCustomIsBroadcast(request) ||
        mbCustomRequestReadU8(request, 0u, &value) != 0 || value != 0x5Au) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    return MB_STATUS_OK;
}

static uint8_t empty_handler(MbCustomFunctionContext* request, void* ctx)
{
    (void)request;
    (void)ctx;
    return MB_STATUS_OK;
}

static uint8_t invalid_result_handler(MbCustomFunctionContext* request, void* ctx)
{
    (void)request;
    (void)ctx;
    return 0xFEu;
}

static uint8_t overflow_handler(MbCustomFunctionContext* request, void* ctx)
{
    uint8_t bytes[16] = {0};
    (void)ctx;
    (void)mbCustomResponseBegin(request);
    (void)mbCustomResponseWriteSpan(request, bytes, (uint16_t)sizeof(bytes));
    return MB_STATUS_OK;
}

static uint8_t phase_error_handler(MbCustomFunctionContext* request, void* ctx)
{
    uint8_t value;
    (void)ctx;
    if (mbCustomResponseBegin(request) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    check(mbCustomRequestReadU8(request, 0u, &value) != 0,
          "Request reads are rejected after response phase begins");
    return MB_STATUS_OK;
}

static MB_TABLE_PRE MbCustomFunctionItem g_functions[] MB_TABLE_POST = {
    MB_CUSTOM_FUNCTION(MB_FC_READ_FILE_RECORD, 3u, 3u, echo_handler, (void*)0x1234),
    MB_CUSTOM_FUNCTION(MB_FC_ENCAPSULATED_INTERFACE_TRANSPORT, 0u, 0u,
                       exception_handler, NULL),
    MB_CUSTOM_FUNCTION_BROADCAST(65u, 1u, 1u, broadcast_handler, NULL),
    MB_CUSTOM_FUNCTION(66u, 0u, 0u, empty_handler, NULL),
    MB_CUSTOM_FUNCTION(67u, 0u, 0u, invalid_result_handler, NULL),
    MB_CUSTOM_FUNCTION(68u, 0u, 0u, overflow_handler, NULL),
    MB_CUSTOM_FUNCTION(69u, 1u, 1u, phase_error_handler, NULL),
};

static uint8_t pre_hook(MbBase* mb, const MbValidationResult* request, void* ctx)
{
    (void)mb;
    (void)request;
    (void)ctx;
    g_pre_calls++;
    g_order++;
    return MB_STATUS_OK;
}

static void post_hook(MbBase* mb, const MbValidationResult* request, void* ctx)
{
    (void)mb;
    (void)request;
    (void)ctx;
    g_post_calls++;
    g_order++;
}

static void reset_observation(void)
{
    g_capture_length = 0u;
    g_handler_calls = 0u;
    g_broadcast_calls = 0u;
    g_pre_calls = 0u;
    g_post_calls = 0u;
    g_order = 0u;
    g_handler_order = 0u;
}

static void setup_mb(MbBase* mb, uint8_t* output, uint16_t output_size)
{
    memset(mb, 0, sizeof(*mb));
    check(mbInit(mb, 1u, output, output_size, capture_send, NULL, NULL) == 0,
          "Custom-function MbBase initializes");
    check(mbBindCustomFunctions(mb, MB_TABLE_ARRAY(g_functions)) == 0,
          "Sorted custom-function table binds");
    check(mbSetPreRequestHook(mb, pre_hook, NULL) == 0 &&
          mbSetPostRequestHook(mb, post_hook, NULL) == 0,
          "Request hooks bind for custom pipeline test");
}

static int is_rtu_exception(uint8_t fc, uint8_t status)
{
    return g_capture_length == 5u && g_capture[0] == 1u &&
           g_capture[1] == (uint8_t)(fc | 0x80u) && g_capture[2] == status &&
           mbCalculateCrc(g_capture, g_capture_length) == 0u;
}

static void test_binding_validation(void)
{
    MbBase mb;
    uint8_t output[64];
    MbCustomFunctionItem bad[2];

    memset(&mb, 0, sizeof(mb));
    check(mbInit(&mb, 1u, output, sizeof(output), capture_send, NULL, NULL) == 0,
          "Binding-validation MbBase initializes");
    check(mbBindCustomFunctions(&mb, NULL, 0u) == 0,
          "NULL, zero unbinds the custom table");
    check(mbBindCustomFunctions(&mb, g_functions, 0u) != 0 &&
          mbBindCustomFunctions(&mb, NULL, 1u) != 0,
          "Binding rejects pointer/count mismatch");
    check(mbBindCustomFunctions(&mb, g_functions, 128u) != 0,
          "Binding rejects impossible table count");

    bad[0] = g_functions[0];
    bad[0].function_code = MB_FC_READ_HOLDING_REGISTERS;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0,
          "Binding rejects built-in FC even when profiles may prune its category");
    bad[0] = g_functions[0];
    bad[0].function_code = 0u;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0,
          "Binding rejects FC outside request range");
    bad[0] = g_functions[0];
    bad[0].handler = NULL;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0,
          "Binding rejects NULL handler");
    bad[0] = g_functions[0];
    bad[0].min_request_length = 4u;
    bad[0].max_request_length = 3u;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0,
          "Binding rejects inverted payload bounds");
    bad[0] = g_functions[0];
    bad[0].max_request_length = 253u;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0,
          "Binding rejects payload bounds above the Modbus PDU maximum");
    bad[0] = g_functions[0];
    bad[0].flags = 0x80u;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0,
          "Binding rejects unknown flags");

    bad[0] = g_functions[1];
    bad[1] = g_functions[0];
    check(mbBindCustomFunctions(&mb, bad, 2u) != 0,
          "Binding rejects unsorted table");
    bad[0] = g_functions[0];
    bad[1] = g_functions[0];
    check(mbBindCustomFunctions(&mb, bad, 2u) != 0,
          "Binding rejects duplicate FC");
    check(mbBindCustomFunctions(&mb, MB_TABLE_ARRAY(g_functions)) == 0,
          "Valid table can be rebound after validation failures");
    bad[0] = g_functions[0];
    bad[0].handler = NULL;
    check(mbBindCustomFunctions(&mb, bad, 1u) != 0 &&
          mb.custom_functions == g_functions &&
          mb.custom_function_count == MB_TABLE_ARRAY_COUNT(g_functions),
          "Failed validation preserves the previously bound table");
}

static void test_rtu_and_shared_buffer(void)
{
    MbBase mb;
    uint8_t shared[64];
    const uint8_t payload[] = {0xAAu, 0x12u, 0x34u};
    uint16_t length;
    MbProcessResult result;
    MbStats stats;

    setup_mb(&mb, shared, sizeof(shared));
    reset_observation();
    mbResetStatistics(&mb);
    length = make_rtu(shared, 1u, MB_FC_READ_FILE_RECORD,
                      payload, (uint8_t)sizeof(payload));
    result = mbProcessFrame(&mb, shared, length);
    mbGetStatistics(&mb, &stats);

    check(g_capture_length == 7u && g_capture[0] == 1u &&
          g_capture[1] == MB_FC_READ_FILE_RECORD &&
          g_capture[2] == 0xAAu && g_capture[3] == 0x12u &&
          g_capture[4] == 0x34u &&
          mbCalculateCrc(g_capture, g_capture_length) == 0u,
          "Standard FC20 handler builds a valid RTU envelope in shared buffer");
    check(result.outcome == MB_PROCESS_RESPONSE_ACCEPTED &&
          result.application_success == 1u && result.response_length == 7u,
          "Custom RTU success preserves MbProcessResult contract");
    check(g_pre_calls == 1u && g_handler_order == 2u &&
          g_post_calls == 1u && g_order == 3u,
          "Pre/handler/post ordering matches built-in pipeline");
    check(stats.custom_function_requests == 1u,
          "Statistics use one aggregate custom-function counter");
}

static void test_exception_and_lengths(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t frame[64];
    uint16_t length;
    MbProcessResult result;

    setup_mb(&mb, output, sizeof(output));
    reset_observation();
    length = make_rtu(frame, 1u, MB_FC_ENCAPSULATED_INTERFACE_TRANSPORT,
                      NULL, 0u);
    result = mbProcessFrame(&mb, frame, length);
    check(is_rtu_exception(MB_FC_ENCAPSULATED_INTERFACE_TRANSPORT,
                           MB_STATUS_ILLEGAL_DATA_ADDRESS) &&
          result.exception_code == MB_STATUS_ILLEGAL_DATA_ADDRESS &&
          result.application_success == 0u,
          "Handler exception becomes a normal Modbus exception response");

    reset_observation();
    length = make_rtu(frame, 1u, MB_FC_READ_FILE_RECORD,
                      (const uint8_t*)"xx", 2u);
    result = mbProcessFrame(&mb, frame, length);
    check(is_rtu_exception(MB_FC_READ_FILE_RECORD, MB_STATUS_ILLEGAL_DATA_VALUE) &&
          g_handler_calls == 0u && result.exception_code == MB_STATUS_ILLEGAL_DATA_VALUE,
          "Payload length is checked before handler invocation");

    reset_observation();
    length = make_rtu(frame, 1u, 67u, NULL, 0u);
    result = mbProcessFrame(&mb, frame, length);
    check(is_rtu_exception(67u, MB_STATUS_SLAVE_DEVICE_FAILURE) &&
          result.exception_code == MB_STATUS_SLAVE_DEVICE_FAILURE,
          "Invalid handler result is normalized to Slave Device Failure");
}

static void test_broadcast_policy(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t frame[64];
    const uint8_t value = 0x5Au;
    const uint8_t fc20_payload[] = {0xAAu, 0x12u, 0x34u};
    MbProcessResult result;
    uint16_t length;

    setup_mb(&mb, output, sizeof(output));
    reset_observation();
    length = make_rtu(frame, 0u, MB_FC_READ_FILE_RECORD,
                      fc20_payload, (uint8_t)sizeof(fc20_payload));
    result = mbProcessFrame(&mb, frame, length);
    check(g_handler_calls == 0u && g_capture_length == 0u &&
          result.outcome == MB_PROCESS_BROADCAST_REJECTED,
          "RTU broadcast is denied unless descriptor opts in");

    reset_observation();
    length = make_rtu(frame, 0u, 65u, &value, 1u);
    result = mbProcessFrame(&mb, frame, length);
    check(g_broadcast_calls == 1u && g_capture_length == 0u &&
          result.outcome == MB_PROCESS_BROADCAST_APPLIED &&
          result.application_success == 1u && !result.send_attempted,
          "Opted-in broadcast runs handler but never sends a response");
}

static void test_empty_phase_errors_and_capacity(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t tiny_output[12];
    uint8_t frame[64];
    uint16_t length;
    MbProcessResult result;
    uint8_t payload = 0x11u;

    setup_mb(&mb, output, sizeof(output));
    reset_observation();
    length = make_rtu(frame, 1u, 66u, NULL, 0u);
    result = mbProcessFrame(&mb, frame, length);
    check(g_capture_length == 4u && g_capture[1] == 66u &&
          result.application_success == 1u,
          "Successful empty handler gets an empty response PDU automatically");

    reset_observation();
    length = make_rtu(frame, 1u, 69u, &payload, 1u);
    result = mbProcessFrame(&mb, frame, length);
    check(is_rtu_exception(69u, MB_STATUS_SLAVE_DEVICE_FAILURE) &&
          result.application_success == 0u,
          "Read-after-response phase error cannot be ignored by handler");

    setup_mb(&mb, tiny_output, sizeof(tiny_output));
    reset_observation();
    length = make_rtu(frame, 1u, 68u, NULL, 0u);
    result = mbProcessFrame(&mb, frame, length);
    check(is_rtu_exception(68u, MB_STATUS_SLAVE_DEVICE_FAILURE) &&
          result.application_success == 0u,
          "Response writer overflow becomes Slave Device Failure");
}

static void test_tcp(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t frame[64];
    const uint8_t payload[] = {0xAAu, 0x12u, 0x34u};
    uint16_t length;
    MbProcessResult result;

    setup_mb(&mb, output, sizeof(output));
    check(mbSetProtocolMode(&mb, MB_MODE_TCP) == 0,
          "TCP mode can be selected for custom handler");
    reset_observation();
    length = make_tcp(frame, 0x4567u, 1u, MB_FC_READ_FILE_RECORD,
                      payload, (uint8_t)sizeof(payload));
    result = mbProcessFrame(&mb, frame, length);
    check(g_capture_length == 11u && g_capture[0] == 0x45u &&
          g_capture[1] == 0x67u && g_capture[4] == 0u &&
          g_capture[5] == 5u && g_capture[6] == 1u &&
          g_capture[7] == MB_FC_READ_FILE_RECORD &&
          memcmp(&g_capture[8], payload, sizeof(payload)) == 0,
          "Same handler builds correct TCP MBAP and payload");
    check(result.outcome == MB_PROCESS_RESPONSE_ACCEPTED &&
          result.application_success == 1u && result.response_length == 11u,
          "Custom TCP response preserves MbProcessResult contract");
}

static void test_service_state_gate(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t frame[64];
    const uint8_t payload[] = {0xAAu, 0x12u, 0x34u};
    uint16_t length;
    MbProcessResult result;

    setup_mb(&mb, output, sizeof(output));
    check(mbSetServiceState(&mb, MB_SERVICE_STATE_BUSY) == 0,
          "Service-state gate can be enabled for custom handler");
    reset_observation();
    length = make_rtu(frame, 1u, MB_FC_READ_FILE_RECORD,
                      payload, (uint8_t)sizeof(payload));
    result = mbProcessFrame(&mb, frame, length);
    check(g_handler_calls == 0u &&
          is_rtu_exception(MB_FC_READ_FILE_RECORD, MB_STATUS_SLAVE_DEVICE_BUSY) &&
          result.exception_code == MB_STATUS_SLAVE_DEVICE_BUSY,
          "Service-state gate stops custom dispatch with the normal exception");
    check(g_pre_calls == 1u && g_post_calls == 1u,
          "Custom request hooks remain balanced around service-state rejection");
}

typedef struct {
    const uint8_t* data;
    uint16_t length;
} ReaderFrame;

static int8_t read_frame(uint16_t offset, uint8_t* dst, uint16_t length, void* ctx)
{
    ReaderFrame* frame = (ReaderFrame*)ctx;
    if (!frame || !dst || offset > frame->length ||
        length > (uint16_t)(frame->length - offset)) {
        return -1;
    }
    memcpy(dst, &frame->data[offset], length);
    return 0;
}

static void test_frame_reader(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t frame[64];
    const uint8_t payload[] = {0xAAu, 0x12u, 0x34u};
    ReaderFrame reader;
    uint16_t length;
    MbProcessResult result;

    setup_mb(&mb, output, sizeof(output));
    reset_observation();
    length = make_rtu(frame, 1u, MB_FC_READ_FILE_RECORD,
                      payload, (uint8_t)sizeof(payload));
    reader.data = frame;
    reader.length = length;
    result = mbProcessFrameFromReader(&mb, length, read_frame, &reader);
    check(g_capture_length == 7u && g_capture[1] == MB_FC_READ_FILE_RECORD &&
          memcmp(&g_capture[2], payload, sizeof(payload)) == 0 &&
          result.application_success == 1u,
          "Same handler reads request through frame-reader backend");
}

static void test_instance_specific_tables(void)
{
    MbBase first;
    MbBase second;
    uint8_t first_output[32];
    uint8_t second_output[32];
    uint8_t frame[16];
    uint16_t length;
    MbProcessResult result;

    check(mbInit(&first, 1u, first_output, sizeof(first_output),
                 capture_send, NULL, NULL) == 0 &&
          mbInit(&second, 1u, second_output, sizeof(second_output),
                 capture_send, NULL, NULL) == 0,
          "Two MbBase instances initialize independently");
    check(mbBindCustomFunctions(&first, MB_TABLE_ARRAY(g_functions)) == 0,
          "Custom table binds only to selected instance");
    reset_observation();
    length = make_rtu(frame, 1u, 66u, NULL, 0u);
    result = mbProcessFrame(&second, frame, length);
    check(result.validation_status == MB_VAL_UNSUPPORTED_FC &&
          is_rtu_exception(66u, MB_STATUS_ILLEGAL_FUNCTION),
          "Unbound MbBase still rejects the same FC as unsupported");
}

static void test_copyable_fc20_template(void)
{
    MbBase mb;
    uint8_t output[64];
    uint8_t frame[32];
    const uint8_t payload[] = {
        7u, 6u,       /* byte count, reference type */
        0u, 1u,       /* file 1 */
        0u, 1u,       /* record 1 */
        0u, 2u,       /* two words */
    };
    uint16_t length;
    MbProcessResult result;

    setup_mb(&mb, output, sizeof(output));
    check(exampleCustomFunctionsBind(&mb) == 0,
          "Copyable custom_functions.c table binds");
    reset_observation();
    length = make_rtu(frame, 1u, MB_FC_READ_FILE_RECORD,
                      payload, (uint8_t)sizeof(payload));
    result = mbProcessFrame(&mb, frame, length);
    check(g_capture_length == 11u &&
          g_capture[0] == 1u &&
          g_capture[1] == MB_FC_READ_FILE_RECORD &&
          g_capture[2] == 6u &&
          g_capture[3] == 5u &&
          g_capture[4] == 6u &&
          g_capture[5] == 0x10u && g_capture[6] == 0x01u &&
          g_capture[7] == 0x10u && g_capture[8] == 0x02u &&
          mbCalculateCrc(g_capture, g_capture_length) == 0u,
          "Copyable FC20 template returns two file-record words");
    check(result.outcome == MB_PROCESS_RESPONSE_ACCEPTED &&
          result.application_success == 1u,
          "Copyable FC20 template preserves process result");
}

int main(void)
{
    printf("Custom function-code tests\n");
    test_binding_validation();
    test_rtu_and_shared_buffer();
    test_exception_and_lengths();
    test_broadcast_policy();
    test_empty_phase_errors_and_capacity();
    test_tcp();
    test_service_state_gate();
    test_frame_reader();
    test_instance_specific_tables();
    test_copyable_fc20_template();
    printf("Custom function-code tests: %u failure(s)\n", g_failures);
    return g_failures == 0u ? 0 : 1;
}
