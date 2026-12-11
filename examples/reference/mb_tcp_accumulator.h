#ifndef YAMBEX_REFERENCE_MB_TCP_ACCUMULATOR_H
#define YAMBEX_REFERENCE_MB_TCP_ACCUMULATOR_H

#include <stdint.h>
#include "yambex.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MB_EXAMPLE_TCP_MORE = 0,
    MB_EXAMPLE_TCP_FRAME_READY = 1,
    MB_EXAMPLE_TCP_INVALID_LENGTH = -1,
    MB_EXAMPLE_TCP_BUSY = -2
} MbExampleTcpFeedResult;

typedef struct {
    uint8_t* buffer;
    uint16_t capacity;
    uint16_t length;
    uint16_t expected_length;
} MbExampleTcpAccumulator;

void mbExampleTcpAccumulatorInit(MbExampleTcpAccumulator* accumulator,
                                 uint8_t* buffer,
                                 uint16_t capacity);
void mbExampleTcpAccumulatorReset(MbExampleTcpAccumulator* accumulator);
MbExampleTcpFeedResult mbExampleTcpAccumulatorFeed(MbExampleTcpAccumulator* accumulator,
                                                   uint8_t byte);
int8_t mbExampleTcpAccumulatorProcess(MbExampleTcpAccumulator* accumulator,
                                      MbBase* mb);

#ifdef __cplusplus
}
#endif

#endif
