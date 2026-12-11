#include "pc_master_side.h"

#include <stdio.h>
#include <string.h>

void pcMasterCaptureClear(PcMasterCapture* capture)
{
    if (capture) {
        capture->length = 0u;
    }
}

void pcMasterCaptureStore(PcMasterCapture* capture, const uint8_t* data, uint16_t length)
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

uint16_t pcMasterAppendCrc(uint8_t* frame, uint16_t len_without_crc)
{
    uint16_t crc = mbCalculateCrc(frame, len_without_crc);

    frame[len_without_crc] = (uint8_t)(crc & 0xFFu);
    frame[len_without_crc + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    return (uint16_t)(len_without_crc + 2u);
}

uint16_t pcMasterMakeReadHolding(uint8_t slave, uint16_t addr, uint16_t count, uint8_t* frame)
{
    frame[0] = slave;
    frame[1] = MB_FC_READ_HOLDING_REGISTERS;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(count >> 8);
    frame[5] = (uint8_t)(count & 0xFFu);
    return pcMasterAppendCrc(frame, 6u);
}

uint16_t pcMasterMakeWriteSingleRegister(uint8_t slave, uint16_t addr, uint16_t value, uint8_t* frame)
{
    frame[0] = slave;
    frame[1] = MB_FC_WRITE_SINGLE_REGISTER;
    frame[2] = (uint8_t)(addr >> 8);
    frame[3] = (uint8_t)(addr & 0xFFu);
    frame[4] = (uint8_t)(value >> 8);
    frame[5] = (uint8_t)(value & 0xFFu);
    return pcMasterAppendCrc(frame, 6u);
}

uint16_t pcMasterMakeWriteMultipleRegisters(uint8_t slave,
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
    if (payload && payload_len > 0u) {
        memcpy(&frame[7], payload, payload_len);
    }
    return pcMasterAppendCrc(frame, (uint16_t)(7u + payload_len));
}

void pcMasterRunRequest(MbBase* mb, uint8_t* frame, uint16_t len, PcMasterCapture* capture)
{
    pcMasterCaptureClear(capture);
    mbProcessFrame(mb, frame, len);
}

void pcMasterRouteRequest(MbBase* mb, uint8_t* frame, uint16_t len)
{
    mbProcessFrame(mb, frame, len);
}

void pcMasterDumpFrame(const char* label, const PcMasterCapture* capture)
{
    uint16_t i;

    printf("%s", label ? label : "");
    if (!capture || capture->length == 0u) {
        printf("<none>\n");
        return;
    }
    for (i = 0u; i < capture->length; i++) {
        printf("%s%02X", (i == 0u) ? "" : " ", capture->data[i]);
    }
    printf("\n");
}

int pcMasterFrameEquals(const PcMasterCapture* capture,
                        const uint8_t* expected_without_crc,
                        uint16_t expected_len_without_crc)
{
    uint8_t frame[PC_MASTER_CAPTURE_BYTES];
    uint16_t expected_len;

    if (!capture || !expected_without_crc ||
        expected_len_without_crc > (uint16_t)(sizeof(frame) - 2u)) {
        return 0;
    }

    memcpy(frame, expected_without_crc, expected_len_without_crc);
    expected_len = pcMasterAppendCrc(frame, expected_len_without_crc);

    return (capture->length == expected_len &&
            memcmp(capture->data, frame, expected_len) == 0) ? 1 : 0;
}

int pcMasterExpectFrame(const char* label,
                        const PcMasterCapture* capture,
                        const uint8_t* expected_without_crc,
                        uint16_t expected_len_without_crc)
{
    if (!pcMasterFrameEquals(capture, expected_without_crc, expected_len_without_crc)) {
        printf("%s: FAIL\n", label ? label : "frame");
        return 1;
    }

    printf("%s: OK\n", label ? label : "frame");
    return 0;
}
