/* Runnable protocol example. No UART, OS, or hardware assumptions. */
#include "device.h"

DeviceData deviceData;
static uint8_t tx[32], response[32];
static uint16_t responseLength;
static unsigned successfulWrites;

void configurationWritten(bool success, void* context)
{
    (void)context;
    if (success) ++successfulWrites;
}

static MbSendStatus sendResponse(const uint8_t* data, uint16_t length, void* context)
{
    uint16_t i;
    (void)context;
    if (length > sizeof(response)) return MB_SEND_FAILED;
    for (i=0; i<length; ++i) response[i]=data[i];
    responseLength=length;
    return MB_SEND_OK;
}

static MbProcessResult exchange(MbBase* mb, uint8_t frame[8])
{
    uint16_t crc=mbCalculateCrc(frame,6);
    frame[6]=(uint8_t)crc;
    frame[7]=(uint8_t)(crc>>8);
    responseLength=0;
    return mbProcessFrame(mb,frame,8);
}

int main(void)
{
    MbBase mb;
    uint8_t read[]={1,3,0,38,0,2,0,0};
    uint8_t write[]={1,6,255,255,0,7,0,0};
    deviceData.sensors[0].unit=11;
    deviceData.sensors[1].unit=22;
    if (mbInit(&mb,1,tx,sizeof(tx),sendResponse,0,0)!=0) return 1;
    if (MB_BIND_MAP(&mb,deviceMap)!=0) return 8;
    if (exchange(&mb,read).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 2;
    if (responseLength!=9 || response[2]!=4 || response[4]!=11 || response[6]!=22) return 3;
    if (exchange(&mb,write).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 4;
    if (deviceData.command!=7 || successfulWrites!=1 || responseLength!=8) return 5;
    write[5]=11; /* Runtime value validation still rejects the write. */
    if (exchange(&mb,write).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 6;
    if (responseLength!=5 || response[1]!=0x86 || response[2]!=3 || deviceData.command!=7) return 7;
    return 0;
}
