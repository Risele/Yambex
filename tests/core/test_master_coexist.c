#include "yambex.h"
#include "yambex_master.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint16_t value=123;
static const MbHoldingRegItem table[]={HREG(0,1,MB_TYPE_UINT16,&value)};
static uint8_t response[260];static uint16_t response_size;
static MbSendStatus send_response(const uint8_t *p,uint16_t n,void *ctx)
{(void)ctx;memcpy(response,p,n);response_size=n;return MB_SEND_OK;}
int main(void)
{
    MbBase slave;MbTableRefs refs=mbTableRefsInit();MbTableMap map;
    MbMaster m;MbMasterEndpoint ep;MbMasterRequest request={3,0,1,NULL,0};MbMasterResult result;
    uint8_t output[260],tx[260],rx[256],input[260];unsigned mode;bool busy=false;
    assert(mbInit(&slave,1,output,sizeof(output),send_response,NULL,NULL)==0);
    mbTableRefsSetHoldingRegs(&refs,table,1,NULL,0,NULL,0);assert(mbBuildAndBindMap(&slave,&map,&refs)==0);
    assert(mbBindBusyFlag(&slave,&busy,MB_BUSY_ALL)==0);
    for(mode=0;mode<2;++mode) {
        uint16_t n;MbMasterToken token;const uint8_t *p;
        assert(mbMasterInit(&m,tx,sizeof(tx),rx,sizeof(rx))==0);memset(&ep,0,sizeof(ep));
        ep.master=&m;ep.unit=1;ep.mode=(uint8_t)mode;ep.generation=1;ep.response_timeout_us=30;ep.total_timeout_us=100;
        assert(mbSetProtocolMode(&slave,(uint8_t)mode)==0);
        /* Slave FC06 remains available even when master FC06/TCP is pruned. */
        busy=false;value=123;
        {uint8_t write_pdu[]={6,0,0,0,77};uint16_t length;
         if(mode==0) {uint16_t crc;input[0]=1;memcpy(input+1,write_pdu,5);
             crc=mbCalculateCrc(input,6);input[6]=(uint8_t)crc;input[7]=(uint8_t)(crc>>8);length=8;}
         else {const uint8_t header[]={0,1,0,0,0,6,1};memcpy(input,header,7);memcpy(input+7,write_pdu,5);length=12;}
         mbProcessFrame(&slave,input,length);assert(value==77 && response_size==length);
         if(mode==0) {uint16_t crc;input[1]=3;input[4]=0;input[5]=1;crc=mbCalculateCrc(input,6);
             input[6]=(uint8_t)crc;input[7]=(uint8_t)(crc>>8);}
         else {input[7]=3;input[10]=0;input[11]=1;}
         mbProcessFrame(&slave,input,length);
         assert(response[mode==0?1:7]==3 && response[mode==0?4:10]==77);value=123;}
        if(!mbMasterFunctionEnabled(3)) continue;
#if !defined(MB_FEATURE_MASTER_RTU)
        if(mode==0) continue;
#endif
#if !defined(MB_FEATURE_MASTER_TCP)
        if(mode==1) continue;
#endif
        assert(mbMasterStart(&m,&ep,&request,0)==0);p=mbMasterGetTx(&m,&n,&token);
        mbMasterOnTx(&m,token,n,3,0,1);memcpy(input,p,n);mbProcessFrame(&slave,input,n);
        if(mode==0)assert(mbMasterOnRtuRx(&m,token,response,response_size,3,2)==1);
        else assert(mbMasterOnTcpFrame(&m,token,1,response,response_size,2)==1);
        assert(mbMasterTakeResult(&m,&result));assert(result.outcome==MB_MASTER_SUCCESS && result.pdu[3]==123);
        mbMasterReleaseResult(&m);busy=true;
        assert(mbMasterStart(&m,&ep,&request,3)==0);p=mbMasterGetTx(&m,&n,&token);
        mbMasterOnTx(&m,token,n,3,0,4);memcpy(input,p,n);mbProcessFrame(&slave,input,n);
        if(mode==0)mbMasterOnRtuRx(&m,token,response,response_size,3,5);
        else mbMasterOnTcpFrame(&m,token,1,response,response_size,5);
        assert(mbMasterTakeResult(&m,&result));assert(result.outcome==MB_MASTER_EXCEPTION && result.exception==6);busy=false;
    }
    puts("PASS simultaneous role linkage, RTU/TCP exchange and slave Busy");return 0;
}
