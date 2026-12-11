#include "yambex_master.h"
#if defined(MB_FEATURE_MASTER)
#include <string.h>

#if defined(MB_FEATURE_MASTER_STATS)
#define MSTAT(m, name) (++(m)->stats.name)
#else
#define MSTAT(m, name) ((void)(m))
#endif
#if MB_M_STANDARD || defined(MB_FEATURE_MASTER_TCP)
static uint16_t read16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0] * 256u + p[1]); }
static void put16(uint8_t *p, uint16_t n) { p[0]=(uint8_t)(n>>8); p[1]=(uint8_t)n; }
#endif
static bool elapsed(uint32_t now, uint32_t start, uint32_t duration) { return (uint32_t)(now-start)>=duration; }
static bool interval(uint32_t n) { return n>0u && n<UINT32_C(0x80000000); }
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS) || (defined(MB_FEATURE_MASTER_RTU) && MB_M_STANDARD)
static bool builtin(uint8_t fc) { return (fc>=1u && fc<=6u) || fc==15u || fc==16u; }
#endif
static void bad_frame(MbMaster *m,MbMasterFrameError reason)
{++m->result.invalid_frames;m->result.last_frame_error=reason;MSTAT(m,invalid_frames);}
bool mbMasterFunctionEnabled(uint8_t fc)
{
    switch(fc) {
#if !defined(MB_MASTER_DISABLE_FC01)
    case 1: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC02)
    case 2: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC03)
    case 3: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC04)
    case 4: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC05)
    case 5: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC06)
    case 6: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC15)
    case 15: return true;
#endif
#if !defined(MB_MASTER_DISABLE_FC16)
    case 16: return true;
