#pragma once

/* Marker used by optional application project-config overlays. */
#define YAMBEX_DEFAULT_CONFIG_INCLUDED 1

/* =========================
 * Feature toggles (presence)
 * Define to enable, leave undefined to disable.
 *
 * Feature toggles are presence-only. Use `#define MB_FEATURE_X` to enable and
 * leave it undefined to disable. Do not use `#define MB_FEATURE_X 0/1`.
 * Value/policy knobs below may remain in shared config files even when their
 * parent feature is disabled; they are ignored until the parent feature is
 * enabled.
 * ========================= */
/* #define MB_LOG_ENABLE */       /* Core emits MB_LogRecord(...); sink function is implemented by application code. */
#define MB_FEATURE_STATS          /* Runtime counters in MbBase (base cost: MbStats aggregate counters, currently 36 bytes). */
/* #define MB_FEATURE_STATS_PER_FC */ /* Optional per-function-code counters in MbStats (requires MB_FEATURE_STATS, adds 8 uint32_t counters, currently +32 bytes). */
#define MB_FEATURE_ACCESS_CONTROL /* Register/bit read-write access levels are enforced. */
#define MB_FEATURE_ACCESS_TIMEOUT /* Access levels have timeout counters (requires MB_FEATURE_ACCESS_CONTROL). */
#define MB_FEATURE_HOLES          /* Sparse maps are allowed; gap handling policy is configured below. */
#define MB_FEATURE_FULL_ACCESS_POLICY /* Enables write_full policy handling for partial writes on marked holding/coil items. */
#define MB_FEATURE_REG_CALLBACKS  /* Holding descriptors include getter/setter; input descriptors include getter. */
#define MB_FEATURE_BIT_CALLBACKS  /* Coil descriptors include getter/setter; discrete-input descriptors include getter. */
#define MB_FEATURE_REQUEST_HOOKS  /* Per-MbBase pre/post hooks around every validated request. */
/* #define MB_FEATURE_WRITE_GUARD */ /* Shared nonblocking write admission across interfaces through application lock functions. */
/* #define MB_FEATURE_EXTERNAL_BUSY */ /* Application-owned busy flag/reader, independent of service state and write guard. */
/* #define MB_FEATURE_POST_WRITE_HOOKS */ /* Enables range-based handlers receiving bool success after Holding/Coil write attempts. */
/* #define MB_FEATURE_FRAME_READER */ /* Enables mbProcessFrameFromReader() for split/ring/DMA receive buffers. */
/* #define MB_FEATURE_MULTI_ADDRESS */ /* Дополнительные локальные RTU-адреса. Основной задаёт mbSetAddress(); TCP Unit Identifier не фильтруется. */
/* #define MB_FEATURE_BROADCAST_RANGES */ /* Enables allowlist tables for RTU broadcast write ranges. */
/* #define MB_FEATURE_SERVICE_STATE */ /* Enables per-port Busy/Acknowledge service-state gate before table dispatch. */
/* #define MB_FEATURE_CUSTOM_FUNCTIONS */ /* Enables table-bound handlers for request FCs not implemented by the built-in pipeline. */
/* #define MB_DISABLE_TABLE_VALIDATION */ /* Skips runtime table validation in mbBuildMap for flash-size profiles. */
/* #define MB_STATIC_MAP_ONLY */ /* Omits runtime builder. MB_DEFINE_MAP automatically uses constexpr for immutable flat-memory C++11 maps even without this option. Keep it identical in all C/C++ files; C99/RAM/AVR map definitions need the builder. */
/* #define MB_DISABLE_VALUE_VALIDATION */ /* Removes runtime Holding/Coil value-validation checks from write processing. */
/* #define MB_DISABLE_REG_VALIDATION_RANGE */ /* Removes runtime register range validators. */
/* #define MB_DISABLE_REG_VALIDATION_LIST */  /* Removes runtime register list validators. */
/* #define MB_DISABLE_REG_VALIDATION_MASK */  /* Removes runtime register bit-mask validators. */
/* #define MB_DISABLE_REG_VALIDATION_USER */  /* Removes runtime register user validators. */
/* #define MB_DISABLE_COIL_VALIDATION_VALUE */ /* Removes runtime coil value callback validators. */
/* #define MB_DISABLE_COIL_VALIDATION_USER */  /* Removes runtime coil context callback validators. */
/* #define MB_DISABLE_COIL_VALIDATION_MASK */  /* Removes runtime coil bit-mask validators. */
/* #define MB_EXTENDED_DESCRIPTOR_ROWS */ /* Descriptor length fields become uint16_t: 15-bit row length plus write_full flag. */
/* #define MB_ENABLE_TCP */       /* Compile Modbus TCP support. Undefined => RTU-only build. */
/* #define MB_ENABLE_MB_OVER_TCP */ /* Reserved switch; Modbus-over-TCP with RTU CRC is not implemented yet. */
/* #define MB_DISABLE_BROADCAST */ /* Fully ignores RTU broadcast address 0 and removes broadcast write processing. */

