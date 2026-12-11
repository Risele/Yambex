/*
 * yambex.h
 *
 * Portable Modbus RTU Slave Library (C-style API)
 *
 * A refactored, portable Modbus RTU slave library suitable for generic 32-bit
 * microcontrollers with NO Arduino dependencies.
 *
 * DESIGN PRINCIPLES:
 * ------------------
 * 1. C implementation with C/C++ compatible public headers.
 * 2. One independently processed Modbus transport stream = one MbBase
 *    instance. Maps and application storage may be shared explicitly.
 * 3. UART driver detects frame boundaries; library validates and processes frames.
 * 4. Table-driven core dispatches requests; user context pointer may be shared across ports.
 * 5. All response data written via library buffer functions (endianness-independent).
 * 6. CRC validated via "full-frame sum == 0" method (simplest, most portable).
 *
 * RESPONSIBILITIES:
 * -----------------
 * Library:
 *   - Validate input frame length (4-256 bytes)
 *   - Validate CRC
 *   - Check slave address (including broadcast 0)
 *   - Dispatch built-in table-driven handlers by function code
 *   - Build response frame (header + data + CRC)
 *   - Call vModBusSendDataToMaster() for non-broadcast responses
 *
 * UART Driver:
 *   - Detect frame boundaries
 *   - Provide complete RTU frames
 *   - Handle RS-485 DE/RE control
 *
 * User Application:
 *   - Provide register/coil storage and per-item getter/setter logic
 *   - Implement vModBusSendDataToMaster() to send response
 *
 * THREAD SAFETY:
 *   - The core is NOT thread-safe.
 *   - External synchronization is required under FreeRTOS/multitasking.
 */

#ifndef YAMBEX_H
#define YAMBEX_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "yambex/mb_config.h"
#include "yambex/mb_config_validate.h"
#include "yambex/mb_register_item.h"
#include "yambex/mb_register_access.h"
#include "yambex/mb_table_port.h"
#include "yambex/mb_bit_item.h"
#include "yambex/mb_post_write.h"
#include "yambex/mb_register_map.h"
#include "yambex/mb_table_repeat.h"
#include "yambex/mb_log.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * ============================================================================
 * CONSTANTS AND ENUMERATIONS
 * ============================================================================
 */

#include "yambex/mb_protocol.h"

#if defined(MB_FEATURE_SERVICE_STATE)
/* Service states reported after validation and pre-request hook, before table access. */
typedef uint8_t MbServiceState;
#define MB_SERVICE_STATE_NORMAL       ((MbServiceState)MB_STATUS_OK)
#define MB_SERVICE_STATE_ACKNOWLEDGE  ((MbServiceState)MB_STATUS_ACKNOWLEDGE)
#define MB_SERVICE_STATE_BUSY         ((MbServiceState)MB_STATUS_SLAVE_DEVICE_BUSY)
#endif

/*
 * ============================================================================
 * FORWARD DECLARATIONS
 * ============================================================================
 */

#include "yambex/mb_custom_function.h"

#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
/*
 * Fixed snapshot window for buffered writes: maximum FC16 payload plus one
 * partially touched maximum-size item at each edge. The same byte window is
 * reused for coil writes. No heap or caller-owned transaction storage exists.
 */
#define MB_WRITE_TRANSACTION_REGISTER_WINDOW_BYTES \
    ((size_t)(2u * (size_t)MB_MAX_WRITE_REGS_PER_REQ + \
              2u * (size_t)MB_LONGEST_TYPE_BYTES - 4u))
#ifndef MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES
#if defined(MB_FEATURE_BIT_CALLBACKS) && !defined(MB_DISABLE_COILS)
/* Largest packed FC15 request plus two partially overwritten native scalars. */
#define MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES (246u + 2u * MB_LONGEST_BIT_TYPE_BYTES)
#else
#define MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES 246u
#endif
#endif
#if MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES < 246u || MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES > 65535u
#error "MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES must be between 246 and 65535 bytes"
#endif
#define MB_WRITE_TRANSACTION_WINDOW_BYTES \
    ((MB_WRITE_TRANSACTION_REGISTER_WINDOW_BYTES > MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES) \
        ? MB_WRITE_TRANSACTION_REGISTER_WINDOW_BYTES \
        : MB_WRITE_TRANSACTION_COIL_WINDOW_BYTES)
#define MB_WRITE_TRANSACTION_REGISTER_PAYLOAD_OFFSET \
    ((size_t)MB_LONGEST_TYPE_BYTES - 2u)
#endif

/*
 * ============================================================================
 * VALIDATION RESULT
 * ============================================================================
 */

/* Validation status codes (ordered by precedence) */
#define MB_VAL_OK                       0    /* Frame is valid */
#define MB_VAL_INVALID_LENGTH           1    /* Frame length out of range */
#define MB_VAL_CRC_ERROR                2    /* CRC validation failed */
#define MB_VAL_WRONG_ADDRESS            3    /* Slave address doesn't match */
#define MB_VAL_UNSUPPORTED_FC           4    /* Function code not supported */
#define MB_VAL_READER_ERROR             5    /* External frame reader failed */
#define MB_VAL_NOT_RUN                  0xFF /* Processing did not reach validation */

/*
 * MbValidationResult - Frame validation metadata
 *
 * Returned by mbValidateRequest() after frame validation.
 * Separates validation result from response generation.
 */