#endif
    default: return false;
    }
}
int mbMasterInit(MbMaster *m, uint8_t *tx, uint16_t tc, uint8_t *rx, uint16_t rc)
{
    if (!m || !tx || tc<8u || (rc && !rx) || (rx && tx==rx)) return MB_MASTER_ARGUMENT;
    memset(m,0,sizeof(*m)); m->tx=tx; m->tx_capacity=tc; m->rx=rx; m->rx_capacity=rc;
    return MB_MASTER_OK;
}
static int endpoint_ok(MbMaster *m, const MbMasterEndpoint *e)
{
    if (!m || !e || e->master!=m || !m->tx) return MB_MASTER_ARGUMENT;
    if (m->state!=MB_MASTER_IDLE) return MB_MASTER_BUSY;
    if (!interval(e->response_timeout_us) || !interval(e->total_timeout_us) ||
        e->broadcast_pause_us>=UINT32_C(0x80000000)) return MB_MASTER_ARGUMENT;
    if (m->token==UINT64_MAX) return MB_MASTER_ARGUMENT;
    if(e->mode==MB_MODE_RTU) {
#if defined(MB_FEATURE_MASTER_RTU)
        if(e->unit>247u || !m->rx || m->rx_capacity<5u ||
           (!e->unit && !interval(e->broadcast_pause_us))) return MB_MASTER_ARGUMENT;
#else
        return MB_MASTER_UNSUPPORTED;
#endif
    } else if(e->mode==MB_MODE_TCP) {
#if defined(MB_FEATURE_MASTER_TCP)
        if(!e->generation) return MB_MASTER_ARGUMENT;
        if(m->tid_generation==e->generation && m->tid_count>=65536u) return MB_MASTER_RECONNECT;
#else
        return MB_MASTER_UNSUPPORTED;
#endif
    } else return MB_MASTER_ARGUMENT;
    return MB_MASTER_OK;
}
static int check_pdu(const uint8_t *p, uint16_t n, uint16_t *address, uint16_t *quantity)
{
#if MB_M_STANDARD
    uint8_t fc; uint16_t q;
    if(!p || n<1u || n>253u) return MB_MASTER_ARGUMENT;
    fc=p[0];
    if(!mbMasterFunctionEnabled(fc)) return MB_MASTER_UNSUPPORTED;
    if(n<5u) return MB_MASTER_ARGUMENT;
    *address=read16(p+1); q=read16(p+3);
    switch(fc) {
#if MB_M_READ
#if MB_M_FC01
    case 1:
#endif
#if MB_M_FC02
    case 2:
#endif
#if MB_M_FC03
    case 3:
#endif
#if MB_M_FC04
    case 4:
#endif
    {
        if(n!=5u || q==0u || q>MB_M_READ_LIMIT(fc)) return MB_MASTER_ARGUMENT;
        break;
    }
#endif
#if MB_M_SINGLE_WRITE
#if MB_M_FC05
    case 5:
#endif
#if MB_M_FC06
    case 6:
#endif
        if(n!=5u) return MB_MASTER_ARGUMENT;
#if MB_M_FC05
        if(fc==5u && q!=0u && q!=0xff00u) return MB_MASTER_ARGUMENT;
#endif
        q=1u; break;
#endif
#if MB_M_MULTI_WRITE
#if MB_M_FC15
    case 15:
#endif
#if MB_M_FC16
    case 16:
#endif
    {
        uint16_t bytes;
        if(n<6u || q==0u) return MB_MASTER_ARGUMENT;
#if MB_M_FC15
        if(fc==15u) {
            if(q>1968u) return MB_MASTER_ARGUMENT;
            bytes=(uint16_t)((q+7u)/8u);
            if(q%8u && (p[n-1] & (uint8_t)(0xffu<<(q%8u)))) return MB_MASTER_ARGUMENT;
        }
#if MB_M_FC16
        else
#endif
#endif
#if MB_M_FC16
        {
            if(q>123u) return MB_MASTER_ARGUMENT;
            bytes=(uint16_t)(q*2u);
        }
#endif
        if(p[5]!=bytes || n!=6u+bytes) return MB_MASTER_ARGUMENT;
        break;
    }
#endif
    default: return MB_MASTER_UNSUPPORTED;
    }
    if((uint32_t)*address+q>65536u) return MB_MASTER_ARGUMENT;
    *quantity=q; return MB_MASTER_OK;
#else
    (void)p;(void)n;(void)address;(void)quantity;
    return MB_MASTER_UNSUPPORTED;
#endif
}