/* Table categories are enabled by default. Define these to remove category
 * binding/processing from a profile while keeping descriptor macros available
 * for shared map sources.
 */
/* #define MB_DISABLE_HOLDING_REGS */    /* Disables Holding-register binding and FC3/FC6/FC16. */
/* #define MB_DISABLE_INPUT_REGS */      /* Disables Input-register binding and FC4. */
/* #define MB_DISABLE_COILS */           /* Disables Coil binding and FC1/FC5/FC15. */
/* #define MB_DISABLE_DISCRETE_INPUTS */ /* Disables Discrete-input binding and FC2. */

/* =========================
 * Limits
 * ========================= */
#define MB_MAX_REGS_PER_REQ       125
/* Modbus FC16 (Write Multiple Registers) allows at most 123 registers. */
#define MB_MAX_WRITE_REGS_PER_REQ 123
/* Maximum runtime access level value. Valid configured levels are 0..MB_ACCESS_LEVEL_MAX. */
#define MB_ACCESS_LEVEL_MAX       3u
/* Number of timeout counters for access levels.
 * Level-to-counter mapping is clamped:
 *   index = min(level, MB_ACCESS_LEVEL_TIMEOUT_COUNTERS - 1)
 * This means upper levels can share the last configured timeout.
 */
#define MB_ACCESS_LEVEL_TIMEOUT_COUNTERS 4u
/* Maximum native byte size for one register datatype staged by the core.
 * Set this to the largest native register-item size your tables use,
 * including any user-defined datatypes added to the project.
 */
#ifndef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES     8u
#endif
/* Largest enabled native bitfield scalar: 1, 2, 4, or 8 bytes. */
#ifndef MB_LONGEST_BIT_TYPE_BYTES
#define MB_LONGEST_BIT_TYPE_BYTES 8u
#endif

/* Number of declared post-write handler slots. Valid range: 1..64. */
#ifndef MB_POST_HANDLERS_MAX
#define MB_POST_HANDLERS_MAX      8u
#endif

/* Number of additional local address slots per MbBase. Slot value 0 means empty. */
#ifndef MB_ADDRESS_LIST_SIZE
#define MB_ADDRESS_LIST_SIZE      4u
#endif

/* =========================
 * Core behavior switches
 * ========================= */
#define MB_CRC_LOOKUP_TABLE            /* Use lookup-table CRC implementation (faster, larger flash footprint). */
/* #define MB_SHARED_FRAME_BUFFER */    /* Allow the same array for request and response; incompatible with both clear switches. */
/* #define MB_CLEAR_INPUT_AFTER_PROCESS */ /* If defined: zero request buffer after processing. */
/* #define MB_CLEAR_OUTPUT_AFTER_SEND */   /* If defined: zero output buffer before the next response build. */

/* =========================
 * Table descriptor layout
 * =========================
 * If defined: descriptor/rule macros use compact scalar fields. Holding/coil
 * write_full lives in the high bit of the descriptor length field, access
 * read/write levels live in one rule byte, and validation metadata lives in
 * one meta byte.
 * If undefined: descriptor/rule tables use explicit metadata fields.
 */
#define MB_USE_PACKED_TABLE

/* =========================
 * Table placement
 * =========================
 * If defined: MB_TABLE_PRE/MB_TABLE_POST declare descriptor tables in RAM and
 * MB_TABLE_READ uses normal pointer access.
 * If undefined: descriptor tables are treated as const ROM/Flash tables;
 * mb_table_port.h selects the platform-specific qualifiers/read helper
 * (for example PROGMEM + memcpy_P on AVR).
 */
/* #define MB_TABLE_IN_RAM */

/* =========================
 * Endian expectation (presence-based)
 * If defined => expected BIG endian.
 * If NOT defined => expected LITTLE endian.
 * ========================= */
/* #define MB_EXPECT_BIG_ENDIAN */

