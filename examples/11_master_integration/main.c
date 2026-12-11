/* Executable without an OS. The fake transport is an example, not a UART driver. */
#include "yambex_master_groups.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
/* Keep execution and checks active in release builds as well. */
static void check(bool ok,int line)
{
    if(!ok) {fprintf(stderr,"Example failed at line %d\n",line);exit(EXIT_FAILURE);}
}
typedef struct {uint16_t value,status;} SensorData;
static MB_MASTER_TABLE(MbMasterField, fields)={
    MREG_MEMBER(0,MB_TYPE_UINT16,SensorData,value),
    MREG_MEMBER(1,MB_TYPE_UINT16,SensorData,status)
};
static MB_MASTER_TABLE(MbMasterGroup, groups)={
    {fields,2,3,1,MB_GROUP_PUBLISH_RESPONSE},
    {fields,2,3,1,MB_GROUP_PUBLISH_COMPLETE},
    {fields,2,6,123,MB_GROUP_PUBLISH_RESPONSE}
};
static MB_MASTER_TABLE_PRE MbMasterProfile profile MB_MASTER_TABLE_POST={groups,3};
typedef struct {
    MbMaster master;
    MbMasterDevice device;
    MbMasterEndpoint endpoint;
    MbMasterGroupRun run;
    SensorData data;
    uint8_t tx[256],rx[256],work[8];
    bool locked;
} Line;
static bool try_lock(void *ctx) {Line *l=(Line *)ctx;if(l->locked)return false;l->locked=true;return true;}
static void unlock(void *ctx) {((Line *)ctx)->locked=false;}
static void init(Line *l,uint8_t address)
{
    memset(l,0,sizeof(*l));check(mbMasterInit(&l->master,l->tx,256,l->rx,256)==0,__LINE__);
    l->device.profile=&profile;l->device.data=&l->data;l->device.data_size=sizeof(l->data);
    l->device.ctx=l;l->device.try_lock=try_lock;l->device.unlock=unlock;
    l->endpoint.master=&l->master;l->endpoint.path=l;l->endpoint.unit=address;
    l->endpoint.response_timeout_us=30000;l->endpoint.total_timeout_us=100000;
}
static void fake_transport(Line *l,uint32_t now)
{
    uint16_t n,crc;MbMasterToken token;uint8_t *answer=l->rx;
    const uint8_t *tx=mbMasterGetTx(&l->master,&n,&token);
    if(!tx)return;
    check(!l->locked,__LINE__);
    mbMasterOnTx(&l->master,token,n,MB_MASTER_TX_SENT|MB_MASTER_TX_RELEASED,0,now);
    if(tx[1]==3) {
        answer[0]=tx[0];answer[1]=3;answer[2]=2;answer[3]=0;answer[4]=tx[3] ? 1u:(uint8_t)(40+tx[0]);
        crc=mbCalculateCrc(answer,5);answer[5]=(uint8_t)crc;answer[6]=(uint8_t)(crc>>8);n=7;
    } else {
        memcpy(answer,tx,6);crc=mbCalculateCrc(answer,6);answer[6]=(uint8_t)crc;answer[7]=(uint8_t)(crc>>8);n=8;
    }
    /* Simulated UART has finished filling the assigned RX and stopped writing.
     * The exact destination is accepted without a second copy. */
    check(mbMasterOnRtuRx(&l->master,token,answer,n,
          MB_MASTER_RX_START|MB_MASTER_RX_END,now+1)==MB_MASTER_FRAME_RETAINED,__LINE__);
}
int main(void)
{
    Line lines[2];
    MbMasterGroupPlan plan;
    MbMasterGroupPart parts[2];
    unsigned i,mode,part;
    for(i=0;i<2;++i) init(lines+i,(uint8_t)(i+1));
    /* Both modes use two responses, so publication boundaries are visible. */
    for(mode=0;mode<2;++mode) {
        check(mbMasterGroupPrepare(&plan,mbMasterProfileGroup(&profile,(uint16_t)mode),parts,2)==0,__LINE__);
        for(i=0;i<2;++i) {
            lines[i].data.value=0;
            lines[i].data.status=0;
            check(mbMasterGroupBegin(&lines[i].run,&plan,&lines[i].device,
                &lines[i].endpoint,lines[i].work,sizeof(lines[i].work),0,0,200000)==0,__LINE__);
        }
        for(part=0;part<plan.count;++part) {
            for(i=0;i<2;++i) {
                mbMasterGroupStartNext(&lines[i].run,part*10u);
                fake_transport(lines+i,part*10u+1u);
                mbMasterGroupPoll(&lines[i].run,part*10u+2u);
                if(part==0 && mode==1) check(lines[i].data.value==0,__LINE__);
                if(part==0 && mode==0) check(lines[i].data.value==41u+i,__LINE__);
            }
        }
        check(lines[0].data.value==41 && lines[1].data.value==42,__LINE__);
        check(lines[0].run.result.status==MB_GROUP_DONE,__LINE__);
        check(lines[1].run.result.status==MB_GROUP_DONE,__LINE__);
    }
    /* The same field/profile binding supplies writes, with no group snapshot. */
    check(mbMasterGroupPrepare(&plan,mbMasterProfileGroup(&profile,2),parts,2)==0,__LINE__);
    for(i=0;i<2;++i) {
        check(mbMasterGroupBegin(&lines[i].run,&plan,&lines[i].device,
            &lines[i].endpoint,NULL,0,0,30,200000)==0,__LINE__);
        mbMasterGroupStartNext(&lines[i].run,30);
        fake_transport(lines+i,31);
        check(mbMasterGroupPoll(&lines[i].run,32)==MB_GROUP_DONE,__LINE__);
    }
    puts("Two lines: both read publication modes and pointer-bound writes completed.");
    return 0;
}
