#ifndef YAMBEX_PC_EXAMPLE_TRANSPORT_H
#define YAMBEX_PC_EXAMPLE_TRANSPORT_H

#include <stdint.h>

#include "yambex.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PC_EXAMPLE_CAPTURE_BYTES = 256u
};

typedef struct {
    uint8_t data[PC_EXAMPLE_CAPTURE_BYTES];
    uint16_t length;
} PcExampleCapture;

void pcExampleCaptureClear(PcExampleCapture* capture);
void pcExampleCaptureStore(PcExampleCapture* capture, const uint8_t* data, uint16_t length);

uint16_t pcExampleAppendCrc(uint8_t* frame, uint16_t len_without_crc);
uint16_t pcExampleMakeReadHolding(uint8_t slave, uint16_t addr, uint16_t count, uint8_t* frame);
uint16_t pcExampleMakeReadBits(uint8_t slave, uint8_t function_code, uint16_t addr, uint16_t count, uint8_t* frame);
uint16_t pcExampleMakeWriteSingleRegister(uint8_t slave, uint16_t addr, uint16_t value, uint8_t* frame);
uint16_t pcExampleMakeWriteSingleCoil(uint8_t slave, uint16_t addr, uint8_t value, uint8_t* frame);
uint16_t pcExampleMakeWriteMultipleRegisters(uint8_t slave,
                                             uint16_t addr,
                                             uint16_t count,
                                             const uint8_t* payload,
                                             uint8_t* frame);

void pcExampleRunRequest(MbBase* mb, uint8_t* frame, uint16_t len, PcExampleCapture* capture);
void pcExampleDumpRawFrame(const char* label, const uint8_t* data, uint16_t length);
void pcExampleDumpFrame(const char* label, const PcExampleCapture* capture);
int pcExampleFrameEquals(const PcExampleCapture* capture,
                         const uint8_t* expected_without_crc,
                         uint16_t expected_len_without_crc);

#ifdef __cplusplus
}
#endif

#endif /* YAMBEX_PC_EXAMPLE_TRANSPORT_H */
