#ifndef YAMBEX_MASTER_H
#define YAMBEX_MASTER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "yambex/mb_master_config.h"
#include "yambex/mb_protocol.h"
#if defined(MB_FEATURE_MASTER)
#ifdef __cplusplus
extern "C" {
#endif

typedef uint64_t MbMasterToken;
typedef enum { MB_MASTER_OK = 0, MB_MASTER_BUSY = -1, MB_MASTER_ARGUMENT = -2,
    MB_MASTER_CAPACITY = -3, MB_MASTER_UNSUPPORTED = -4, MB_MASTER_RECONNECT = -5 } MbMasterStartStatus;
typedef enum { MB_MASTER_SUCCESS, MB_MASTER_EXCEPTION, MB_MASTER_TIMEOUT,
    MB_MASTER_TRANSPORT_ERROR, MB_MASTER_CANCELLED, MB_MASTER_BAD_RESPONSE,
    MB_MASTER_UNCONFIRMED } MbMasterOutcome;
typedef enum { MB_MASTER_IDLE, MB_MASTER_ACTIVE, MB_MASTER_FINISHING,
    MB_MASTER_RESULT, MB_MASTER_RECOVERING } MbMasterState;
typedef enum { MB_MASTER_FRAME_ERROR_NONE, MB_MASTER_FRAME_ERROR_RTU,
    MB_MASTER_FRAME_ERROR_PDU, MB_MASTER_FRAME_ERROR_MBAP } MbMasterFrameError;
enum { MB_MASTER_TX_SENT = 1, MB_MASTER_TX_RELEASED = 2, MB_MASTER_TX_ERROR = 4 };
enum { MB_MASTER_RX_START = 1, MB_MASTER_RX_END = 2, MB_MASTER_RX_BAD_GAP = 4 };
enum { MB_MASTER_FRAME_IGNORED = 0, MB_MASTER_FRAME_RETAINED = 1,
    MB_MASTER_FRAME_INVALID = -1, MB_MASTER_FRAME_CLOSE = -2 };

typedef struct MbMaster MbMaster;
typedef struct {
    MbMaster *master;
    const void *path; /* Stable application identity, never dereferenced. */
    uint32_t generation; /* TCP connection generation, nonzero. */
    uint32_t response_timeout_us, total_timeout_us, broadcast_pause_us;
    uint8_t mode, unit;
    bool ignore_tcp_unit;
} MbMasterEndpoint;

#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
typedef struct {
    uint8_t function;
    bool writes, broadcast;
    /* Pure, bounded checks. request() runs before acceptance. response() may
       read the immutable original PDU; zero means valid. No retained pointers. */
    int (*request)(const uint8_t *pdu, uint16_t size, void *ctx);
    int (*response)(const uint8_t *request, uint16_t request_size,
                    const uint8_t *response, uint16_t response_size, void *ctx);
    void *ctx;
} MbMasterCustomFunction;
/* Descriptor and ctx remain valid/unchanged until the operation is released
 * and transport recovery is complete. StartCustom retains the descriptor. */
#endif

typedef struct {
    uint8_t function;
    uint16_t address, quantity; /* FC05/06 use quantity=1. */
    const uint8_t *data; /* Wire-order registers or LSB-first packed coils. */
    uint16_t data_size;
} MbMasterRequest;

typedef struct {
    MbMasterOutcome outcome;
    MbMasterToken token;
    const void *path;
    uint32_t generation, started_us, completed_us;
    uint16_t accepted_bytes;
    uint8_t exception;
    /* uncertain_write: a possibly transmitted write without success confirmation,
       including every exception and broadcast. No automatic retry is implied. */
    bool possibly_executed, uncertain_write, needs_recovery;
    const uint8_t *pdu; /* Borrowed until mbMasterReleaseResult. */
    uint16_t pdu_size;
    int transport_error;
    uint32_t invalid_frames;
    MbMasterFrameError last_frame_error;
} MbMasterResult;

#if defined(MB_FEATURE_MASTER_STATS)
typedef struct { uint32_t started, succeeded, timeouts, invalid_frames, exceptions; } MbMasterStats;
#endif

struct MbMaster {
    uint8_t *tx, *rx;
    uint16_t tx_capacity, rx_capacity, tx_size, rx_size, pdu_size;
    MbMasterState state;
    MbMasterEndpoint endpoint;
    MbMasterToken token;
#if defined(MB_FEATURE_MASTER_TCP)
    uint32_t tid_generation, tid_count;
    uint16_t transaction_id;
#endif
    uint32_t started_us, sent_us, response_us;
    uint16_t address, quantity;
    uint8_t function;
    bool writes, leased, sent, pending, taken, recovery_ready, rx_dropped, rx_open;
    bool response_ready;
    const uint8_t *response;
    uint16_t response_size;
    uint8_t response_exception;
    MbMasterResult result;
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
    const MbMasterCustomFunction *custom;
#endif
#if defined(MB_FEATURE_MASTER_STATS)
    MbMasterStats stats;
#endif
};

/* One owner only. Call Init once on an idle object with distinct TX/RX storage.
 * TCP borrows complete external RX frames; its rx argument may be NULL/0.
 * Events and pointers must outlive their documented lease. No function waits.
 * Deliver queued hardware events in timestamp order before polling deadlines.
 */
int mbMasterInit(MbMaster *, uint8_t *tx, uint16_t tx_capacity, uint8_t *rx, uint16_t rx_capacity);
int mbMasterStart(MbMaster *, const MbMasterEndpoint *, const MbMasterRequest *, uint32_t now_us);
int mbMasterStartPdu(MbMaster *, const MbMasterEndpoint *, const uint8_t *, uint16_t, uint32_t now_us);
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
int mbMasterStartCustom(MbMaster *, const MbMasterEndpoint *, const MbMasterCustomFunction *,
                        const uint8_t *pdu, uint16_t size, uint32_t now_us);
#endif
/* GetTx leases the complete frame until OnTx(RELEASED). It does NOT send it.
 * Repeated calls before TX_SENT return the same frame; the adapter tracks
 * initiation/accepted offset and must not start a second send.
 * TX remains immutable until result release and recovery, even after RELEASED. */
const uint8_t *mbMasterGetTx(MbMaster *, uint16_t *size, MbMasterToken *token);
void mbMasterOnTx(MbMaster *, MbMasterToken, uint16_t cumulative_accepted, unsigned flags,
                  int error, uint32_t event_us);
/* RX fragments may be separate or already placed at rx+rx_size. START resets
 * that position to rx before comparing pointers. Exact placement skips copying;
 * partial source/destination overlap drops the frame. Stop UART/DMA writes while
 * processing the fragment, and keep a retained response unchanged until release.
 * START/END describe hardware frame boundaries, not a zero CRC remainder. */
int mbMasterOnRtuRx(MbMaster *, MbMasterToken, const uint8_t *, uint16_t, unsigned flags, uint32_t event_us);
/* RETAINED pins this frame while mbMasterRetainsTcpFrame() is true.
 * Normally ReleaseResult ends the lease; OnTx may discard an early candidate
 * whose timestamp predates TX_SENT. Query after events, before reusing RX. */
int mbMasterOnTcpFrame(MbMaster *, MbMasterToken, uint32_t generation,
                       const uint8_t *, uint16_t, uint32_t event_us);
bool mbMasterRetainsTcpFrame(const MbMaster *);
void mbMasterPoll(MbMaster *, uint32_t now_us);
void mbMasterCancel(MbMaster *, uint32_t now_us);
void mbMasterOnTransportReady(MbMaster *, MbMasterToken);
bool mbMasterTakeResult(MbMaster *, MbMasterResult *);
int mbMasterReleaseResult(MbMaster *);
bool mbMasterFunctionEnabled(uint8_t function);

#ifdef __cplusplus
}
#endif
#endif
#endif
