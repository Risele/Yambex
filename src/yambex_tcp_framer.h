#ifndef YAMBEX_TCP_FRAMER_H
#define YAMBEX_TCP_FRAMER_H
/* Optional product-side helper, independent of master/slave state and sockets.
 * A ready buffer is pinned until Consume. Poisoned length requires the owner
 * to close/recover the connection and explicitly Init a new stream. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
typedef struct {
    uint8_t *buffer;
    size_t capacity, length, expected;
    bool ready, poisoned;
} MbTcpFramer;
static inline int mbTcpFramerInit(MbTcpFramer *f,uint8_t *buffer,size_t capacity)
{
    if(!f || !buffer || capacity<8u) return -1;
    memset(f,0,sizeof(*f));f->buffer=buffer;f->capacity=capacity;return 0;
}
/* Consumes at most one ADU, leaves remainder with caller. Returns 1 ready,
 * 0 incomplete, -1 invalid stream. Never resets an invalid stream silently. */
static inline int mbTcpFramerFeed(MbTcpFramer *f,const uint8_t *bytes,size_t size,size_t *consumed)
{
    size_t n=0;
    if(!consumed) return -1;
    *consumed=0;
    if(!f || !f->buffer || (size && !bytes) || f->poisoned) return -1;
    if(f->ready) return 1;
    while(n<size && !f->ready) {
        if(f->length==f->capacity) {f->poisoned=true;break;}
        f->buffer[f->length++]=bytes[n++];
        if(f->length==6u) {
            size_t length=(size_t)f->buffer[4]*256u+f->buffer[5];
            /* Validate the MBAP field before adding the header on 16-bit targets. */
            if (length < 2u || length > 254u || length > f->capacity - 6u) {
                f->poisoned = true;
                break;
            }
            f->expected = 6u + length;
        }
        if(f->expected && f->length==f->expected) f->ready=true;
    }
    *consumed=n;return f->poisoned?-1:(f->ready?1:0);
}
static inline void mbTcpFramerConsume(MbTcpFramer *f)
{if(f && f->ready && !f->poisoned) {f->length=0;f->expected=0;f->ready=false;}}
#endif