/* =========================
 * 8-bit data type placement in 16-bit registers
 * If defined => 8-bit values (UINT8, INT8) are placed in the HIGH byte of the
 *               16-bit Modbus register (0xAB00 format).
 * If NOT defined => 8-bit values are placed in the LOW byte (0x00AB format).
 * This affects byte swapping in mbDataTypeByteswap() for both little-endian
 * and big-endian systems.
 * ========================= */
/* #define MB_8BIT_IN_HIGH_BYTE */

/* =========================
 * Logging options
 * =========================
 * MB_LOG_LEVEL_MAX is used only when MB_LOG_ENABLE is defined.
 * Numeric levels: 1=error, 2=warn, 3=info, 4=debug, 5=trace, 6=bus.
 */
/* Replace text formatter event/key/value names with stable one-character
 * printable non-digit codes. MbLogRecord and custom structured sinks are
 * unaffected. */
/* #define MB_LOG_COMPACT_NAMES */
#ifndef MB_LOG_LEVEL_MAX
#define MB_LOG_LEVEL_MAX   3u
#endif

/* =========================
 * Access control (only if MB_FEATURE_ACCESS_CONTROL)
 * ========================= */
/* Access-timeout runtime model (only when MB_FEATURE_ACCESS_TIMEOUT is enabled):
 * - read and write sides are independent
 * - timeout configuration is per level, but runtime countdown state is flat, not stacked
 * - read_access_timeout_by_level[] / write_access_timeout_by_level[] store configured durations
 * - read_access_timeout_remaining / write_access_timeout_remaining track only the currently active side
 * - changing a runtime access level reloads that side from the configured duration table
 * - levels above MB_ACCESS_LEVEL_TIMEOUT_COUNTERS - 1 reuse the last configured timeout slot
 * - use MB_ACCESS_TIMEOUT_INFINITE for a non-expiring timeout value
 */
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
/* If defined: successful reads refresh the active read timeout. */
#define MB_ACCESS_TIMEOUT_AUTO_REFRESH_ON_READ
/* If defined: successful writes refresh the active write timeout. */
#define MB_ACCESS_TIMEOUT_AUTO_REFRESH_ON_WRITE
/* Expiry policy for the active side:
 * - If defined: degrade one hierarchical level at a time (N -> N-1)
 * - If undefined: reset the active side directly to level 0
 * Step-down mode is hierarchical, not historical: level N always falls to N-1,
 * not to a previously remembered level.
 */
/* #define MB_ACCESS_TIMEOUT_EXPIRE_STEP_DOWN */
#endif

#if defined(MB_FEATURE_ACCESS_CONTROL)

  #define MB_ACCESS_DENY_READ_EXC_CODE    0x02  /* 0x02 or 0x03 */
  #define MB_ACCESS_DENY_WRITE_EXC_CODE   0x03  /* 0x02 or 0x03 */

  /* If MB_ACCESS_DENY_READ_CONST_WORD is defined => READ deny returns const word(s).
     If not defined => READ deny uses Modbus exception code above. */
  #define MB_ACCESS_DENY_READ_CONST_WORD  0x0000

  /* If defined => WRITE deny is ignored (compat). Otherwise => exception. */
  /* #define MB_ACCESS_DENY_WRITE_IGNORE */

  /* Advanced compact profile: removes the separate read-access specifier. */
  /* #define MB_DISABLE_READ_ACCESS_SPECIFIER */

#endif

/* ===== CALLBACK ERROR CODES =====
 * Exception codes returned when getter/setter callbacks fail during validation or execution.
 * These are independent of the MB_FEATURE_ACCESS_CONTROL compile feature.
 */

/* Exception code returned when setter callback fails (validation error).
 * 0x03 = Illegal Data Value (default, correct semantics - value was out of range)
 * 0x04 = Slave Device Failure (alternative if hardware failure context applies)
 * 
 * SETTER VALIDATION ARCHITECTURE:
 * With MB_WRITE_POLICY_PREVALIDATE, setters are called in TWO PASSES:
 * 
 *   PHASE 1 - PRE-VALIDATION (all items, flag is_validation_pass=1):
 *   - Checks value validity WITHOUT side effects or storage writes
 *   - Sets error flag if validation fails
 *   - DEFERRED: setter errors saved, not returned immediately
 *   - Continues to check all items' address/access/policy constraints
 * 
 *   PHASE 2 - EXECUTION (all items, flag is_validation_pass=0):
 *   - Actually writes value to storage (setter or value_ptr)
 *   - An apply-time error stops processing; earlier effects are not rolled back.
 * 
 * BITFIELD OPTIMIZATION:
 *   For bitfield items (BITFIELD8/16/32/64 types), RMW logic is unified:
 *   - Helper mb_handle_bitfield_rmw() handles both validation and execution
 *   - Avoids code duplication between phases
 *   - Calls setter with appropriate validation flag
 * 
 * ERROR PRIORITY (deferred error handling):
 *   1. Address/range violations → return immediately (highest priority)
 *   2. Access control denials → return immediately
 *   3. Full-write policy violations → return immediately
 *   4. Setter validation errors → defer, return after all items checked
 *   
 * This ensures address problems are always reported before value problems,
 * regardless of which register/coil fails validation.
 */
