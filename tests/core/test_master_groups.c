#include "yambex_master_groups.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct { uint16_t first, second; DeviceMeasurement measurement; } Data;
typedef struct { bool busy,locked; unsigned locks,unlocks,publications,done; } Guard;
static bool lock(void *p) {Guard *g=(Guard *)p;if(g->busy)return false;assert(!g->locked);g->locked=true;++g->locks;return true;}
static void unlock(void *p) {Guard *g=(Guard *)p;assert(g->locked);g->locked=false;++g->unlocks;}
static void published(void *p,const MbMasterGroupResult *r) {Guard *g=(Guard *)p;(void)r;assert(!g->locked);++g->publications;}
static void done(void *p,const MbMasterGroupResult *r) {Guard *g=(Guard *)p;(void)r;assert(!g->locked);++g->done;}
static const MbMasterField shared[]={MREG_MEMBER(0,MB_TYPE_UINT16,Data,first),MREG_MEMBER(10,MB_TYPE_UINT16,Data,second)};
static MbMaster master;
static uint8_t tx[260],rx[256],wire[260],work[64];
static MbMasterEndpoint ep;
static MbMasterGroupRun run;
static MbMasterGroupPlan plan;
static MbMasterGroupPart parts[16];
static Guard guard;
static uint32_t version=1;
static Data data;
static MbMasterDevice device;
static unsigned checks,applies;
static int get_value(void *ctx,const MbMasterField *f,MbValue *v)
{(void)ctx;(void)f;assert(guard.locked);v->u16=data.first;return 0;}
static int check_value(void *ctx,const MbMasterField *f,const MbValue *v)
{(void)ctx;(void)f;++checks;return v->u16==99?-1:0;}
static void apply_value(void *ctx,const MbMasterField *f,const MbValue *v)
{(void)ctx;(void)f;assert(guard.locked);++applies;data.first=v->u16;}
static void setup(MbMasterGroup *g)
{
    memset(&guard,0,sizeof(guard));memset(&run,0,sizeof(run));memset(&data,0,sizeof(data));
    memset(&device,0,sizeof(device));memset(&ep,0,sizeof(ep));version=1;
    assert(mbMasterInit(&master,tx,sizeof(tx),rx,sizeof(rx))==0);
    ep.master=&master;ep.mode=MB_MODE_RTU;ep.unit=1;ep.response_timeout_us=30;ep.total_timeout_us=100;ep.path=&ep;
    device.data=&data;device.data_size=sizeof(data);device.ctx=&guard;device.try_lock=lock;device.unlock=unlock;device.version=&version;
    assert(mbMasterGroupPrepare(&plan,g,parts,16)==0);
    run.published=published;run.completed=done;run.notify_ctx=&guard;
    assert(mbMasterGroupBegin(&run,&plan,&device,&ep,work,sizeof(work),1,0,1000)==0);
}
static void answer(uint16_t value,bool bad)
{
    uint16_t length;MbMasterToken token;uint16_t crc;
    assert(mbMasterGetTx(&master,&length,&token));assert(!guard.locked);
    mbMasterOnTx(&master,token,length,MB_MASTER_TX_SENT|MB_MASTER_TX_RELEASED,0,2);
    wire[0]=1;
    if(bad) {wire[1]=(uint8_t)(tx[1]|0x80);wire[2]=6;length=3;}
    else if(tx[1]<=4) {wire[1]=tx[1];wire[2]=2;wire[3]=(uint8_t)(value>>8);wire[4]=(uint8_t)value;length=5;}
    else {memcpy(wire+1,tx+1,5);length=6;}
    crc=mbCalculateCrc(wire,length);wire[length++]=(uint8_t)crc;wire[length++]=(uint8_t)(crc>>8);
    assert(mbMasterOnRtuRx(&master,token,wire,length,3,3)==1);
}
static void reading_modes(void)
{
    unsigned mode;
    for(mode=0;mode<2;++mode) {
        MbMasterGroup g={shared,2,3,0,(MbMasterPublishMode)mode};setup(&g);
        assert(mbMasterGroupStartNext(&run,0)==MB_GROUP_RUNNING);answer(11,false);
        assert(mbMasterGroupPoll(&run,3)==MB_GROUP_MORE);
        assert(data.first==(mode==0?11:0));assert(data.second==0);
        assert(mbMasterGroupStartNext(&run,3)==MB_GROUP_RUNNING);answer(22,true);
        assert(mbMasterGroupPoll(&run,4)==MB_GROUP_REMOTE_ERROR);assert(data.first==(mode==0?11:0));
        assert(guard.done==1);assert(guard.locks==guard.unlocks);
        setup(&g);mbMasterGroupStartNext(&run,0);answer(11,false);mbMasterGroupPoll(&run,3);
        mbMasterGroupStartNext(&run,3);answer(22,false);
        guard.busy=true;assert(mbMasterGroupPoll(&run,4)==MB_GROUP_RUNNING);
        guard.busy=false;assert(mbMasterGroupPoll(&run,5)==MB_GROUP_DONE);
        assert(data.first==11 && data.second==22);assert(guard.publications==(mode==0?2u:1u));
    }
}
static void writes(void)
{
    MbMasterGroup g={shared,2,6,0,MB_GROUP_PUBLISH_RESPONSE};setup(&g);
    assert(plan.workspace_size==0);guard.busy=true;
    assert(mbMasterGroupStartNext(&run,0)==MB_GROUP_MORE);assert(master.state==MB_MASTER_IDLE);
    guard.busy=false;data.first=0x1234;data.second=0x4567;
    assert(mbMasterGroupStartNext(&run,1)==MB_GROUP_RUNNING);assert(!guard.locked);
    assert(tx[4]==0x12 && tx[5]==0x34);data.first=0xffff;assert(tx[4]==0x12);
    answer(0,false);assert(mbMasterGroupPoll(&run,3)==MB_GROUP_MORE);
    data.second=0x789a;assert(mbMasterGroupStartNext(&run,3)==MB_GROUP_RUNNING);
    assert(tx[4]==0x78 && tx[5]==0x9a);answer(0,false);
    assert(mbMasterGroupPoll(&run,4)==MB_GROUP_DONE);assert(run.result.completed==2);
    setup(&g);mbMasterGroupStartNext(&run,0);answer(0,false);mbMasterGroupPoll(&run,3);
    version=2;assert(mbMasterGroupStartNext(&run,4)==MB_GROUP_STALE);assert(run.result.completed==1 && run.result.unsent==1);
    assert(guard.locks==guard.unlocks);
    setup(&g);guard.busy=true;assert(mbMasterGroupStartNext(&run,1000)==MB_GROUP_EXPIRED);
    setup(&g);guard.busy=true;assert(mbMasterGroupStartNext(&run,0)==MB_GROUP_MORE);
    mbMasterGroupCancel(&run,1);guard.busy=false;
    assert(mbMasterGroupStartNext(&run,2)==MB_GROUP_CANCELLED);assert(master.state==MB_MASTER_IDLE);
}
static void fields(void)
{
    struct Row {uint16_t value;bool bit;DeviceMeasurement measurement;} rows[2];
    MbMasterField map[]={MREG_FIELD_A(65534,MB_TYPE_UINT16,rows,value,2)};
    MbMasterField bits[]={MBIT_FIELD_A(7,rows,bit,2)};
    MbMasterField custom[]={MREG_MEMBER(5,MB_TYPE_MEASUREMENT,Data,measurement)};
    MbMasterGroup g={map,2,3,0,MB_GROUP_PUBLISH_RESPONSE};setup(&g);assert(plan.count==1);
    map[1].address=65534;assert(mbMasterGroupPrepare(&plan,&g,parts,16)==MB_MASTER_ARGUMENT);
    g.fields=bits;g.function=1;assert(mbMasterGroupPrepare(&plan,&g,parts,16)==0);
    g.fields=custom;g.field_count=1;g.function=3;setup(&g);assert(plan.workspace_size==6);
    mbMasterGroupStartNext(&run,0);
    {uint16_t n;MbMasterToken token;uint16_t crc;
     const uint8_t payload[]={1,3,8,0,10,0,2,0,3,0xa5,0x5a};
     mbMasterGetTx(&master,&n,&token);mbMasterOnTx(&master,token,n,3,0,1);
     memcpy(wire,payload,sizeof(payload));crc=mbCalculateCrc(wire,sizeof(payload));wire[11]=(uint8_t)crc;wire[12]=(uint8_t)(crc>>8);
     assert(mbMasterOnRtuRx(&master,token,wire,13,3,2)==1);
     assert(mbMasterGroupPoll(&run,2)==MB_GROUP_DONE);assert(data.measurement.value==9 && data.measurement.status==2);}
}
static void shared_profile(void)
{
    MbMasterGroup g={shared,2,6,0,MB_GROUP_PUBLISH_RESPONSE};
    MbMasterProfile profile={&g,1};MbMaster other;uint8_t otx[256],orx[256];Data second;
    MbMasterDevice other_device;MbMasterEndpoint oe;MbMasterGroupRun other_run;
    setup(&g);device.profile=&profile;memset(&second,0,sizeof(second));memset(&other_run,0,sizeof(other_run));
    other_device=device;other_device.profile=&profile;other_device.data=&second;other_device.try_lock=NULL;other_device.unlock=NULL;
    other_device.version=NULL;assert(mbMasterInit(&other,otx,256,orx,256)==0);oe=ep;oe.master=&other;oe.unit=2;oe.path=&oe;
    data.first=0x1111;second.first=0x2222;
    assert(mbMasterGroupBegin(&other_run,&plan,&other_device,&oe,NULL,0,0,0,100)==0);
    mbMasterGroupStartNext(&run,0);mbMasterGroupStartNext(&other_run,0);
    assert(tx[0]==1 && otx[0]==2 && tx[4]==0x11 && otx[4]==0x22);
    assert(run.result.path!=other_run.result.path);assert(profile.groups==&g);
}
static void handlers(void)
{
    MbMasterField f[]={MREG_HANDLER(0,MB_TYPE_UINT16,get_value,check_value,apply_value)};
    MbMasterGroup g={f,1,3,0,MB_GROUP_PUBLISH_RESPONSE};checks=applies=0;
    setup(&g);mbMasterGroupStartNext(&run,0);answer(99,false);
    assert(mbMasterGroupPoll(&run,3)==MB_GROUP_DECODE_ERROR && applies==0 && data.first==0);
    setup(&g);mbMasterGroupStartNext(&run,0);answer(12,false);
    assert(mbMasterGroupPoll(&run,3)==MB_GROUP_DONE && applies==1 && data.first==12);
    g.function=6;setup(&g);data.first=99;
    assert(mbMasterGroupStartNext(&run,0)==MB_GROUP_DECODE_ERROR);
    assert(master.state==MB_MASTER_IDLE && guard.locks==guard.unlocks && checks==3);
}
static void bit_groups(void)
{
    bool a=true,b=false;MbMasterField f[]={MBIT(7,&a),MBIT(8,&b)};
    MbMasterGroup g={f,2,5,0,MB_GROUP_PUBLISH_RESPONSE};setup(&g);
    mbMasterGroupStartNext(&run,0);assert(tx[1]==15 && tx[7]==1);answer(0,false);
    assert(mbMasterGroupPoll(&run,3)==MB_GROUP_DONE);
    g.function=1;setup(&g);mbMasterGroupStartNext(&run,0);
    {uint16_t n,crc;MbMasterToken token;
     mbMasterGetTx(&master,&n,&token);mbMasterOnTx(&master,token,n,3,0,1);
     wire[0]=1;wire[1]=1;wire[2]=1;wire[3]=2;crc=mbCalculateCrc(wire,4);
     wire[4]=(uint8_t)crc;wire[5]=(uint8_t)(crc>>8);
     assert(mbMasterOnRtuRx(&master,token,wire,6,3,2)==1);
     assert(mbMasterGroupPoll(&run,2)==MB_GROUP_DONE && !a && b);}
}
int main(void) {reading_modes();writes();fields();shared_profile();handlers();bit_groups();puts("PASS groups, live pointers, mutexes, shared profiles and native/wire types");return 0;}