typedef struct {
    uint8_t status;                  /* Validation status (MB_VAL_*) */
    uint8_t slave_address;           /* Extracted slave address from frame */
    uint8_t function_code;           /* Extracted function code from frame */
    uint8_t is_broadcast;            /* 1 if broadcast address, 0 otherwise */
    uint16_t data_offset;            /* Offset to function-specific data in frame */
    uint16_t data_length;            /* Length of function-specific data */
} MbValidationResult;

/* Address intent only: no table lookup, access authorization or data lock. */
typedef enum {
    MB_REQUEST_AREA_COILS, MB_REQUEST_AREA_DISCRETE_INPUTS,
    MB_REQUEST_AREA_HOLDING_REGISTERS, MB_REQUEST_AREA_INPUT_REGISTERS
} MbRequestArea;
typedef enum { MB_REQUEST_READ, MB_REQUEST_WRITE } MbRequestAction;
typedef struct {
    uint16_t first_addr, count; /* Register or bit count, according to area. */
    MbRequestArea area;
    MbRequestAction action;
} MbRequestAccess;
typedef enum {
    MB_REQUEST_ACCESS_OK = 0,
    MB_REQUEST_ACCESS_UNAVAILABLE = 1, /* Custom or disabled function. */
    MB_REQUEST_ACCESS_INVALID = 2      /* Bad arguments, format or range. */
} MbRequestAccessStatus;

#if defined(MB_FEATURE_REQUEST_HOOKS)
/* Call in pre-request with its validation result and the unchanged bound frame.
 * Supports enabled FC01/02/03/04/05/06/15/16 and reader-backed frames.
 * Uses the command parser; does not recheck CRC/MBAP or grant permission.
 * On failure *access is unchanged. No pointer to the request is retained.
 * Do not call after response construction, especially with a shared buffer. */
MbRequestAccessStatus mbDescribeRequestAccess(MbBase* mb,
    const MbValidationResult* request, MbRequestAccess* access);
#endif

typedef enum {
    MB_RTU_STREAM_NOT_READY = 0,
    MB_RTU_STREAM_INVALID = 1,
    MB_RTU_STREAM_NOT_FOR_US = 2,
    MB_RTU_STREAM_PROCESSABLE = 3
} MbRtuStreamStatus;

typedef struct {
    MbRtuStreamStatus status;        /* Stream precheck result */
    uint8_t unit_or_slave;           /* RTU slave address */
    uint8_t function_code;           /* Extracted function code when available */
    uint8_t is_broadcast;            /* RTU broadcast address */
    uint8_t validation_status;       /* MB_VAL_* status closest to core validation */
} MbRtuStreamResult;

typedef struct {
    uint16_t crc;                    /* Incremental RTU CRC state */
    uint16_t len;                    /* Number of bytes observed */
    uint8_t unit_or_slave;           /* First RTU byte, once available */
    uint8_t function_code;           /* Second RTU byte, once available */
} MbRtuStreamCheck;

/* Transport callback result. Success means that the transport accepted the
 * response bytes and now owns responsibility for sending/copying them. */
typedef uint8_t MbSendStatus;
#define MB_SEND_OK             ((MbSendStatus)0u)
#define MB_SEND_FAILED         ((MbSendStatus)1u)
#define MB_SEND_NOT_ATTEMPTED  ((MbSendStatus)0xFFu)

typedef MbSendStatus (*MbSendFn)(const uint8_t* data,
                                 uint16_t length,
                                 void* send_ctx);

typedef uint8_t MbProcessOutcome;
#define MB_PROCESS_INVALID_ARGUMENT       ((MbProcessOutcome)0u)
#define MB_PROCESS_IGNORED                ((MbProcessOutcome)1u)
#define MB_PROCESS_PROCESSED_NO_RESPONSE  ((MbProcessOutcome)2u)
#define MB_PROCESS_BROADCAST_APPLIED      ((MbProcessOutcome)3u)
#define MB_PROCESS_BROADCAST_REJECTED     ((MbProcessOutcome)4u)
#define MB_PROCESS_RESPONSE_ACCEPTED      ((MbProcessOutcome)5u)
#define MB_PROCESS_RESPONSE_REJECTED      ((MbProcessOutcome)6u)
#define MB_PROCESS_INTERNAL_ERROR         ((MbProcessOutcome)7u)

typedef struct MbProcessResult {
    uint8_t outcome;              /* MB_PROCESS_* */
    uint8_t validation_status;    /* MB_VAL_* or MB_VAL_NOT_RUN */
    uint8_t exception_code;       /* MB_STATUS_*; zero when no exception was built */
    uint8_t send_status;          /* MB_SEND_* */
    uint16_t response_length;     /* Final ADU length, even when transport rejects it */
    uint8_t send_attempted;       /* send_func was called */
    uint8_t application_success;  /* Handler completed without Modbus exception */
} MbProcessResult;

#if defined(MB_FEATURE_WRITE_GUARD)
/* One immutable guard may be bound to multiple independently owned MbBase
 * instances. try_enter must atomically acquire the shared application lock
 * without waiting, returning nonzero on success. leave releases that lock.
 * The application supplies the target/RTOS synchronization primitive.
 * This protects writes to shared data, not concurrent access to one MbBase. */
typedef struct {
    uint8_t (*try_enter)(void* ctx);
    void (*leave)(void* ctx);
    void* ctx;
} MbWriteGuard;
#endif