static int start_pdu(MbMaster *m, const MbMasterEndpoint *e, const uint8_t *p, uint16_t n,
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
                     const MbMasterCustomFunction *custom,
#endif
                     uint32_t now)
{
    int status=endpoint_ok(m,e); uint16_t addr=0,q=0,offset,total;
#if MB_M_WRITE_OUTCOME
    bool writes;
#endif
    if(status) return status;
    if(!p || !n || n>253u || p[0]==0u || p[0]>127u) return MB_MASTER_ARGUMENT;
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
    if(custom) {
        if(builtin(p[0]) || custom->function!=p[0] || !custom->request || !custom->response)
            return MB_MASTER_ARGUMENT;
        if(custom->request(p,n,custom->ctx)) return MB_MASTER_ARGUMENT;
        writes=custom->writes;
    } else
#endif
    {
        status=check_pdu(p,n,&addr,&q); if(status) return status;
#if MB_M_WRITE
        writes=p[0]>=5u;
#elif MB_M_WRITE_OUTCOME
        writes=false;
#endif
    }
#if defined(MB_FEATURE_MASTER_RTU)
    if(e->mode==MB_MODE_RTU && !e->unit) {
#if MB_M_WRITE_OUTCOME
        if(!writes) return MB_MASTER_ARGUMENT;
#else
        return MB_MASTER_ARGUMENT;
#endif
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
        if(custom && !custom->broadcast) return MB_MASTER_ARGUMENT;
#endif
    }
#endif
    offset=(uint16_t)MB_M_PDU_OFFSET(e->mode);
    total=(uint16_t)(n+offset+MB_M_TRAILER_SIZE(e->mode));
    if(total>m->tx_capacity) return MB_MASTER_CAPACITY;
#if defined(MB_FEATURE_MASTER_RTU) && MB_M_STANDARD
    if(e->mode==MB_MODE_RTU && e->unit && builtin(p[0])) {
        uint16_t required;
        switch(p[0]) {
#if MB_M_READ_BITS
#if MB_M_FC01
    case 1:
#endif
#if MB_M_FC02
    case 2:
#endif
            required=(uint16_t)((q+7u)/8u+5u);break;
#endif
#if MB_M_READ_REGS
#if MB_M_FC03
    case 3:
#endif
#if MB_M_FC04
    case 4:
#endif
            required=(uint16_t)(q*2u+5u);break;
#endif
#if MB_M_WRITE
#if MB_M_FC05
    case 5:
#endif
#if MB_M_FC06
    case 6:
#endif
#if MB_M_FC15
    case 15:
#endif
#if MB_M_FC16
    case 16:
#endif
            required=8u;break;
#endif
        default:return MB_MASTER_UNSUPPORTED;
        }
        if(required>m->rx_capacity) return MB_MASTER_CAPACITY;
    }
#endif
    memmove(m->tx+offset,p,n); /* Also accepts a group built directly in TX. */
    m->endpoint=*e; m->started_us=now; ++m->token; m->tx_size=total; m->pdu_size=n;
    m->address=addr; m->quantity=q; m->function=m->tx[offset];
#if MB_M_WRITE_OUTCOME
    m->writes=writes;
#endif
    m->leased=false; m->sent=false; m->pending=false; m->taken=false;
    m->recovery_ready=false;
#if defined(MB_FEATURE_MASTER_RTU)
    m->rx_dropped=false; m->rx_open=false; m->rx_size=0;
#endif
    m->response_ready=false; m->response=NULL; m->response_size=0;
    memset(&m->result,0,sizeof(m->result));
    m->result.token=m->token; m->result.path=e->path;
#if defined(MB_FEATURE_MASTER_TCP)
    m->result.generation=e->generation;
#endif
    m->result.started_us=now;
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
    m->custom=custom;
#endif
#if defined(MB_FEATURE_MASTER_TCP)
#if defined(MB_FEATURE_MASTER_RTU)
    if(e->mode==MB_MODE_TCP)
#endif
    {
        if(m->tid_generation!=e->generation) { m->tid_generation=e->generation; m->tid_count=0; }
        m->transaction_id=(uint16_t)m->tid_count++;
        put16(m->tx,m->transaction_id); put16(m->tx+2,0); put16(m->tx+4,(uint16_t)(n+1u));
        m->tx[6]=e->unit;
    }
#if defined(MB_FEATURE_MASTER_RTU)
    else
#endif
#endif
#if defined(MB_FEATURE_MASTER_RTU)
    {
        uint16_t crc;
        m->tx[0]=e->unit; crc=mbCalculateCrc(m->tx,(uint16_t)(total-2u));
        m->tx[total-2u]=(uint8_t)crc; m->tx[total-1u]=(uint8_t)(crc>>8);
    }
#endif
    m->state=MB_MASTER_ACTIVE; MSTAT(m,started); return MB_MASTER_OK;
}
int mbMasterStartPdu(MbMaster *m,const MbMasterEndpoint *e,const uint8_t *p,uint16_t n,uint32_t now)
{
    return start_pdu(m,e,p,n,
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
                     NULL,
#endif
                     now);
}
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
int mbMasterStartCustom(MbMaster *m,const MbMasterEndpoint *e,const MbMasterCustomFunction *c,
                        const uint8_t *p,uint16_t n,uint32_t now)
{ if(!c) return MB_MASTER_ARGUMENT; return start_pdu(m,e,p,n,c,now); }
#endif
int mbMasterStart(MbMaster *m,const MbMasterEndpoint *e,const MbMasterRequest *r,uint32_t now)
{
#if MB_M_STANDARD
    uint8_t *p; uint16_t off,n; int status=endpoint_ok(m,e);
    if(status) return status;
    if(!r || !mbMasterFunctionEnabled(r->function)) return MB_MASTER_UNSUPPORTED;
    off=(uint16_t)MB_M_PDU_OFFSET(e->mode);
    switch(r->function) {
#if MB_M_READ
#if MB_M_FC01
    case 1:
#endif
#if MB_M_FC02
    case 2:
#endif
#if MB_M_FC03
    case 3:
#endif
#if MB_M_FC04
    case 4:
#endif
        if(r->data_size) return MB_MASTER_ARGUMENT;
        n=5u;break;
#endif
#if MB_M_SINGLE_WRITE
#if MB_M_FC05
    case 5:
#endif
#if MB_M_FC06
    case 6:
#endif
        if(r->quantity!=1u || r->data_size!=2u || !r->data) return MB_MASTER_ARGUMENT;
        n=5u;break;
#endif
#if MB_M_MULTI_WRITE
#if MB_M_FC15
    case 15:
#endif
#if MB_M_FC16
    case 16:
#endif
        if(r->data_size>246u || !r->data || !r->data_size) return MB_MASTER_ARGUMENT;
        n=(uint16_t)(6u+r->data_size);break;
#endif
    default:return MB_MASTER_UNSUPPORTED;
    }
    if((uint32_t)off+n+MB_M_TRAILER_SIZE(e->mode)>m->tx_capacity) return MB_MASTER_CAPACITY;
    p=m->tx+off;
    /* Copy payload first, supporting overlap with the current TX storage. */
#if MB_M_WRITE
    if(r->function>=5u) memmove(p+MB_M_WRITE_DATA_OFFSET(r->function),r->data,r->data_size);
#endif
    p[0]=r->function; put16(p+1,r->address);
#if MB_M_READ || MB_M_MULTI_WRITE
#if MB_M_SINGLE_WRITE
#if MB_M_READ && MB_M_MULTI_WRITE
    if(r->function<=4u || r->function>=15u)
#elif MB_M_READ
    if(r->function<=4u)
#else
    if(r->function>=15u)
#endif
#endif
    put16(p+3,r->quantity);
#endif
#if MB_M_MULTI_WRITE
    if(r->function>=15u) p[5]=(uint8_t)r->data_size;
#endif
    return mbMasterStartPdu(m,e,p,n,now);
#else
    int status=endpoint_ok(m,e);
    (void)r;(void)now;
    return status?status:MB_MASTER_UNSUPPORTED;
#endif
}

