/* One C99/C11/C++11 description; no hardware or OS is required. */
#include "yambex_xmacro.h"
#include <string.h>

typedef struct { uint8_t status; uint16_t unit; float measurement; } Channel;
static Channel channels[2];
static uint16_t command, manualValue;
static uint8_t flags;
static unsigned saved;
static void saveConfiguration(bool success, void* context)
{
    (void)context;
    if (success) ++saved; /* The product schedules persistence here. */
}

#define HOLDINGS(X) \
    X(units, 38, MB_X_HREG_FIELD_A(MB_TYPE_UINT16, channels, unit, 2), \
      MB_X_ACCESS(0,0), MB_X_CHECK(VREG_RANGE_U,1,247), MB_X_POST(MB_POST_MASK(0)), ) \
    X(measurements, 50, MB_X_HREG_FIELD_A(MB_TYPE_FLOAT, channels, measurement, 2), \
      MB_X_ACCESS(0,RO), NULL, NULL, NULL) \
    X(command, 65535, MB_X_HREG(MB_TYPE_UINT16, &command), \
      MB_X_ACCESS(0,0), MB_X_CHECK(VREG_RANGE_U,0,10), MB_X_POST(MB_POST_MASK(0)), MB_X_BROADCAST())

/* A normal row and generated rows share the same sorted table. */
static MB_TABLE(MbHoldingRegItem, holdings) = {
    HREG(0,1,MB_TYPE_UINT16,&manualValue),
    HOLDINGS(MB_X_DATA)
};
MB_X_TABLE(HOLDING_ACCESS, access, HOLDINGS);
MB_X_TABLE(HOLDING_VALIDATIONS, checks, HOLDINGS);
MB_X_TABLE(HOLDING_POST_WRITES, actions, HOLDINGS);
MB_X_TABLE(HOLDING_BROADCAST, broadcast, HOLDINGS);
static MB_TABLE(MbPostWriteHandlerItem, handlers) = {
    MB_POST_HANDLER(saveConfiguration,NULL)
};

#define COILS(X) \
    X(flags, 0, MB_X_COIL(MB_BIT_TYPE_BITFIELD8, &flags), \
      MB_X_ACCESS(0,0), MB_X_CHECK(VCOIL_MASK,0xff), NULL, )
MB_X_TABLE(COILS, coils, COILS);
MB_X_TABLE(COIL_ACCESS, bitAccess, COILS);
MB_X_TABLE(COIL_VALIDATIONS, bitChecks, COILS);

MB_DEFINE_MAP(deviceMap,
    MB_MAP_HOLDING(holdings), MB_MAP_HOLDING_ACCESS(access),
    MB_MAP_HOLDING_VALIDATIONS(checks), MB_MAP_HOLDING_POST_WRITES(actions),
    MB_MAP_HOLDING_BROADCAST(broadcast), MB_MAP_POST_HANDLERS(handlers),
    MB_MAP_COILS(coils), MB_MAP_COIL_ACCESS(bitAccess), MB_MAP_COIL_VALIDATIONS(bitChecks));

static uint8_t tx[32], response[32];
static uint16_t responseLength;
static MbSendStatus sendResponse(const uint8_t* data, uint16_t length, void* context)
{
    (void)context;
    if (length>sizeof(response)) return MB_SEND_FAILED;
    memcpy(response,data,length);
    responseLength=length;
    return MB_SEND_OK;
}
static MbProcessResult exchange(MbBase* mb, uint8_t frame[8])
{
    uint16_t crc=mbCalculateCrc(frame,6);
    frame[6]=(uint8_t)crc; frame[7]=(uint8_t)(crc>>8);
    responseLength=0;
    return mbProcessFrame(mb,frame,8);
}
int main(void)
{
    MbBase mb;
    uint8_t read[]={1,3,0,38,0,2,0,0};
    uint8_t write[]={1,6,255,255,0,7,0,0};
    uint8_t coil[]={1,5,0,3,255,0,0,0};
    uint8_t multi[]={1,16,0,38,0,2,4,0,33,0,44,0,0};
    uint16_t crc;
    channels[0].unit=11; channels[1].unit=22;
    if (mbInit(&mb,1,tx,sizeof(tx),sendResponse,0,0)!=0) return 1;
    if (MB_BIND_MAP(&mb,deviceMap)!=0) return 2;
    if (exchange(&mb,read).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 3;
    if (responseLength!=9 || response[4]!=11 || response[6]!=22) return 4;
    crc=mbCalculateCrc(multi,11); multi[11]=(uint8_t)crc; multi[12]=(uint8_t)(crc>>8);
    if (mbProcessFrame(&mb,multi,sizeof(multi)).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 11;
    if (channels[0].unit!=33 || channels[1].unit!=44 || saved!=1 || responseLength!=8) return 12;
    if (exchange(&mb,write).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 5;
    if (command!=7 || saved!=2 || responseLength!=8) return 6;
    write[5]=11;
    if (exchange(&mb,write).outcome!=MB_PROCESS_RESPONSE_ACCEPTED) return 7;
    if (responseLength!=5 || response[1]!=0x86 || response[2]!=3 || command!=7 || saved!=2) return 8;
    if (exchange(&mb,coil).outcome!=MB_PROCESS_RESPONSE_ACCEPTED || flags!=8) return 9;
    write[2]=0; write[3]=50; write[5]=1; /* Read-only measurement. */
    if (exchange(&mb,write).outcome!=MB_PROCESS_RESPONSE_ACCEPTED || responseLength!=5) return 10;
    return 0;
}