#if defined(MB_FEATURE_EXTERNAL_BUSY)
typedef enum {
    MB_BUSY_WRITES = 0,
    MB_BUSY_ALL = 1
} MbBusyScope;
/* A short, side-effect-free state read. Synchronization belongs to the app. */
typedef bool (*MbBusyReader)(const void* ctx);
#endif

/*
 * MbPreRequestHook - Application hook called after a frame is validated and
 * before any table access or read/write handler runs. A configured write guard
 * must admit a write before this hook is called.
 *
 * Return MB_STATUS_OK to continue normal processing. Return a Modbus exception
 * code (MB_STATUS_*) to stop processing. Unicast frames receive that exception;
 * broadcast frames stay silent and are not dispatched.
 */
typedef uint8_t (*MbPreRequestHook)(MbBase* mb,
                                    const MbValidationResult* request,
                                    void* ctx);

/*
 * MbPostRequestHook - Application hook called after processing of a validated
 * request accepted for this instance completes, including RTU broadcast.
 *
 * Once MbPreRequestHook is entered, this hook is called exactly once even if
 * the pre-hook rejects the request or dispatch later returns an exception.
 * Invalid frame envelopes, bad-CRC/MBAP, foreign-address, and unsupported-function frames
 * reach neither hook. Write-guard rejection also reaches neither hook.
 * Invalid command parameters may reach the pre-hook before dispatch rejects
 * them; mbDescribeRequestAccess reports this without accessing the map.
 * The post-hook cannot alter the Modbus response; it is
 * intended for paired cleanup such as releasing an external mutex.
 */
typedef void (*MbPostRequestHook)(MbBase* mb,
                                  const MbValidationResult* request,
                                  void* ctx);

#if defined(MB_FEATURE_FRAME_READER)
typedef int8_t (*MbFrameReadFn)(uint16_t offset,
                                uint8_t* dst,
                                uint16_t len,
                                void* ctx);
#endif

/*
 * ============================================================================
 * STATISTICS
 * ============================================================================
 */

/*
 * MbStats - Runtime statistics for Modbus port
 *
 * Tracks frame and error counts. Use volatile for visibility across contexts.
 * Counters are not atomic; external synchronization is required for
 * multi-threaded access. One writer per MbBase instance is the intended model.
 */
typedef struct {
    volatile uint32_t frames_received;           /* Total frames received */
    volatile uint32_t frames_sent;               /* Responses accepted by MbSendFn */
    volatile uint32_t crc_errors;                /* CRC validation failures */
    volatile uint32_t length_errors;             /* Invalid frame length errors */
    volatile uint32_t address_errors;            /* Slave address mismatches */
    volatile uint32_t unsupported_fc_errors;     /* Unsupported function codes */
    volatile uint32_t broadcast_frames;          /* Broadcast frames received */
    volatile uint32_t exception_responses_sent;  /* Exception responses sent */
    volatile uint32_t callback_errors;           /* Callback return errors */
#if defined(MB_FEATURE_STATS_PER_FC)
    volatile uint32_t fc1_requests;              /* Validated FC1 requests */
    volatile uint32_t fc2_requests;              /* Validated FC2 requests */
    volatile uint32_t fc3_requests;              /* Validated FC3 requests */
    volatile uint32_t fc4_requests;              /* Validated FC4 requests */
    volatile uint32_t fc5_requests;              /* Validated FC5 requests */
    volatile uint32_t fc6_requests;              /* Validated FC6 requests */
    volatile uint32_t fc15_requests;             /* Validated FC15 requests */
    volatile uint32_t fc16_requests;             /* Validated FC16 requests */
#endif
#if defined(MB_FEATURE_STATS) && defined(MB_FEATURE_CUSTOM_FUNCTIONS)
    volatile uint32_t custom_function_requests;  /* Validated generic-handler requests */
#endif
} MbStats;

/*
 * STRUCTURES
 * ============================================================================
 */

/*
 * MbBase - Core Modbus RTU slave instance
 *
 * Represents ONE Modbus port. Different instances may be processed in
 * parallel only when any shared application storage, callbacks, log sink, and
 * transport state are also synchronized by the application.
 *
 * Each port has its own:
 *   - Slave address (single address per port, plus optional extra addresses)
 *   - Table-driven register map
 *   - Output buffer for responses
 *   - User context pointer (may be shared with other ports)
 */
