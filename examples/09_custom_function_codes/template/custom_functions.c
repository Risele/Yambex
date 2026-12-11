#include "custom_functions.h"

#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)

#define EXAMPLE_FILE_REFERENCE_TYPE 0x06u
#define EXAMPLE_FC20_REQUEST_PAYLOAD_LENGTH 8u
#define EXAMPLE_FC20_MAX_WORDS 124u

/* Safe placeholder storage. Replace this function with application access.
 * This example exposes file 1, records 0..7 as eight single words. */
uint8_t exampleReadFileWord(uint16_t file_number,
                            uint16_t record_number,
                            uint16_t word_offset,
                            uint16_t* value)
{
    static const uint16_t example_file[] = {
        0x1000u, 0x1001u, 0x1002u, 0x1003u,
        0x1004u, 0x1005u, 0x1006u, 0x1007u,
    };
    uint16_t index;

    if (!value || file_number != 1u ||
        record_number > (uint16_t)(sizeof(example_file) / sizeof(example_file[0])) ||
        word_offset > (uint16_t)(sizeof(example_file) / sizeof(example_file[0])) ||
        record_number + word_offset >=
            (uint16_t)(sizeof(example_file) / sizeof(example_file[0]))) {
        return MB_STATUS_ILLEGAL_DATA_ADDRESS;
    }

    index = (uint16_t)(record_number + word_offset);
    *value = example_file[index];
    return MB_STATUS_OK;
}

/* FC20 skeleton for one file-record subrequest.
 *
 * Request payload after FC20:
 *   byte_count, reference_type, file_number, record_number, record_length
 *
 * Supporting several subrequests requires retaining their metadata before
 * mbCustomResponseBegin(), because request reads close at that point. This
 * small embedded example deliberately accepts exactly one subrequest. */
static uint8_t read_file_record(MbCustomFunctionContext* request, void* ctx)
{
    uint8_t byte_count;
    uint8_t reference_type;
    uint16_t file_number;
    uint16_t record_number;
    uint16_t record_length;
    uint16_t i;

    (void)ctx;
    if (mbCustomRequestReadU8(request, 0u, &byte_count) != 0 ||
        mbCustomRequestReadU8(request, 1u, &reference_type) != 0 ||
        mbCustomRequestReadU16(request, 2u, &file_number) != 0 ||
        mbCustomRequestReadU16(request, 4u, &record_number) != 0 ||
        mbCustomRequestReadU16(request, 6u, &record_length) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    if (byte_count != 7u || reference_type != EXAMPLE_FILE_REFERENCE_TYPE ||
        record_length == 0u || record_length > EXAMPLE_FC20_MAX_WORDS) {
        return MB_STATUS_ILLEGAL_DATA_VALUE;
    }

    if (mbCustomResponseBegin(request) != 0 ||
        mbCustomResponseWriteU8(request,
                                (uint8_t)(2u + 2u * record_length)) != 0 ||
        mbCustomResponseWriteU8(request,
                                (uint8_t)(1u + 2u * record_length)) != 0 ||
        mbCustomResponseWriteU8(request, EXAMPLE_FILE_REFERENCE_TYPE) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }

    for (i = 0u; i < record_length; i++) {
        uint16_t value;
        uint8_t status = exampleReadFileWord(file_number,
                                             record_number,
                                             i,
                                             &value);
        if (status != MB_STATUS_OK) {
            return status;
        }
        if (mbCustomResponseWriteU16(request, value) != 0) {
            return MB_STATUS_SLAVE_DEVICE_FAILURE;
        }
    }
    return MB_STATUS_OK;
}

/* Minimal user-defined command: read a 16-bit command and echo it. */
static uint8_t vendor_command(MbCustomFunctionContext* request, void* ctx)
{
    uint16_t command;

    (void)ctx;
    if (mbCustomRequestReadU16(request, 0u, &command) != 0 ||
        mbCustomResponseBegin(request) != 0 ||
        mbCustomResponseWriteU16(request, command) != 0) {
        return MB_STATUS_SLAVE_DEVICE_FAILURE;
    }
    return MB_STATUS_OK;
}

static MB_TABLE_PRE MbCustomFunctionItem custom_functions[] MB_TABLE_POST = {
    MB_CUSTOM_FUNCTION(MB_FC_READ_FILE_RECORD,
                       EXAMPLE_FC20_REQUEST_PAYLOAD_LENGTH,
                       EXAMPLE_FC20_REQUEST_PAYLOAD_LENGTH,
                       read_file_record,
                       NULL),
    MB_CUSTOM_FUNCTION(65u, 2u, 2u, vendor_command, NULL),
};

int8_t exampleCustomFunctionsBind(MbBase* mb)
{
    return mbBindCustomFunctions(mb, MB_TABLE_ARRAY(custom_functions));
}

#endif /* MB_FEATURE_CUSTOM_FUNCTIONS */
