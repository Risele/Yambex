/* Independent roles on separate physical paths. No transport implementation. */
#include "yambex.h"
#include "yambex_master.h"

static uint16_t measurement;
static const MbHoldingRegItem registers[] = {
    HREG(0, 1, MB_TYPE_UINT16, &measurement)
};
static MbTableMap map;
static MbBase upper;
static MbMaster lower;
static uint8_t upper_tx[260], lower_tx[256], lower_rx[256];

int exampleCoexistInit(MbSendFn send_upper, void *transport_ctx)
{
    MbTableRefs refs = mbTableRefsInit();
    int status = mbInit(&upper, 1, upper_tx, sizeof(upper_tx),
                        send_upper, transport_ctx, NULL);
    if (status) return status;
    mbTableRefsSetHoldingRegs(&refs, registers, 1, NULL, 0, NULL, 0);
    status = mbBuildAndBindMap(&upper, &map, &refs);
    if (status) return status;
    status = mbSetProtocolMode(&upper, MB_MODE_TCP);
    if (status) return status;
    return mbMasterInit(&lower, lower_tx, sizeof(lower_tx), lower_rx, sizeof(lower_rx));
}

/* Give these to distinct transport adapters; each has exactly one owner.
 * Publish measurement under the SAME application mutex as the slave pre/post
 * request hooks. Install those hooks before starting concurrent access. */
MbBase *exampleUpperSlave(void) { return &upper; }
MbMaster *exampleLowerMaster(void) { return &lower; }