struct MbBase {
    /* Configuration */
    uint8_t slave_address;                   /* Primary local slave address (1-247) */
#if defined(MB_FEATURE_MULTI_ADDRESS)
    uint8_t address_list[MB_ADDRESS_LIST_SIZE]; /* Extra local addresses; 0 means empty slot. */
    uint8_t active_slave_address;            /* RTU address of the current accepted frame. */
#endif
    void* user_ctx;                          /* User-defined context (shared across ports OK) */
#if defined(MB_FEATURE_WRITE_GUARD)
    const MbWriteGuard* write_guard;         /* Shared application-owned write lock, or NULL. */
#endif
#if defined(MB_FEATURE_EXTERNAL_BUSY)
    MbBusyReader busy_reader;
    const void* busy_ctx;
    MbBusyScope busy_scope;
#endif
#if defined(MB_FEATURE_REQUEST_HOOKS)
    MbPreRequestHook pre_request_hook;       /* Optional valid-frame hook before table access. */
    void* pre_request_hook_ctx;              /* User context passed to pre_request_hook. */
    MbPostRequestHook post_request_hook;     /* Optional valid-frame hook after request processing. */
    void* post_request_hook_ctx;             /* User context passed to post_request_hook. */
#endif
#if defined(MB_FEATURE_SERVICE_STATE)
    MbServiceState service_state;            /* Optional service-state gate before table dispatch. */
#endif
#if (MB_WRITE_POLICY == MB_WRITE_POLICY_BUFFERED)
    uint8_t write_transaction_window[MB_WRITE_TRANSACTION_WINDOW_BYTES];
    uint16_t write_transaction_window_length;
    uint8_t write_transaction_phase;         /* 0=idle, 1=setters/stage, 2=direct commit. */
#endif

#if defined(MB_ENABLE_TCP)
    /* Protocol Mode */
    uint8_t protocol_mode;                   /* Current mode: MB_MODE_RTU or MB_MODE_TCP */
    volatile uint8_t pending_mode;           /* Pending mode (applied at frame boundary) */

    /* TCP-specific fields */
    uint16_t tcp_transaction_id;             /* Transaction ID from MBAP header (TCP only) */
    uint8_t tcp_unit_id;                     /* Unit ID from MBAP header (TCP only) */
#endif

    /* Output buffer (provided by user) */
    uint8_t* output_buffer;                  /* Buffer for response frame */
    uint16_t output_buffer_size;             /* Total capacity of output buffer */
    uint16_t output_buffer_length;           /* Current response frame length */

    /* Internal fixed staging value for one large register item.
     * Keeping a real MbValue object makes typed callback access valid in both
     * C and C++; byte-oriented core paths use its character representation. */
    MbValue stage_value;

    /* Send function and transport-owned context (provided by user). */
    MbSendFn send_func;
    void* send_ctx;
        /* Called by library to send response frame.
         * Parameters:
         *   data   - Points to response frame bytes
         *   length - Number of bytes to send
         * Note: NOT called for broadcast frames (no response sent).
         */

    /* Request buffer (internal working state, filled by caller) */
    uint8_t* request_buffer;                 /* Points to input frame from UART driver */
    uint16_t request_buffer_length;          /* Length of input frame */
#if defined(MB_FEATURE_FRAME_READER)
    MbFrameReadFn request_reader;            /* Optional external frame reader for split buffers */
    void* request_reader_ctx;                /* User context passed to request_reader */
    uint8_t request_reader_failed;           /* Reader integration failure during current frame. */
#endif

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    mb_post_mask_t post_write_pending_mask;  /* Accumulated handlers for the current write attempt. */
    bool post_write_success;                 /* Result passed to post-write handlers. */
#endif

    /* PDU offsets (protocol dependent)
     * - request_pdu_offset: index in request_buffer where PDU starts
     * - pdu_offset: index in output_buffer where PDU should be written
     */
    uint16_t request_pdu_offset;
    uint16_t pdu_offset;

    /* Statistics */
#if defined(MB_FEATURE_STATS)
    MbStats stats;                           /* Frame and error counters */
#endif

    /* Access control state (if enabled) */
#if defined(MB_FEATURE_ACCESS_CONTROL)
    MbAccessLevel  read_access_level;                        /* Current read access level (0..MB_ACCESS_LEVEL_MAX) */
    MbAccessLevel  write_access_level;                       /* Current write access level (0..MB_ACCESS_LEVEL_MAX) */
#endif
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    uint16_t read_access_timeout_remaining;                  /* Remaining read timeout ticks */
    uint16_t write_access_timeout_remaining;                 /* Remaining write timeout ticks */
    uint16_t read_access_timeout_by_level[MB_ACCESS_LEVEL_TIMEOUT_COUNTERS];
    uint16_t write_access_timeout_by_level[MB_ACCESS_LEVEL_TIMEOUT_COUNTERS];
#endif

    /* Register map (table-driven core) */
    const MbTableMap* reg_map;
#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)
    const MbCustomFunctionItem* custom_functions;
    uint8_t custom_function_count;
#endif
};

/*
 * ============================================================================
 * INITIALIZATION
 * ============================================================================
 */

/*
 * mbInit - Initialize a Modbus RTU/TCP slave instance.
 *
 * PARAMETERS:
 *   mb              - Pointer to MbBase structure to initialize
 *   slave_address   - Primary Modbus slave address (1-247). Address 0 is RTU broadcast and is not a local address.
 *   output_buffer   - Buffer for building response frames (must be at least 12 bytes)
 *   output_size     - Total capacity of output_buffer
 *   send_func       - Transport callback that accepts or rejects response frames
 *   send_ctx        - Transport-owned context passed only to send_func
 *   user_ctx        - User-defined context (may be NULL or shared with other ports)
 *
 * NOTES:
 *   - Multiple MbBase instances may use the same send_func with different send_ctx values
 *   - Multiple MbBase instances may share the same user_ctx (for shared register tables)
 *   - Build/bind map after initialization to enable table-driven processing
 */
int8_t mbInit(MbBase* mb,
              uint8_t slave_address,
              uint8_t* output_buffer,
              uint16_t output_size,
              MbSendFn send_func,
              void* send_ctx,
              void* user_ctx);

