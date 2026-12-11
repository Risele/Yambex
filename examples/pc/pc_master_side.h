#ifndef EXAMPLES_PC_MASTER_SIDE_H
#define EXAMPLES_PC_MASTER_SIDE_H

#include <stdint.h>

#include "yambex.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PC_MASTER_CAPTURE_BYTES = 256u
};

typedef struct {
    uint8_t data[PC_MASTER_CAPTURE_BYTES];
    uint16_t length;
} PcMasterCapture;

void pcMasterCaptureClear(PcMasterCapture* capture);
void pcMasterCaptureStore(PcMasterCapture* capture, const uint8_t* data, uint16_t length);

uint16_t pcMasterAppendCrc(uint8_t* frame, uint16_t len_without_crc);
uint16_t pcMasterMakeReadHolding(uint8_t slave, uint16_t addr, uint16_t count, uint8_t* frame);
uint16_t pcMasterMakeWriteSingleRegister(uint8_t slave, uint16_t addr, uint16_t value, uint8_t* frame);
uint16_t pcMasterMakeWriteMultipleRegisters(uint8_t slave,
                                            uint16_t addr,
                                            uint16_t count,
                                            const uint8_t* payload,
                                            uint8_t* frame);

void pcMasterRunRequest(MbBase* mb, uint8_t* frame, uint16_t len, PcMasterCapture* capture);
void pcMasterRouteRequest(MbBase* mb, uint8_t* frame, uint16_t len);
void pcMasterDumpFrame(const char* label, const PcMasterCapture* capture);
int pcMasterExpectFrame(const char* label,
                        const PcMasterCapture* capture,
                        const uint8_t* expected_without_crc,
                        uint16_t expected_len_without_crc);
int pcMasterFrameEquals(const PcMasterCapture* capture,
                        const uint8_t* expected_without_crc,
                        uint16_t expected_len_without_crc);

#ifdef __cplusplus
}
#endif

#endif /* EXAMPLES_PC_MASTER_SIDE_H */