const uint8_t *mbMasterGetTx(MbMaster *m,uint16_t *size,MbMasterToken *token)
{
    if(!m || !size || !token || m->state!=MB_MASTER_ACTIVE || m->pending || m->sent) return NULL;
    m->leased=true; *size=m->tx_size; *token=m->token; return m->tx;
}
static void finish(MbMaster *m,MbMasterOutcome outcome,uint32_t now)
{
    if(m->pending) return;
    m->pending=true; m->result.outcome=outcome; m->result.completed_us=now;
    m->result.possibly_executed=m->leased || m->sent || m->result.accepted_bytes!=0u;
#if MB_M_WRITE_OUTCOME
    /* An exception confirms the response, not absence of side effects.
       A device may fail after a partial write; a gateway may lose its reply.
       Conservatively retain uncertainty for every unsuccessful sent write. */
    m->result.uncertain_write=m->writes && m->result.possibly_executed && outcome!=MB_MASTER_SUCCESS;
#endif
    m->result.needs_recovery=(outcome==MB_MASTER_TIMEOUT || outcome==MB_MASTER_CANCELLED ||
        outcome==MB_MASTER_TRANSPORT_ERROR || outcome==MB_MASTER_BAD_RESPONSE) && m->result.possibly_executed;
    if(outcome==MB_MASTER_SUCCESS) MSTAT(m,succeeded);
    if(outcome==MB_MASTER_EXCEPTION) MSTAT(m,exceptions);
    if(outcome==MB_MASTER_TIMEOUT) MSTAT(m,timeouts);
    m->state=m->leased ? MB_MASTER_FINISHING:MB_MASTER_RESULT;
}
static void accept_response(MbMaster *m)
{
    if(!m->response_ready || !m->sent || m->pending) return;
    if((uint32_t)(m->response_us-m->sent_us)>=UINT32_C(0x80000000)) {
        /* The candidate predates the completed request, not its deadline.
           Drop it without completing the operation. A TCP adapter observes
           the end of this lease through mbMasterRetainsTcpFrame(). */
        m->response_ready=false; m->response=NULL; m->response_size=0;
        m->response_exception=0;
        return;
    }
    if(elapsed(m->response_us,m->sent_us,m->endpoint.response_timeout_us) ||
       elapsed(m->response_us,m->started_us,m->endpoint.total_timeout_us)) {
        finish(m,MB_MASTER_TIMEOUT,m->response_us); return;
    }
    m->result.pdu=m->response; m->result.pdu_size=m->response_size;
    m->result.exception=m->response_exception;
    finish(m,m->response_exception ? MB_MASTER_EXCEPTION:MB_MASTER_SUCCESS,m->response_us);
}
void mbMasterOnTx(MbMaster *m,MbMasterToken token,uint16_t accepted,unsigned flags,int error,uint32_t now)
{
    if(!m || token!=m->token || (m->state!=MB_MASTER_ACTIVE && m->state!=MB_MASTER_FINISHING)) return;
    if(accepted<m->result.accepted_bytes || accepted>m->tx_size) return;
    m->result.accepted_bytes=accepted;
    if(flags&MB_MASTER_TX_ERROR) { m->result.transport_error=error; finish(m,MB_MASTER_TRANSPORT_ERROR,now); }
    if((flags&MB_MASTER_TX_SENT) && !m->sent && !m->pending) {
        if(accepted!=m->tx_size) { m->result.transport_error=error; finish(m,MB_MASTER_TRANSPORT_ERROR,now); }
        else { m->sent=true; m->sent_us=now; accept_response(m); }
    }
    if(flags&MB_MASTER_TX_RELEASED) m->leased=false;
    if(m->pending && !m->leased) m->state=MB_MASTER_RESULT;
}
static int inspect(MbMaster *m,const uint8_t *p,uint16_t n,uint32_t now)
{
#if MB_M_WRITE_OUTCOME
    const uint8_t *request=m->tx+MB_M_PDU_OFFSET(m->endpoint.mode);
#endif
    uint8_t exception=0;
    if((uint32_t)(now-m->started_us)>=UINT32_C(0x80000000) ||
       (m->sent && (uint32_t)(now-m->sent_us)>=UINT32_C(0x80000000)))
        return MB_MASTER_FRAME_IGNORED;
    if(!n) return MB_MASTER_FRAME_INVALID;
    if(p[0]==(uint8_t)(m->function|0x80u)) {
        if(n!=2u || !p[1]) return MB_MASTER_FRAME_INVALID;
        exception=p[1];
    } else {
        if(p[0]!=m->function) return MB_MASTER_FRAME_INVALID;
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
        if(m->custom) {
            if(m->custom->response(request,m->pdu_size,p,n,m->custom->ctx)) return MB_MASTER_FRAME_INVALID;
        } else
#endif
        {
            switch(m->function) {
#if MB_M_READ
#if MB_M_FC01
    case 1:
#endif
#if MB_M_FC02
    case 2:
#endif
#if MB_M_FC03
    case 3:
#endif
#if MB_M_FC04
    case 4:
#endif
            {
#if MB_M_READ_BITS && MB_M_READ_REGS
                uint16_t bytes=(uint16_t)(m->function<=2u ? (m->quantity+7u)/8u:m->quantity*2u);
#elif MB_M_READ_BITS
                uint16_t bytes=(uint16_t)((m->quantity+7u)/8u);
#else
                uint16_t bytes=(uint16_t)(m->quantity*2u);
#endif
                if(n!=bytes+2u || p[1]!=bytes) return MB_MASTER_FRAME_INVALID;
#if MB_M_READ_BITS
                if(m->function<=2u && m->quantity%8u && (p[n-1u] & (uint8_t)(0xffu<<(m->quantity%8u))))
                    return MB_MASTER_FRAME_INVALID;
#endif
                break;
            }
#endif
#if MB_M_WRITE
#if MB_M_FC05
    case 5:
#endif
#if MB_M_FC06
    case 6:
#endif
#if MB_M_FC15
    case 15:
#endif
#if MB_M_FC16
    case 16:
#endif
                if(n!=5u || memcmp(p+1,request+1,4u)!=0) return MB_MASTER_FRAME_INVALID;
                break;
#endif
            default:return MB_MASTER_FRAME_INVALID;
            }
        }
    }
    m->response=p; m->response_size=n; m->response_us=now;
    m->response_exception=exception; m->response_ready=true; accept_response(m);
    return MB_MASTER_FRAME_RETAINED;
}
int mbMasterOnTcpFrame(MbMaster *m,MbMasterToken token,uint32_t generation,const uint8_t *p,uint16_t n,uint32_t now)
{
#if defined(MB_FEATURE_MASTER_TCP)
    int status;
    if(!m || m->state!=MB_MASTER_ACTIVE || m->pending || m->response_ready || token!=m->token ||
       generation!=m->endpoint.generation || m->endpoint.mode!=MB_MODE_TCP) return MB_MASTER_FRAME_IGNORED;
    if(!p || n<8u || n>260u || read16(p+4)!=n-6u || read16(p+2)!=0u) {
        bad_frame(m,MB_MASTER_FRAME_ERROR_MBAP); finish(m,MB_MASTER_BAD_RESPONSE,now); m->result.needs_recovery=true;
        return MB_MASTER_FRAME_CLOSE;
    }
    if(read16(p)!=m->transaction_id || (!m->endpoint.ignore_tcp_unit && p[6]!=m->endpoint.unit))
        return MB_MASTER_FRAME_IGNORED;
    status=inspect(m,p+7,(uint16_t)(n-7u),now);
    if(status<0) bad_frame(m,MB_MASTER_FRAME_ERROR_PDU);
    return status;
#else
    (void)m;(void)token;(void)generation;(void)p;(void)n;(void)now; return MB_MASTER_FRAME_IGNORED;
#endif
}
bool mbMasterRetainsTcpFrame(const MbMaster *m)
{
#if defined(MB_FEATURE_MASTER_TCP)
    return m && m->endpoint.mode==MB_MODE_TCP && m->response!=NULL;
#else
    (void)m;return false;
#endif
}
int mbMasterOnRtuRx(MbMaster *m,MbMasterToken token,const uint8_t *p,uint16_t n,unsigned flags,uint32_t now)
{
#if defined(MB_FEATURE_MASTER_RTU)
    int status;
    if(!m || m->state!=MB_MASTER_ACTIVE || m->pending || m->response_ready || token!=m->token ||
       m->endpoint.mode!=MB_MODE_RTU || !m->endpoint.unit) return MB_MASTER_FRAME_IGNORED;
    if(flags&MB_MASTER_RX_START) { m->rx_size=0; m->rx_dropped=false; m->rx_open=true; }
    if(!m->rx_open) return MB_MASTER_FRAME_IGNORED;
    if(flags&MB_MASTER_RX_BAD_GAP) m->rx_dropped=true;
    if((n && !p) || n>m->rx_capacity-m->rx_size) m->rx_dropped=true;
    if(!m->rx_dropped && n) {
        uint8_t *destination=m->rx+m->rx_size;
        if(p!=destination) {
            uintptr_t source_addr=(uintptr_t)p, destination_addr=(uintptr_t)destination;
            /* Subtraction avoids overflow when checking the two spans. */
            if(source_addr>=destination_addr ? source_addr-destination_addr<n :
                                               destination_addr-source_addr<n) {
                m->rx_dropped=true;
            } else {
                memcpy(destination,p,n);
            }
        }
        if(!m->rx_dropped) m->rx_size=(uint16_t)(m->rx_size+n);
    }
    if(!(flags&MB_MASTER_RX_END)) return MB_MASTER_FRAME_IGNORED;
    m->rx_open=false;
    if(m->rx_dropped || m->rx_size<4u || m->rx_size>256u || mbCalculateCrc(m->rx,m->rx_size)!=0u) {
        bad_frame(m,MB_MASTER_FRAME_ERROR_RTU); return MB_MASTER_FRAME_INVALID;
    }
    if(m->rx[0]!=m->endpoint.unit) return MB_MASTER_FRAME_IGNORED;
    status=inspect(m,m->rx+1,(uint16_t)(m->rx_size-3u),now);
    if(status<0) bad_frame(m,MB_MASTER_FRAME_ERROR_PDU);
    return status;
#else
    (void)m;(void)token;(void)p;(void)n;(void)flags;(void)now;return MB_MASTER_FRAME_IGNORED;
#endif
}
void mbMasterPoll(MbMaster *m,uint32_t now)
{
    if(!m || m->state!=MB_MASTER_ACTIVE || m->pending) return;
#if MB_M_BROADCAST
    if(m->sent && m->endpoint.mode==MB_MODE_RTU && !m->endpoint.unit &&
       elapsed(now,m->sent_us,m->endpoint.broadcast_pause_us) &&
       !elapsed(m->sent_us+m->endpoint.broadcast_pause_us,m->started_us,m->endpoint.total_timeout_us)) {
        finish(m,MB_MASTER_UNCONFIRMED,m->sent_us+m->endpoint.broadcast_pause_us); return;
    }
#endif
    if(elapsed(now,m->started_us,m->endpoint.total_timeout_us) ||
       (m->sent &&
#if MB_M_BROADCAST
        !(m->endpoint.mode==MB_MODE_RTU && !m->endpoint.unit) &&
#endif
        elapsed(now,m->sent_us,m->endpoint.response_timeout_us))) finish(m,MB_MASTER_TIMEOUT,now);
}
void mbMasterCancel(MbMaster *m,uint32_t now)
{ if(m && m->state==MB_MASTER_ACTIVE) finish(m,MB_MASTER_CANCELLED,now); }
void mbMasterOnTransportReady(MbMaster *m,MbMasterToken token)
{
    if(!m || token!=m->token || m->leased || !m->pending) return;
    m->recovery_ready=true;
    if(m->state==MB_MASTER_RECOVERING) m->state=MB_MASTER_IDLE;
}
bool mbMasterTakeResult(MbMaster *m,MbMasterResult *r)
{
    if(!m || !r || m->state!=MB_MASTER_RESULT || m->taken) return false;
    *r=m->result; m->taken=true; return true;
}
int mbMasterReleaseResult(MbMaster *m)
{
    if(!m || m->state!=MB_MASTER_RESULT || !m->taken) return MB_MASTER_BUSY;
    m->response=NULL; m->response_ready=false; m->result.pdu=NULL; m->result.pdu_size=0;
    m->state=(m->result.needs_recovery && !m->recovery_ready) ? MB_MASTER_RECOVERING:MB_MASTER_IDLE;
    return MB_MASTER_OK;
}
#endif