/*
 * mbIsValidAddress - Check whether an address can be assigned to this device.
 *
 * Valid local slave addresses are 1..247. Address 0 is reserved for RTU
 * broadcast frames and cannot be configured as a device address. Addresses
 * 248..255 are reserved by Modbus and rejected.
 */
uint8_t mbIsValidAddress(uint8_t address);

/*
 * mbSetAddress - Change the primary local address of one MbBase.
 *
 * Returns 0 on success. Returns -1 and keeps the old address if mb is NULL, if
 * new_address is outside 1..247, or, with MB_FEATURE_MULTI_ADDRESS enabled, if
 * the address is already present in an extra address slot.
 */
int8_t mbSetAddress(MbBase* mb, uint8_t new_address);

/*
 * mbSetProtocolMode - Request a protocol-mode change at the next frame boundary.
 *
 * RTU is always available. TCP is accepted only when MB_ENABLE_TCP is enabled.
 * Returns 0 when the request is stored, or -1 for NULL/unsupported mode.
 */
int8_t mbSetProtocolMode(MbBase* mb, uint8_t mode);

/*
 * mbGetProtocolMode - Return the currently active protocol mode.
 *
 * A mode requested with mbSetProtocolMode() becomes active when processing of
 * the next frame begins. Returns MB_MODE_RTU/MB_MODE_TCP, or -1 for NULL.
 */
int8_t mbGetProtocolMode(const MbBase* mb);

#if defined(MB_FEATURE_WRITE_GUARD)
/* Bind while the instance is idle. NULL disables admission control. Both
 * callbacks are required; failure preserves the previous binding. The guard
 * and its context must outlive all bound instances and remain unchanged.
 * Busy unicast writes receive 0x06; busy RTU broadcasts are rejected silently.
 * The lock spans pre-hook, write validation/apply, send, post-write and
 * post-request hooks. Rejected admission runs no application hooks.
 * It does not cover deferred Flash operations after mbProcessFrame returns. */
int8_t mbSetWriteGuard(MbBase* mb, const MbWriteGuard* guard);
#endif

#if defined(MB_FEATURE_EXTERNAL_BUSY)
/* Bind/replace while the instance is idle. NULL flag/reader disables binding.
 * Invalid mb/scope returns -1 without changing the binding; success returns 0.
 * The application owns flag/context and keeps it alive until unbound/idle.
 * A plain bool requires serialized reads/writes. For concurrent writers bind
 * a reader performing an atomic load or the product's synchronization instead;
 * never cast an atomic_bool or volatile bool pointer to const bool*.
 * Busy is read once for a relevant validated frame, before guard/request hooks.
 * It yields 0x06 (RTU broadcast stays silent), overrides service_state without
 * modifying it, and does not interrupt an admitted request or acquire a lock.
 * Custom writes must carry MB_CUSTOM_FUNCTION_WRITES_DATA. ALL covers any
 * supported function. Rebinding one source replaces the previous source.
 */
int8_t mbBindBusyFlag(MbBase* mb, const bool* flag, MbBusyScope scope);
int8_t mbBindBusyReader(MbBase* mb, MbBusyReader reader, const void* ctx, MbBusyScope scope);
#endif

#if defined(MB_FEATURE_REQUEST_HOOKS)
/*
 * mbSetPreRequestHook - Install or clear the valid-frame pre-processing hook.
 *
 * The hook is called only after protocol validation succeeds, and before the
 * core touches register/coil tables. Passing NULL clears the hook. Returns 0 on
 * success or -1 if mb is NULL.
 */
int8_t mbSetPreRequestHook(MbBase* mb, MbPreRequestHook hook, void* ctx);

/*
 * mbSetPostRequestHook - Install or clear the valid-frame post-processing hook.
 *
 * The hook is called after processing completes for a validated local request.
 * Passing NULL clears the hook. Returns 0 on success or -1 if mb is NULL.
 */
int8_t mbSetPostRequestHook(MbBase* mb, MbPostRequestHook hook, void* ctx);
#endif

#if defined(MB_FEATURE_SERVICE_STATE)
/*
 * mbSetServiceState - Set or clear the service-state gate.
 *
 * Supported values:
 * - MB_SERVICE_STATE_NORMAL: process requests normally
 * - MB_SERVICE_STATE_ACKNOWLEDGE: valid unicast requests receive exception 0x05
 * - MB_SERVICE_STATE_BUSY: valid unicast requests receive exception 0x06
 *
 * Broadcast requests stay silent while service state is active. Returns 0 on
 * success or -1 for NULL mb / unsupported state.
 */
int8_t mbSetServiceState(MbBase* mb, MbServiceState state);

/*
 * mbGetServiceState - Read the current service-state gate.
 *
 * Returns MB_SERVICE_STATE_NORMAL if mb is NULL.
 */
MbServiceState mbGetServiceState(const MbBase* mb);
#endif

#if defined(MB_FEATURE_MULTI_ADDRESS)
/*
 * mbSetAddressListItem - Set or clear an extra local address slot.
 *
 * list_index is 0..MB_ADDRESS_LIST_SIZE-1. new_address 0 clears the slot;
 * nonzero values must be valid local addresses in 1..247 and must not duplicate
 * the primary address or another extra slot. Returns 0 on success, -1 on error.
 */
int8_t mbSetAddressListItem(MbBase* mb, uint8_t list_index, uint8_t new_address);
#endif

