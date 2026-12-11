/* A complete simulated RTU exchange. Product UART/queue code is external. */
#include "yambex_master_fields.h"
#include <stdio.h>
#include <string.h>
#define REQUIRE(condition) do { if(!(condition)) return __LINE__; } while(0)
typedef struct {
    int16_t registers[15]; /* No device-specific register meaning is assumed. */
    bool valid;
    uint32_t received_us;
} DeviceData;
typedef struct { bool busy,locked; uint32_t version; } DataGuard;
static DeviceData data;
static DataGuard guard;
static unsigned notifications;
/* Demonstration only. Replace with the product's nonblocking mutex functions.
 * Producers and consumers of data must obey the same protection. */
static bool try_lock(void *ctx)
{
    DataGuard *g=(DataGuard *)ctx;
    if(g->busy || g->locked) return false;
    g->locked=true;return true;
}
static void unlock(void *ctx) { ((DataGuard *)ctx)->locked=false; }
static void metadata(void *ctx,const MbMasterPublication *p)
{
    DeviceData *d=(DeviceData *)ctx;
    d->valid=true;d->received_us=p->completed_us;
}
static void published(void *ctx,const MbMasterPublication *p)
{ (void)ctx;(void)p;++notifications; /* Notify the consumer after unlock. */ }
#define REGISTER_ROW(index,base) MREG((base)+(index),MB_TYPE_INT16,&data.registers[index])
static MB_MASTER_TABLE(MbMasterField,fields)={MB_TABLE_REPEAT(15,REGISTER_ROW,999u)};
#undef REGISTER_ROW
static const MbMasterAccessBinding access={try_lock,unlock,&guard,&guard.version};
int main(void)
{
    MbMaster master;MbMasterEndpoint endpoint;MbMasterDevice device;MbMasterFieldRun run;
    MbMasterRequest request;MbMasterToken token;uint16_t tx_size,crc;size_t required;
    uint8_t tx[8],rx[35],workspace[sizeof(data.registers)],wire[35];unsigned i;
    memset(&endpoint,0,sizeof(endpoint));memset(&device,0,sizeof(device));
    memset(&run,0,sizeof(run));memset(&request,0,sizeof(request));
    REQUIRE(mbMasterInit(&master,tx,sizeof(tx),rx,sizeof(rx))==MB_MASTER_OK);
    endpoint.master=&master;endpoint.mode=MB_MODE_RTU;endpoint.unit=1;
    endpoint.response_timeout_us=30000;endpoint.total_timeout_us=50000;endpoint.path=&endpoint;
    request.function=3;request.address=999;request.quantity=15;
    run.access=&access;run.publish_hook=metadata;run.publish_ctx=&data;run.published=published;
    REQUIRE(mbMasterFieldsCheck(fields,15,3,999,15,&device,&required)==0 && required<=sizeof(workspace));
    REQUIRE(mbMasterStart(&master,&endpoint,&request,0)==0);
    REQUIRE(mbMasterFieldsBegin(&run,&master,&device,fields,15,workspace,sizeof(workspace),0)==0);
    REQUIRE(mbMasterGetTx(&master,&tx_size,&token)!=NULL);
    /* The transport owner reports actual completion and releases TX. */
    mbMasterOnTx(&master,token,tx_size,MB_MASTER_TX_SENT|MB_MASTER_TX_RELEASED,0,1000);
    wire[0]=1;wire[1]=3;wire[2]=30;
    for(i=0;i<15;++i) {wire[3+2*i]=0;wire[4+2*i]=(uint8_t)(i+1);}
    crc=mbCalculateCrc(wire,33);wire[33]=(uint8_t)crc;wire[34]=(uint8_t)(crc>>8);
    REQUIRE(mbMasterOnRtuRx(&master,token,wire,sizeof(wire),MB_MASTER_RX_START|MB_MASTER_RX_END,2000)==MB_MASTER_FRAME_RETAINED);
    guard.busy=true;
    REQUIRE(mbMasterFieldsPoll(&run)==MB_FIELDS_WAITING && master.state==MB_MASTER_IDLE);
    REQUIRE(!data.valid && data.registers[0]==0); /* RX has already been released. */
    guard.busy=false;
    REQUIRE(mbMasterFieldsPoll(&run)==MB_FIELDS_DONE);
    REQUIRE(data.valid && data.received_us==2000 && data.registers[14]==15 && notifications==1);
    REQUIRE(mbMasterFieldsPoll(&run)==MB_FIELDS_DONE && notifications==1);
    puts("FC03/999/15: fields and metadata published once");return 0;
}
