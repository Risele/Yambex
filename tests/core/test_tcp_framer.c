#include "yambex_tcp_framer.h"
#include <assert.h>

#ifdef __AVR__
typedef char check_size_t_width[sizeof(size_t) == 2 ? 1 : -1];
#endif

static void framer(void)
{
    const uint8_t stream[]={0,1,0,0,0,5,1,3,2,0,7,0,2,0,0,0,3,1,0x83,6};
    uint8_t buffer[260];MbTcpFramer f;size_t used,i;assert(mbTcpFramerInit(&f,buffer,sizeof(buffer))==0);
    for(i=0;i<10;++i){assert(mbTcpFramerFeed(&f,stream+i,1,&used)==0);assert(used==1);}
    assert(mbTcpFramerFeed(&f,stream+10,sizeof(stream)-10,&used)==1 && used==1);
    assert(f.length==11 && buffer[10]==7);assert(mbTcpFramerFeed(&f,stream+11,9,&used)==1 && used==0);
    mbTcpFramerConsume(&f);assert(mbTcpFramerFeed(&f,stream+11,9,&used)==1 && used==9);
    mbTcpFramerConsume(&f);{uint8_t bad[]={0,0,0,0,0xff,0xff};assert(mbTcpFramerFeed(&f,bad,6,&used)==-1);}
    mbTcpFramerConsume(&f);assert(mbTcpFramerFeed(&f,stream,11,&used)==-1);
}
static void framer_lengths(void)
{
    uint8_t storage[260], frame[260] = {0};
    const uint16_t lengths[] = {0,1,2,253,254,255,65529,65530,65535};
    size_t i, used;
    MbTcpFramer f;
    for (i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i) {
        uint16_t length = lengths[i];
        assert(mbTcpFramerInit(&f, storage, sizeof(storage)) == 0);
        frame[4] = (uint8_t)(length >> 8);
        frame[5] = (uint8_t)length;
        assert(mbTcpFramerFeed(&f, frame, 5, &used) == 0 && used == 5);
        if (length >= 2 && length <= 254) {
            assert(mbTcpFramerFeed(&f, frame + 5, sizeof(frame)-5, &used) == 1);
            assert(f.length == (size_t)length + 6u && used == (size_t)length + 1u);
        } else {
            assert(mbTcpFramerFeed(&f, frame + 5, 1, &used) == -1 && used == 1);
            assert(f.poisoned && !f.ready && f.expected == 0);
            assert(mbTcpFramerFeed(&f, frame, sizeof(frame), &used) == -1 && used == 0);
        }
    }
    frame[4] = 0;
    frame[5] = 2;
    assert(mbTcpFramerInit(&f, storage, 8) == 0);
    assert(mbTcpFramerFeed(&f, frame, 8, &used) == 1 && used == 8);
    mbTcpFramerConsume(&f);
    frame[5] = 3;
    assert(mbTcpFramerFeed(&f, frame, 9, &used) == -1 && used == 6);
}

int main(void)
{
    framer();
    framer_lengths();
    return 0;
}