#if !defined(MB_STATIC_MAP_ONLY)
/*
 * mbBuildMap - Build and validate map metadata from sized table references.
 *
 * Every table pointer in refs is paired with its exact active item count.
 * An absent category is represented by NULL plus count zero.
 * Unless MB_DISABLE_TABLE_VALIDATION is defined, every active descriptor must
 * provide direct value_ptr storage or at least one category-supported callback.
 * Callback-only and setter-only writable descriptors remain valid.
 * Returns 0 on success, -1 on validation error.
 */
int8_t mbBuildMap(MbTableMap* out_map, const MbTableRefs* refs);
#endif

/*
 * mbBindMap - Bind prebuilt immutable map metadata to the core.
 *
 * map must outlive MbBase usage (typically static storage).
 * Passing NULL unbinds the current map. `mb->reg_map == NULL` is the canonical
 * state for an instance without a map.
 */
void mbBindMap(MbBase* mb, const MbTableMap* map);

/*
 * mbBuildAndBindMap - Convenience helper: build map metadata and bind it.
 *
 * Returns 0 on success, -1 on validation/build error.
 * On failure, unbinds the map to keep MbBase in a safe state.
 */
#if !defined(MB_STATIC_MAP_ONLY)
int8_t mbBuildAndBindMap(MbBase* mb,
                         MbTableMap* out_map,
                         const MbTableRefs* refs);
#endif

/*
 * ============================================================================
 * ACCESS CONTROL STATE (optional)
 * ============================================================================
 */

void mbSetReadAccessLevel(MbBase* mb, MbAccessLevel level);
MbAccessLevel mbGetReadAccessLevel(MbBase* mb);
void mbSetWriteAccessLevel(MbBase* mb, MbAccessLevel level);
MbAccessLevel mbGetWriteAccessLevel(MbBase* mb);
void mbSetReadAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks);
void mbSetWriteAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks);
uint16_t mbGetReadAccessTimeoutRemaining(MbBase* mb);
uint16_t mbGetWriteAccessTimeoutRemaining(MbBase* mb);
void mbAccessTimeoutTick(MbBase* mb);

/*
 * ============================================================================
 * FRAME VALIDATION
 * ============================================================================
 */

/*
 * mbValidateRequest - Centralized frame validation (protocol-agnostic).
 *
 * Validates frame structure and extracts metadata. Dispatches to protocol-specific
 * validators (RTU or TCP) based on mb->protocol_mode.
 *
 * Performs checks in precedence order:
 *   1. Frame length (4-256 for RTU, 8-260 for TCP)
 *   2. RTU slave address relevance before CRC; TCP MBAP validation
 *   3. RTU CRC validation
 *   4. Function code support (1-6, 15-16)
 *
 * PARAMETERS:
 *   mb      - Pointer to initialized MbBase instance
 *   result  - Pointer to validation result struct (filled on return)
 *
 * RETURN:
 *   Validation status from MB_VAL_* constants
 *
 * NOTE: This is pure validation—no response is generated. The caller
 * (mbProcessFrame) decides whether to send exception based on
 * broadcast status.
 */
MbValidationResult mbValidateRequest(MbBase* mb);

/*
 * mbValidateRtuFrame - RTU-specific frame validation.
 *
 * Performs RTU validation: length check, address check, CRC validation
 * (full-frame sum == 0).
 * Called by mbValidateRequest() when protocol_mode == MB_MODE_RTU.
 *
 * PARAMETERS:
 *   mb      - Pointer to initialized MbBase instance
 *   result  - Pointer to validation result struct (filled on return)
 *
 * RETURN:
 *   Validation status (MB_VAL_OK, MB_VAL_INVALID_LENGTH, MB_VAL_CRC_ERROR)
 */
MbValidationResult mbValidateRtuFrame(MbBase* mb);

/*
 * mbRtuStreamCheckInit / Update / Result - Incremental RTU frame check.
 *
 * Intended for UART receive pipelines that already process bytes one by one
 * and want to maintain Modbus RTU CRC/address metadata without rescanning the
 * frame buffer at the frame boundary.
 *
 * The result is advisory only. mbProcessFrame() still performs final
 * validation before processing. Supported RTU request function codes are
 * reported as NOT_READY until the minimum request length is available.
 */
void mbRtuStreamCheckInit(MbRtuStreamCheck* check);
void mbRtuStreamCheckUpdate(MbRtuStreamCheck* check, uint8_t byte);
MbRtuStreamResult mbRtuStreamCheckResult(const MbBase* mb,
                                         const MbRtuStreamCheck* check);

/*
 * mbValidateTcpFrame - TCP/IP-specific frame validation.
 *
 * Performs TCP validation: length check, MBAP header parsing, transaction ID
 * and unit ID extraction (no CRC validation for TCP).
 * Called by mbValidateRequest() when protocol_mode == MB_MODE_TCP.
 *
 * PARAMETERS:
 *   mb      - Pointer to initialized MbBase instance
 *   result  - Pointer to validation result struct (filled on return)
 *
 * RETURN:
 *   Validation status (MB_VAL_OK, MB_VAL_INVALID_LENGTH, MB_VAL_CRC_ERROR for malformed MBAP)
 */
#if defined(MB_ENABLE_TCP)
MbValidationResult mbValidateTcpFrame(MbBase* mb);
#endif

/*
 * ============================================================================
 * STATISTICS
 * ============================================================================
 */

