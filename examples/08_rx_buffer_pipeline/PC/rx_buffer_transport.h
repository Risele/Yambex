#ifndef YAMBEX_RX_BUFFER_TRANSPORT_H
#define YAMBEX_RX_BUFFER_TRANSPORT_H

#include <stdint.h>

#include "yambex.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    MbRtuStreamResult stream;
    uint16_t frame_len;
    uint8_t copied;
} PcRxBufferResult;

const char* pcRxStreamStatusName(MbRtuStreamStatus status);

PcRxBufferResult pcRxRunLinearBuffer(MbBase* mb,
                                     uint8_t* rx,
                                     uint16_t rx_size,
                                     uint16_t frame_start,
                                     const uint8_t* src_frame,
                                     uint16_t src_len);

PcRxBufferResult pcRxRunRingBuffer(MbBase* mb,
                                   uint8_t* ring,
                                   uint16_t ring_size,
                                   uint8_t* scratch,
                                   uint16_t scratch_size,
                                   uint16_t frame_start,
                                   const uint8_t* src_frame,
                                   uint16_t src_len);

#ifdef __cplusplus
}
#endif

#endif /* YAMBEX_RX_BUFFER_TRANSPORT_H */
