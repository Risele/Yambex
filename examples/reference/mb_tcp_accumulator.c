#include "mb_tcp_accumulator.h"

void mbExampleTcpAccumulatorInit(MbExampleTcpAccumulator* accumulator,
                                 uint8_t* buffer,
                                 uint16_t capacity)
{
    if (!accumulator) {
        return;
    }
    accumulator->buffer = buffer;
    accumulator->capacity = capacity;
    accumulator->length = 0u;
    accumulator->expected_length = 0u;
}

void mbExampleTcpAccumulatorReset(MbExampleTcpAccumulator* accumulator)
{
    if (accumulator) {
        accumulator->length = 0u;
        accumulator->expected_length = 0u;
    }
}

MbExampleTcpFeedResult mbExampleTcpAccumulatorFeed(MbExampleTcpAccumulator* accumulator,
                                                   uint8_t byte)
{
    uint16_t mbap_length;
    uint32_t total_length;

    if (!accumulator || !accumulator->buffer || accumulator->capacity == 0u) {
        return MB_EXAMPLE_TCP_INVALID_LENGTH;
    }
    if (accumulator->expected_length != 0u &&
        accumulator->length == accumulator->expected_length) {
        return MB_EXAMPLE_TCP_BUSY;
    }
    if (accumulator->length >= accumulator->capacity) {
        mbExampleTcpAccumulatorReset(accumulator);
        return MB_EXAMPLE_TCP_INVALID_LENGTH;
    }

    accumulator->buffer[accumulator->length++] = byte;
    if (accumulator->length == 6u) {
        mbap_length = (uint16_t)(((uint16_t)accumulator->buffer[4] << 8) |
                                 accumulator->buffer[5]);
        total_length = 6u + (uint32_t)mbap_length;
        if (mbap_length < 2u || total_length > accumulator->capacity ||
            total_length > 260u) {
            mbExampleTcpAccumulatorReset(accumulator);
            return MB_EXAMPLE_TCP_INVALID_LENGTH;
        }
        accumulator->expected_length = (uint16_t)total_length;
    }

    return (accumulator->expected_length != 0u &&
            accumulator->length == accumulator->expected_length) ?
               MB_EXAMPLE_TCP_FRAME_READY : MB_EXAMPLE_TCP_MORE;
}

int8_t mbExampleTcpAccumulatorProcess(MbExampleTcpAccumulator* accumulator,
                                      MbBase* mb)
{
    if (!accumulator || !mb || accumulator->expected_length == 0u ||
        accumulator->length != accumulator->expected_length) {
        return -1;
    }

    mbProcessFrame(mb, accumulator->buffer, accumulator->length);
    mbExampleTcpAccumulatorReset(accumulator);
    return 0;
}
