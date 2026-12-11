#include "rx_buffer_transport.h"

#include <stddef.h>
#include <string.h>

static MbRtuStreamResult update_stream_check(const uint8_t* frame, uint16_t frame_len, const MbBase* mb)
{
    MbRtuStreamCheck check;

    mbRtuStreamCheckInit(&check);
    for (uint16_t i = 0u; i < frame_len; i++) {
        mbRtuStreamCheckUpdate(&check, frame[i]);
    }
    return mbRtuStreamCheckResult(mb, &check);
}

static MbRtuStreamResult update_stream_check_from_ring(const uint8_t* ring,
                                                       uint16_t ring_size,
                                                       uint16_t frame_start,
                                                       uint16_t frame_len,
                                                       const MbBase* mb)
{
    MbRtuStreamCheck check;

    mbRtuStreamCheckInit(&check);
    for (uint16_t i = 0u; i < frame_len; i++) {
        uint16_t index = (uint16_t)((frame_start + i) % ring_size);
        mbRtuStreamCheckUpdate(&check, ring[index]);
    }
    return mbRtuStreamCheckResult(mb, &check);
}

static uint16_t place_frame_in_large_buffer(uint8_t* rx,
                                            uint16_t rx_size,
                                            uint16_t start,
                                            const uint8_t* frame,
                                            uint16_t frame_len)
{
    if (!rx || !frame || (uint16_t)(start + frame_len) > rx_size) {
        return 0u;
    }
    memset(rx, 0xEE, rx_size);
    memcpy(&rx[start], frame, frame_len);
    return frame_len;
}

static uint16_t place_frame_in_ring(uint8_t* ring,
                                    uint16_t ring_size,
                                    uint16_t start,
                                    const uint8_t* frame,
                                    uint16_t frame_len)
{
    if (!ring || !frame || ring_size == 0u || frame_len > ring_size || start >= ring_size) {
        return 0u;
    }

    memset(ring, 0xDD, ring_size);
    for (uint16_t i = 0u; i < frame_len; i++) {
        ring[(start + i) % ring_size] = frame[i];
    }
    return frame_len;
}

#if !defined(MB_FEATURE_FRAME_READER)
static uint8_t* get_contiguous_frame_from_ring(uint8_t* ring,
                                               uint16_t ring_size,
                                               uint16_t frame_start,
                                               uint16_t frame_len,
                                               uint8_t* scratch,
                                               uint16_t scratch_size,
                                               uint8_t* out_copied)
{
    if (out_copied) {
        *out_copied = 0u;
    }
    if (!ring || !scratch || ring_size == 0u || frame_start >= ring_size || frame_len > ring_size) {
        return NULL;
    }

    if ((uint16_t)(frame_start + frame_len) <= ring_size) {
        return &ring[frame_start];
    }

    if (frame_len > scratch_size) {
        return NULL;
    }

    for (uint16_t i = 0u; i < frame_len; i++) {
        scratch[i] = ring[(frame_start + i) % ring_size];
    }
    if (out_copied) {
        *out_copied = 1u;
    }
    return scratch;
}
#endif

#if defined(MB_FEATURE_FRAME_READER)
typedef struct {
    const uint8_t* ring;
    uint16_t ring_size;
    uint16_t frame_start;
    uint16_t frame_len;
} RingReaderCtx;

static int8_t read_ring_frame(uint16_t offset, uint8_t* dst, uint16_t len, void* ctx)
{
    RingReaderCtx* ring_ctx = (RingReaderCtx*)ctx;

    if (!ring_ctx || !dst ||
        (uint32_t)offset + (uint32_t)len > (uint32_t)ring_ctx->frame_len) {
        return -1;
    }

    for (uint16_t i = 0u; i < len; i++) {
        uint16_t index = (uint16_t)((ring_ctx->frame_start + offset + i) % ring_ctx->ring_size);
        dst[i] = ring_ctx->ring[index];
    }
    return 0;
}
#endif

const char* pcRxStreamStatusName(MbRtuStreamStatus status)
{
    switch (status) {
        case MB_RTU_STREAM_NOT_READY: return "NOT_READY";
        case MB_RTU_STREAM_INVALID: return "INVALID";
        case MB_RTU_STREAM_NOT_FOR_US: return "NOT_FOR_US";
        case MB_RTU_STREAM_PROCESSABLE: return "PROCESSABLE";
        default: return "?";
    }
}

PcRxBufferResult pcRxRunLinearBuffer(MbBase* mb,
                                     uint8_t* rx,
                                     uint16_t rx_size,
                                     uint16_t frame_start,
                                     const uint8_t* src_frame,
                                     uint16_t src_len)
{
    PcRxBufferResult result;
    uint16_t frame_len = place_frame_in_large_buffer(rx, rx_size, frame_start, src_frame, src_len);
    uint8_t* frame = (frame_len != 0u) ? &rx[frame_start] : NULL;

    result.stream = update_stream_check(frame, frame_len, mb);
    result.frame_len = frame_len;
    result.copied = 0u;

    if (result.stream.status == MB_RTU_STREAM_PROCESSABLE && frame) {
        mbProcessFrame(mb, frame, frame_len);
    }
    return result;
}

PcRxBufferResult pcRxRunRingBuffer(MbBase* mb,
                                   uint8_t* ring,
                                   uint16_t ring_size,
                                   uint8_t* scratch,
                                   uint16_t scratch_size,
                                   uint16_t frame_start,
                                   const uint8_t* src_frame,
                                   uint16_t src_len)
{
    PcRxBufferResult result;
    uint16_t frame_len = place_frame_in_ring(ring, ring_size, frame_start, src_frame, src_len);

    result.stream = update_stream_check_from_ring(ring, ring_size, frame_start, frame_len, mb);
    result.frame_len = frame_len;
    result.copied = 0u;

#if defined(MB_FEATURE_FRAME_READER)
    (void)scratch;
    (void)scratch_size;
    if (result.stream.status == MB_RTU_STREAM_PROCESSABLE) {
        RingReaderCtx ring_ctx;

        ring_ctx.ring = ring;
        ring_ctx.ring_size = ring_size;
        ring_ctx.frame_start = frame_start;
        ring_ctx.frame_len = frame_len;
        mbProcessFrameFromReader(mb, frame_len, read_ring_frame, &ring_ctx);
    }
#else
    uint8_t* frame;

    frame = get_contiguous_frame_from_ring(ring,
                                           ring_size,
                                           frame_start,
                                           frame_len,
                                           scratch,
                                           scratch_size,
                                           &result.copied);
    if (result.stream.status == MB_RTU_STREAM_PROCESSABLE && frame) {
        mbProcessFrame(mb, frame, frame_len);
    }
#endif
    return result;
}