/*
 * mbGetStatistics - Get a snapshot of current statistics.
 *
 * Copies all statistics counters to provided buffer.
 * Useful for reading statistics from different context than the one
 * that modifies them (e.g., monitoring task vs. Modbus task).
 *
 * PARAMETERS:
 *   mb      - Pointer to MbBase instance
 *   stats   - Pointer to MbStats struct to fill with snapshot
 */
void mbGetStatistics(MbBase* mb, MbStats* stats);

/*
 * mbResetStatistics - Reset all statistics counters to zero.
 *
 * PARAMETERS:
 *   mb      - Pointer to MbBase instance
 */
void mbResetStatistics(MbBase* mb);

/*
 * ============================================================================
 * FRAME PROCESSING
 * ============================================================================
 */

/*
 * mbProcessFrame - Process a complete RTU frame.
 *
 * Entry point called by UART driver when a complete Modbus RTU frame is received.
 * The library validates the frame, invokes the appropriate callback, builds a
 * response, and sends it (unless it's a broadcast frame).
 *
 * PARAMETERS:
 *   mb           - Pointer to initialized MbBase instance
 *   ucInData     - Pointer to input buffer containing RTU frame
 *   usLength     - Number of bytes in input frame
 *
 * BEHAVIOR:
 *   1. Call mbValidateRequest() to validate frame and extract metadata
 *   2. If validation fails and frame is unicast: build exception response in output buffer
 *   3. If validation succeeds: dispatch callback based on function code
 *   4. Finalize the protocol response
 *   5. Check broadcast flag from validation result
 *   6. If NOT broadcast: call send_func() once with populated buffer
 *   7. If IS broadcast: skip send entirely (no exception responses for broadcast)
 *   8. Optionally clear buffers if #define flags enabled
 *
 * NO RESPONSE IS SENT IF:
 *   - Frame is broadcast (address 0) [ENFORCED: even exception responses suppressed]
 *   - Frame length is invalid
 *   - CRC/MBAP validation fails
 *   - Slave address doesn't match (and not broadcast)
 *
 * EXCEPTION RESPONSES ARE SENT ONLY IF:
 *   - Frame is unicast AND
 *   - Function code not supported, OR
 *   - Callback returns error status, OR
 *   - Frame contains invalid data
 *
 * RETURN VALUE:
 *   MbProcessResult reports validation, application/handler success, Modbus
 *   exception, response length, and transport acceptance independently.
 *
 * NOTE:
 *   - Give each MbBase one processing owner whenever possible.
 *   - If multiple tasks or an ISR can touch the same instance, the application
 *     must serialize the complete call and every other access to that MbBase.
 *   - Different instances still require synchronization for shared backing
 *     storage, callbacks, logging sinks, or transport state.
 *   - Exact request/output aliasing requires MB_SHARED_FRAME_BUFFER in every
 *     translation unit. Both clear switches are incompatible at compile time.
 *     Partial overlap is always rejected with MB_PROCESS_INVALID_ARGUMENT.
 *
 * PROTOCOL MODE SWITCHING:
 *   - At frame boundary, applies a mode requested through mbSetProtocolMode()
 *   - Allows dynamic mode switching (RTU <-> TCP) at frame boundaries; this
 *     does not provide internal RTOS synchronization
 */
MbProcessResult mbProcessFrame(MbBase* mb, uint8_t* ucInData, uint16_t usLength);

#if defined(MB_FEATURE_FRAME_READER)
/*
 * mbProcessFrameFromReader - Process a complete frame exposed by a reader.
 *
 * The reader must copy len bytes starting at frame-relative offset into dst.
 * Return 0 on success; nonzero makes the frame unreadable and no response is
 * sent. This is intended for ring/DMA buffers where the frame is not one
 * contiguous memory span.
 * Returns the same MbProcessResult contract as mbProcessFrame().
 */
MbProcessResult mbProcessFrameFromReader(MbBase* mb,
                                         uint16_t frame_len,
                                         MbFrameReadFn read,
                                         void* ctx);
#endif

/*
 * ============================================================================
 * RESPONSE BUFFER ACCESS (called by callbacks)
 * ============================================================================
 */

/*
 * mbWriteCoilBitToResponse - Write a single coil (bit) to response buffer.
 *
 * Used by callbacks handling FC 1 (read coils) to build the response payload.
 * Coils are bit-packed: 8 coils per byte, LSB first.
 *
 * PARAMETERS:
 *   mb    - Pointer to MbBase instance
 *   index - Coil index (0 = first coil in response, etc.)
 *   value - Coil value (0 = OFF, non-zero = ON)
 */
void mbWriteCoilBitToResponse(MbBase* mb, uint16_t index, uint8_t value);

/*
 * mbWriteCoilsToResponse - Write multiple coils to response buffer (bit-packed).
 *
 * Convenience function for writing a block of coils.
 *
 * PARAMETERS:
 *   mb     - Pointer to MbBase instance
 *   start  - Starting coil index in response
 *   data   - Pointer to array of byte values (8 coils per byte, LSB first)
 *   length - Number of coil bytes to write
 */
void mbWriteCoilsToResponse(MbBase* mb, uint16_t start, const uint8_t* data, uint16_t length);