#define MB_SETTER_VALIDATION_ERROR_CODE  0x03

/* Exception code returned when getter callback fails.
 * Default is 0x04 because the library expected the callback to provide
 * data, so failure means the slave could not perform the read action.
 */
#define MB_GETTER_ERROR_EXC_CODE         0x04

/* =========================
 * Hole/partial/string policies
 * =========================
 */
#if defined(MB_FEATURE_HOLES)
  #define MB_HOLES_READ_FILL_WORD 0x0000 /* Word value returned for read requests that hit map gaps. */
  /* #define MB_HOLES_WRITE_IGNORE */    /* If defined: writes crossing gaps are partially accepted. */
#endif

/* Per-item write-full policy:
 * - register reads accept partial overlap normally
 * - items with write_full == 0 accept partial writes normally
 * - items with write_full == 1 use the fallback policy below
 * The fallback macros do not affect ordinary items; they apply only to items
 * that explicitly request full writes.
 */
#if defined(MB_FEATURE_FULL_ACCESS_POLICY)
  /* #define MB_FULL_WRITE_SKIP_PARTIAL */    /* If defined: partial write of a write_full item is skipped instead of exception. */
#endif

/* Fill byte for unused MB_TYPE_STRING character slots during read response.
 * Example: set to 0x20u for space-padded strings.
 */
#define MB_STRING_PAD_CHAR 0x00u
/* If defined => MB_TYPE_STRING swaps bytes inside each 16-bit Modbus register.
 * If undefined => string payload bytes remain unchanged.
 * This policy is independent from MB_EXPECT_BIG_ENDIAN.
 */
/* #define MB_STRING_SWAP_BYTES_IN_WORDS */

/* ===== WRITE TRANSACTION POLICY =====
 * Exactly one numeric policy controls callback/direct-storage write behavior.
 *
 * DIRECT:
 *   - one setter call with is_validation_pass=0;
 *   - changes are applied in table order;
 *   - a late failure does not roll back earlier changes.
 *
 * PREVALIDATE:
 *   - first calls affected setters with is_validation_pass=1;
 *   - applies values with is_validation_pass=0 only after validation succeeds;
 *   - apply-time side effects still cannot be rolled back automatically.
 *
 * BUFFERED:
 *   - uses one fixed compile-time register/coil snapshot window in MbBase;
 *   - calls each setter once with is_validation_pass=0 and the normal user_ctx;
 *   - defers direct-storage writes until the setter pass succeeds;
 *   - does not attempt to roll back setter side effects; a post-write handler
 *     receives success=false and can compensate application state.
 *
 */
#define MB_WRITE_POLICY_DIRECT       0
#define MB_WRITE_POLICY_PREVALIDATE  1
#define MB_WRITE_POLICY_BUFFERED     2

#if !defined(MB_WRITE_POLICY)
  #define MB_WRITE_POLICY MB_WRITE_POLICY_DIRECT
#endif

#if (MB_WRITE_POLICY != MB_WRITE_POLICY_DIRECT) && \
    (MB_WRITE_POLICY != MB_WRITE_POLICY_PREVALIDATE) && \
    (MB_WRITE_POLICY != MB_WRITE_POLICY_BUFFERED)
  #error "MB_WRITE_POLICY must be MB_WRITE_POLICY_DIRECT, MB_WRITE_POLICY_PREVALIDATE, or MB_WRITE_POLICY_BUFFERED"
#endif

/* Master settings: yambex_master_config.h / YAMBEX_MASTER_CONFIG_HEADER. */

/* Independent protocol executor; the adapter alone needs FreeRTOS. */
/* #define MB_FEATURE_EXECUTOR */
/* #define MB_FEATURE_EXECUTOR_FREERTOS */
