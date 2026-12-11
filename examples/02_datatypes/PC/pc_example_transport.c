#include "pc_example_transport.h"

#include <stdio.h>
#include <string.h>

void pcExampleCaptureClear(PcExampleCapture* capture)
{
    if (capture) {
        capture->length = 0u;
    }
}

void pcExampleCaptureStore(PcExampleCapture* capture, const uint8_t* data, uint16_t length)
{
    if (!capture) {
        return;
    }
    if (!data) {
        capture->length = 0u;
        return;
    }
    if (length > (uint16_t)sizeof(capture->data)) {
        length = (uint16_t)sizeof(capture->data);
    }
    memcpy(capture->data, data, length);
    capture->length = length;
}

uint16_t pcExampleAppendCrc(uint8_t* frame, uint16_t len_without_crc)
{
    uint16_t crc = mbCalculateCrc(frame, len_without_crc);

    frame[len_without_crc] = (uint8_t)(crc & 0xFFu);
    frame[len_without_crc + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    return (uint16_t)(len_without_crc + 2u);
}

uint16_t pcExampleMakeReadHolding(uint8_t slave, uint16_t addr, uint16_t count, uint8_t* frame)
{
    frame[0] = slave;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(count >> 8);
    frame[5] = (uint8_t)(count & 0xFFu);
    return pcExampleAppendCrc(frame, 6u);
}

uint16_t pcExampleMakeReadBits(uint8_t slave, uint8_t function_code, uint16_t addr, uint16_t count, uint8_t* frame)
{
    frame[0] = slave;
    frame[1] = function_code;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(count >> 8);
    frame[5] = (uint8_t)(count & 0xFFu);
    return pcExampleAppendCrc(frame, 6u);
}

uint16_t pcExampleMakeWriteSingleRegister(uint8_t slave, uint16_t addr, uint16_t value, uint8_t* frame)
{
    frame[0] = slave;
    frame[1] = MB_FC_WRITE_SINGLE_REGISTER;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(value >> 8);
    frame[5] = (uint8_t)(value & 0xFFu);
    return pcExampleAppendCrc(frame, 6u);
}

uint16_t pcExampleMakeWriteSingleCoil(uint8_t slave, uint16_t addr, uint8_t value, uint8_t* frame)
{
    frame[0] = slave;
    frame[1] = MB_FC_WRITE_SINGLE_COIL;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = value ? 0xFFu : 0x00u;
    frame[5] = 0x00u;
    return pcExampleAppendCrc(frame, 6u);
}

uint16_t pcExampleMakeWriteMultipleRegisters(uint8_t slave,
                                             uint16_t addr,
                                             uint16_t count,
                                             const uint8_t* payload,
                                             uint8_t* frame)
{
    uint16_t payload_len = (uint16_t)(count * 2u);

    frame[0] = slave;
    frame[1] = MB_FC_WRITE_MULTIPLE_REGISTERS;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(count >> 8);
    frame[5] = (uint8_t)(count & 0xFFu);
    frame[6] = (uint8_t)payload_len;
    if (payload && payload_len != 0u) {
        memcpy(&frame[7], payload, payload_len);
    }
    return pcExampleAppendCrc(frame, (uint16_t)(7u + payload_len));
}

void pcExampleRunRequest(MbBase* mb, uint8_t* frame, uint16_t len, PcExampleCapture* capture)
{
    pcExampleCaptureClear(capture);
    mbProcessFrame(mb, frame, len);
}

void pcExampleDumpRawFrame(const char* label, const uint8_t* data, uint16_t length)
{
    printf("%s", label ? label : "");
    if (!data || length == 0u) {
        printf("<none>\n");
        return;
    }
    for (uint16_t i = 0u; i < length; i++) {
        printf("%s%02X", (i == 0u) ? "" : " ", data[i]);
    }
    printf("\n");
}

void pcExampleDumpFrame(const char* label, const PcExampleCapture* capture)
{
    if (!capture) {
        pcExampleDumpRawFrame(label, NULL, 0u);
        return;
    }
    pcExampleDumpRawFrame(label, capture->data, capture->length);
}

int pcExampleFrameEquals(const PcExampleCapture* capture,
                         const uint8_t* expected_without_crc,
                         uint16_t expected_len_without_crc)
{
    uint8_t frame[PC_EXAMPLE_CAPTURE_BYTES];
    uint16_t expected_len;

    if (!capture || !expected_without_crc ||
        expected_len_without_crc > (uint16_t)(sizeof(frame) - 2u)) {
        return 0;
    }

    memcpy(frame, expected_without_crc, expected_len_without_crc);
    expected_len = pcExampleAppendCrc(frame, expected_len_without_crc);

    return (capture->length == expected_len &&
            memcmp(capture->data, frame, expected_len) == 0) ? 1 : 0;
}