/*
 * mbWriteRegistersToResponse - Write multiple registers to response buffer.
 *
 * Convenience function for writing a block of registers.
 *
 * PARAMETERS:
 *   mb     - Pointer to MbBase instance
 *   start  - Starting register index in response
 *   data   - Pointer to array of 16-bit values
 *   length - Number of registers to write
 */
void mbWriteRegisterToResponse(MbBase* mb, uint16_t index, uint16_t value);
void mbWriteRegistersToResponse(MbBase* mb, uint16_t start, const uint16_t* data, uint16_t length);

/*
 * ============================================================================
 * BITFIELD BYTE-LEVEL COIL ACCESS (for packed bitfield I/O)
 * ============================================================================
 */

/*
 * mbWriteCoilBytesToResponse - Write packed coil bytes to response (FC1/FC2).
 *
 * Bulk write of coil bytes to response buffer for bitfield support.
 * More efficient than per-bit writes for multi-byte fields.
 *
 * PARAMETERS:
 *   mb           - Pointer to MbBase instance
 *   start_byte   - Starting byte index (0 = first coil byte in data section)
 *   data         - Pointer to packed coil bytes (8 bits per byte, LSB-first)
 *   byte_count   - Number of bytes to write
 *
 * RETURN:
 *   0 if success, -1 if buffer overflow or invalid parameters
 *
 * FRAME LAYOUT (PDU):
 *   RTU:  [address][fc][byte_count][coil_byte_0][coil_byte_1]...[CRC_LO][CRC_HI]
 *   TCP:  [fc][byte_count][coil_byte_0][coil_byte_1]...
 *         (with MBAP prepended by mb_build_tcp_response)
 *
 * NOTE: This function writes directly to the existing packed byte layout.
 *       Use with FC1/FC2 handlers for efficient bitfield reads.
 */
int8_t mbWriteCoilBytesToResponse(MbBase* mb, uint16_t start_byte,
                                   const uint8_t* data, uint16_t byte_count);

/*
 * mbReadCoilBytesFromRequest - Read packed coil bytes from request (FC15).
 *
 * Bulk read of coil bytes from request buffer for bitfield support.
 * More efficient than per-bit reads for write operations.
 *
 * PARAMETERS:
 *   mb           - Pointer to MbBase instance
 *   start_byte   - Starting byte index (0 = first coil byte in data section)
 *   data         - Pointer to buffer to receive packed coil bytes
 *   byte_count   - Number of bytes to read
 *
 * RETURN:
 *   0 if success, -1 if buffer underrun or invalid parameters
 *
 * FRAME LAYOUT (PDU):
 *   RTU:  [address][fc][start_addr_hi][start_addr_lo][count_hi][count_lo]
 *         [byte_count][coil_byte_0][coil_byte_1]...[CRC_LO][CRC_HI]
 *   TCP:  [fc][start_addr_hi][start_addr_lo][count_hi][count_lo]
 *         [byte_count][coil_byte_0][coil_byte_1]...
 *         (byte_count field at PDU offset 4)
 *
 * NOTE: This function reads from the packed byte layout directly.
 *       Use with FC15 handler for efficient bitfield writes.
 *       Validates byte_count against expected count before reading.
 */
int8_t mbReadCoilBytesFromRequest(MbBase* mb, uint16_t start_byte,
                                   uint8_t* data, uint16_t byte_count);

/*
 * REQUEST BUFFER ACCESS (called by callbacks)
 * ============================================================================
 */

/*
 * mbReadCoilFromRequest - Read a single coil value from the request.
 *
 * Used by callbacks handling FC 5/15 (write coils) to extract values from request.
 *
 * PARAMETERS:
 *   mb    - Pointer to MbBase instance
 *   index - Coil index (0 = first coil in request payload)
 *
 * RETURN:
 *   Coil value (0 = OFF, non-zero = ON)
 */
uint8_t mbReadCoilFromRequest(MbBase* mb, uint16_t index);

/*
 * mbReadRegisterFromRequest - Read a single register value from the request.
 *
 * Used by callbacks handling FC 6/16 (write registers) to extract values from request.
 *
 * PARAMETERS:
 *   mb    - Pointer to MbBase instance
 *   index - Register index (0 = first register in request payload)
 *
 * RETURN:
 *   Register value (16-bit)
 */
uint16_t mbReadRegisterFromRequest(MbBase* mb, uint16_t index);

/*
 * ============================================================================
 * UTILITY / CRC
 * ============================================================================
 */

/*
 * mbCalculateCrc - Calculate Modbus RTU CRC-16.
 *
 * Computes CRC over a data buffer.
 *
 * PARAMETERS:
 *   data   - Pointer to buffer
 *   length - Number of bytes to process
 *
 * RETURN:
 *   CRC-16 value
 *
 * NOTE: The CRC algorithm is: seed with 0xFFFF, process each byte,
 *       polynomial is 0xA001. This is the standard Modbus RTU CRC.
 *       mbCrcUpdate() works with or without MB_CRC_LOOKUP_TABLE.
 */
uint16_t mbCrcInit(void);
uint16_t mbCrcUpdate(uint16_t crc, uint8_t byte);
uint8_t mbRtuCrcIsComplete(uint16_t crc);
uint16_t mbCalculateCrc(const uint8_t* data, uint16_t length);





#ifdef __cplusplus
}
#endif

/* Language-selected map declarations, outside the C linkage block. */
#include "yambex/mb_map_definition.h"

#endif /* YAMBEX_H */
