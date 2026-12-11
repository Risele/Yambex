#include "yambex_master.h"
#include "yambex_tcp_framer.h"
/* Product keeps the socket remainder when used<size. Consume a retained frame
 * only after the master ends its lease. Invalid stream => close/recover socket. */
int exampleTcpReceive(MbMaster *master,MbTcpFramer *framer,uint32_t generation,
    const uint8_t *bytes,size_t size,size_t *used,bool *pinned,uint32_t received_us)
{
    int status;
    if(*pinned && !mbMasterRetainsTcpFrame(master)) {
        mbTcpFramerConsume(framer);*pinned=false;
    }
    if(*pinned) {*used=0;return MB_MASTER_FRAME_RETAINED;}
    status=mbTcpFramerFeed(framer,bytes,size,used);
    if(status<=0)return status;
    status=mbMasterOnTcpFrame(master,master->token,generation,framer->buffer,(uint16_t)framer->length,received_us);
    if(status==MB_MASTER_FRAME_IGNORED || status==MB_MASTER_FRAME_INVALID)mbTcpFramerConsume(framer);
    if(status==MB_MASTER_FRAME_RETAINED)*pinned=true;
    return status;
}
