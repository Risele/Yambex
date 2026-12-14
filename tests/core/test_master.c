#include "yambex_master.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static MbMaster m;
static uint8_t tx[260],rx[256],frame[260];
static MbMasterEndpoint ep;
static void setup(uint8_t mode)
{
    assert(mbMasterInit(&m,tx,sizeof(tx),rx,sizeof(rx))==0);
    memset(&ep,0,sizeof(ep)); ep.master=&m; ep.mode=mode; ep.unit=1; ep.generation=1;
    ep.response_timeout_us=30; ep.total_timeout_us=100; ep.broadcast_pause_us=10; ep.path=&ep;
}
static void sent(uint32_t now)
{
    uint16_t n; MbMasterToken token;
    assert(mbMasterGetTx(&m,&n,&token)==tx);
    mbMasterOnTx(&m,token,n,MB_MASTER_TX_SENT|MB_MASTER_TX_RELEASED,0,now);
}
#if defined(MB_FEATURE_MASTER_RTU)
static uint16_t rtu(const uint8_t *p,uint16_t n)
{
    uint16_t crc; frame[0]=1; memcpy(frame+1,p,n);crc=mbCalculateCrc(frame,(uint16_t)(n+1));
    frame[n+1]=(uint8_t)crc;frame[n+2]=(uint8_t)(crc>>8);return (uint16_t)(n+3);
}
#endif
static void response(const uint8_t *p,uint16_t n,uint32_t now)
{
#if defined(MB_FEATURE_MASTER_RTU)
    if(ep.mode==MB_MODE_RTU) {
        uint16_t size=rtu(p,n);
        assert(mbMasterOnRtuRx(&m,m.token,frame,size,MB_MASTER_RX_START|MB_MASTER_RX_END,now)==MB_MASTER_FRAME_RETAINED);
    } else
#endif
    {
        memcpy(frame,tx,7);frame[4]=0;frame[5]=(uint8_t)(n+1);memcpy(frame+7,p,n);
        assert(mbMasterOnTcpFrame(&m,m.token,ep.generation,frame,(uint16_t)(n+7),now)==MB_MASTER_FRAME_RETAINED);
    }
}
static MbMasterResult take(MbMasterOutcome expected)
{
    MbMasterResult result;
    assert(mbMasterTakeResult(&m,&result)); assert(result.outcome==expected);
    assert(result.path==&ep);assert(!mbMasterTakeResult(&m,&result));
    return result;
}
static void request_rejections(uint8_t mode)
{
    const uint8_t unsupported[]={0,7,65,127,128,255};
    unsigned i;MbMasterRequest req={0,0,1,NULL,0};
    uint16_t size=0;MbMasterToken token=0;
    setup(mode);
    assert(mbMasterStart(&m,&ep,NULL,0)==MB_MASTER_UNSUPPORTED);
    for(i=0;i<sizeof(unsupported);++i) {
        req.function=unsupported[i];
        assert(mbMasterStart(&m,&ep,&req,0)==MB_MASTER_UNSUPPORTED);
    }
    for(i=15;i<=16;++i) {
        uint8_t pdu[]={0,0,0,0,1,0};
        if(!mbMasterFunctionEnabled((uint8_t)i)) continue;
        pdu[0]=(uint8_t)i;
        assert(mbMasterStartPdu(&m,&ep,pdu,5,0)==MB_MASTER_ARGUMENT);
        assert(mbMasterStartPdu(&m,&ep,pdu,6,0)==MB_MASTER_ARGUMENT);
        pdu[4]=0;
        assert(mbMasterStartPdu(&m,&ep,pdu,6,0)==MB_MASTER_ARGUMENT);
    }
    assert(m.state==MB_MASTER_IDLE && m.token==0 && mbMasterGetTx(&m,&size,&token)==NULL);
}
static void all_functions(uint8_t mode)
{
    const uint8_t functions[]={1,2,3,4,5,6,15,16}; unsigned i;
    for(i=0;i<sizeof(functions);++i) {
        uint8_t data[]={0xff,0x00,0x12,0x34},answer[8]; MbMasterRequest req;
        setup(mode);memset(&req,0,sizeof(req));req.function=functions[i];req.address=65535;req.quantity=1;
        if(req.function>=5) {req.data=data;req.data_size=(uint16_t)(req.function==15?1:2);}
        if(req.function==15) data[0]=1;
        if(!mbMasterFunctionEnabled(req.function)) {
            uint8_t raw[10]={0};MbMasterToken previous=m.token;uint16_t size=0;MbMasterToken token=0;
            raw[0]=req.function;raw[1]=0xff;raw[2]=0xff;raw[4]=1;
            if(req.function==5u) {raw[3]=0xff;raw[4]=0;}
            if(req.function==15u || req.function==16u) {raw[5]=(uint8_t)req.data_size;memcpy(raw+6,data,req.data_size);}
            assert(mbMasterStart(&m,&ep,&req,0)==MB_MASTER_UNSUPPORTED);
            assert(mbMasterStartPdu(&m,&ep,raw,(uint16_t)(req.function>=15u?6u+req.data_size:5u),0)==MB_MASTER_UNSUPPORTED);
            assert(m.state==MB_MASTER_IDLE && m.token==previous && mbMasterGetTx(&m,&size,&token)==NULL);
            continue;
        }
        assert(mbMasterStart(&m,&ep,&req,0)==0);
        assert(mbMasterStart(&m,&ep,&req,0)==MB_MASTER_BUSY);
        {unsigned j;uint8_t saved[260];MbMasterToken token=m.token;memcpy(saved,tx,sizeof(tx));
         for(j=0;j<sizeof(functions);++j) if(!mbMasterFunctionEnabled(functions[j])) {
             MbMasterRequest disabled=req;uint8_t raw[]={0,0,0,0,1};disabled.function=functions[j];raw[0]=functions[j];
             assert(mbMasterStart(&m,&ep,&disabled,0)==MB_MASTER_BUSY);
             assert(mbMasterStartPdu(&m,&ep,raw,sizeof(raw),0)==MB_MASTER_BUSY);
             assert(m.token==token && m.state==MB_MASTER_ACTIVE && memcmp(saved,tx,sizeof(tx))==0);
         }}
        sent(5);
        if(req.function<=4) {answer[0]=req.function;answer[1]=(uint8_t)(req.function<=2?1:2);answer[2]=1;answer[3]=2;response(answer,(uint16_t)(answer[1]+2),6);}
        else {const uint8_t *p=tx+(mode==MB_MODE_RTU?1:7);memcpy(answer,p,5);response(answer,5,6);}
        {MbMasterResult r=take(MB_MASTER_SUCCESS);assert(!r.uncertain_write);assert(r.pdu!=NULL);}
        assert(mbMasterReleaseResult(&m)==0);assert(m.state==MB_MASTER_IDLE);
    }
}
#if defined(MB_FEATURE_MASTER_RTU) && MB_M_FC03
static void rtu_cases(void)
{
    const uint8_t p[]={3,2,0x12,0x34},exception[]={0x83,6};
    MbMasterRequest req={3,0,1,NULL,0}; MbMasterResult result; MbMasterToken old;
    uint16_t n; MbMasterToken token;
    setup(MB_MODE_RTU);req.quantity=10;
    assert(mbMasterStart(&m,&ep,&req,0)==0);
    {const uint8_t expected[]={1,3,0,0,0,10,0xc5,0xcd};assert(memcmp(tx,expected,8)==0);}
    mbMasterCancel(&m,1);result=take(MB_MASTER_CANCELLED);assert(!result.possibly_executed);
    mbMasterReleaseResult(&m);req.quantity=1;
    assert(mbMasterStart(&m,&ep,&req,2)==0);mbMasterGetTx(&m,&n,&token);
    response(p,sizeof(p),5);assert(!mbMasterTakeResult(&m,&result));
    mbMasterOnTx(&m,token,n,MB_MASTER_TX_SENT,0,4);assert(!mbMasterTakeResult(&m,&result));
    mbMasterOnTx(&m,token,n,MB_MASTER_TX_RELEASED,0,6);take(MB_MASTER_SUCCESS);mbMasterReleaseResult(&m);
    assert(mbMasterStart(&m,&ep,&req,10)==0);sent(11);response(exception,sizeof(exception),12);
    result=take(MB_MASTER_EXCEPTION);assert(result.exception==6);mbMasterReleaseResult(&m);
    assert(mbMasterStart(&m,&ep,&req,20)==0);sent(21);old=m.token;
    n=rtu(p,sizeof(p));frame[n-1]^=1;
    assert(mbMasterOnRtuRx(&m,m.token,frame,n,3,22)==MB_MASTER_FRAME_INVALID);
    mbMasterPoll(&m,50);assert(!mbMasterTakeResult(&m,&result));
    mbMasterPoll(&m,51);take(MB_MASTER_TIMEOUT);mbMasterReleaseResult(&m);
    assert(m.state==MB_MASTER_RECOVERING);assert(mbMasterStart(&m,&ep,&req,52)==MB_MASTER_BUSY);
    mbMasterOnTransportReady(&m,old);assert(m.state==MB_MASTER_IDLE);
    assert(mbMasterStart(&m,&ep,&req,60)==0);sent(61);
    mbMasterOnTx(&m,old,8,MB_MASTER_TX_ERROR,7,62);assert(!m.pending);
    n=rtu(p,sizeof(p));assert(mbMasterOnRtuRx(&m,old,frame,n,3,62)==0);
    mbMasterCancel(&m,63);take(MB_MASTER_CANCELLED);mbMasterReleaseResult(&m);mbMasterOnTransportReady(&m,m.token);
    assert(mbMasterStart(&m,&ep,&req,UINT32_MAX-10u)==0);sent(UINT32_MAX-5u);
    mbMasterPoll(&m,24);take(MB_MASTER_TIMEOUT);mbMasterReleaseResult(&m);mbMasterOnTransportReady(&m,m.token);
    req.address=65535;req.quantity=2;assert(mbMasterStart(&m,&ep,&req,0)==MB_MASTER_ARGUMENT);
    req.address=0;req.quantity=126;assert(mbMasterStart(&m,&ep,&req,0)==MB_MASTER_ARGUMENT);
    req.quantity=1;assert(mbMasterStart(&m,&ep,&req,0)==0);mbMasterGetTx(&m,&n,&token);
    mbMasterCancel(&m,1);assert(!mbMasterTakeResult(&m,&result));
    mbMasterOnTransportReady(&m,token);assert(m.leased);
    mbMasterOnTx(&m,token,1,MB_MASTER_TX_RELEASED,0,2);take(MB_MASTER_CANCELLED);mbMasterReleaseResult(&m);
    mbMasterOnTransportReady(&m,token);
    assert(mbMasterStart(&m,&ep,&req,0)==0);sent(1);
    memset(frame,0,sizeof(frame));assert(mbMasterOnRtuRx(&m,m.token,frame,257,3,2)==MB_MASTER_FRAME_INVALID);
    mbMasterPoll(&m,31);take(MB_MASTER_TIMEOUT);mbMasterReleaseResult(&m);mbMasterOnTransportReady(&m,m.token);
#if MB_M_FC06
    {uint8_t value[]={0,7}; req.function=6;req.data=value;req.data_size=2;ep.unit=0;
     assert(mbMasterStart(&m,&ep,&req,0)==0);sent(1);mbMasterPoll(&m,11);
     result=take(MB_MASTER_UNCONFIRMED);assert(result.uncertain_write);mbMasterReleaseResult(&m);}
#endif
}
#endif
#if defined(MB_FEATURE_MASTER_TCP) && MB_M_FC03
static void tcp_cases(void)
{
    MbMasterRequest req={3,0,1,NULL,0}; const uint8_t p[]={3,2,0,4}; MbMasterResult r;
    setup(MB_MODE_TCP);assert(mbMasterStart(&m,&ep,&req,0)==0);sent(1);
    memcpy(frame,tx,7);frame[5]=5;memcpy(frame+7,p,4);frame[1]^=1;
    assert(mbMasterOnTcpFrame(&m,m.token,1,frame,11,2)==0);frame[1]^=1;
    assert(mbMasterOnTcpFrame(&m,m.token,2,frame,11,2)==0);
    assert(mbMasterOnTcpFrame(&m,m.token,1,frame,11,2)==1);r=take(MB_MASTER_SUCCESS);
    assert(r.pdu==frame+7);mbMasterReleaseResult(&m);
    assert(mbMasterStart(&m,&ep,&req,3)==0);sent(4);frame[5]=255;
    assert(mbMasterOnTcpFrame(&m,m.token,1,frame,11,5)==MB_MASTER_FRAME_CLOSE);
    take(MB_MASTER_BAD_RESPONSE);mbMasterReleaseResult(&m);mbMasterOnTransportReady(&m,m.token);
    m.tid_count=65536;assert(mbMasterStart(&m,&ep,&req,6)==MB_MASTER_RECONNECT);
    ep.generation=2;assert(mbMasterStart(&m,&ep,&req,6)==0);assert(m.transaction_id==0);
}
#endif
#if defined(MB_FEATURE_MASTER_RTU)
static void limits(void)
{
    const uint8_t fc[]={1,2,3,4,15,16};const uint16_t maximum[]={2000,2000,125,125,1968,123};
    uint8_t data[250];unsigned i;memset(data,0,sizeof(data));
    for(i=0;i<6;++i) {
        MbMasterRequest req;if(!mbMasterFunctionEnabled(fc[i])) continue;setup(MB_MODE_RTU);memset(&req,0,sizeof(req));req.function=fc[i];
        req.quantity=maximum[i];req.address=(uint16_t)(65536u-req.quantity);
        if(fc[i]>4) {req.data=data;req.data_size=246;}
        assert(mbMasterStart(&m,&ep,&req,0)==0);mbMasterCancel(&m,1);take(MB_MASTER_CANCELLED);mbMasterReleaseResult(&m);
        ++req.address;assert(mbMasterStart(&m,&ep,&req,2)==MB_MASTER_ARGUMENT);
        req.address=0;++req.quantity;assert(mbMasterStart(&m,&ep,&req,2)==MB_MASTER_ARGUMENT);
    }
}
#endif
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS) && defined(MB_FEATURE_MASTER_RTU)
static int custom_request(const uint8_t *p,uint16_t n,void *ctx) {(void)ctx;return n==1 || (n==2 && p[1]==7)?0:-1;}
static int custom_response(const uint8_t *p,uint16_t pn,const uint8_t *r,uint16_t rn,void *ctx)
{(void)ctx;return pn==rn && memcmp(p,r,pn)==0?0:-1;}
static void custom_cases(void)
{
    MbMasterCustomFunction c={65,false,false,custom_request,custom_response,NULL};uint8_t p[]={65,7};
    setup(MB_MODE_RTU);assert(mbMasterStartPdu(&m,&ep,p,2,0)==MB_MASTER_UNSUPPORTED);
    assert(mbMasterStartCustom(&m,&ep,&c,p,2,0)==0);sent(1);response(p,2,2);take(MB_MASTER_SUCCESS);
    mbMasterReleaseResult(&m);assert(mbMasterStartCustom(&m,&ep,&c,p,1,3)==0);
    sent(4);response(p,1,5);take(MB_MASTER_SUCCESS);
    mbMasterReleaseResult(&m);p[0]=3;c.function=3;assert(mbMasterStartCustom(&m,&ep,&c,p,2,3)==MB_MASTER_ARGUMENT);
    p[0]=65;c.function=65;c.writes=true;c.broadcast=true;
    assert(mbMasterStartCustom(&m,&ep,&c,p,2,6)==0);sent(7);mbMasterPoll(&m,37);
    assert(take(MB_MASTER_TIMEOUT).uncertain_write);mbMasterReleaseResult(&m);mbMasterOnTransportReady(&m,m.token);
    ep.unit=0;assert(mbMasterStartCustom(&m,&ep,&c,p,2,40)==0);sent(41);mbMasterPoll(&m,51);
    assert(take(MB_MASTER_UNCONFIRMED).uncertain_write);mbMasterReleaseResult(&m);
}
#endif
int main(void)
{
#if defined(MB_FEATURE_MASTER_RTU)
    request_rejections(MB_MODE_RTU);all_functions(MB_MODE_RTU);limits();
#if MB_M_FC03
    rtu_cases();
#endif
#endif
#if defined(MB_FEATURE_MASTER_TCP)
    request_rejections(MB_MODE_TCP);all_functions(MB_MODE_TCP);
#if MB_M_FC03
    tcp_cases();
#endif
#endif
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS) && defined(MB_FEATURE_MASTER_RTU)
    custom_cases();
#endif
    puts("PASS master frames, leases, cancellation, deadlines, exceptions, TCP and custom PDU");return 0;
}
