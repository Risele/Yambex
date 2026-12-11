#ifndef MB_MASTER_FEATURES_H
#define MB_MASTER_FEATURES_H
/* Internal derived capabilities. Configure only MB_MASTER_DISABLE_FCxx. */
#if defined(MB_MASTER_DISABLE_FC01)
#define MB_M_FC01 0
#else
#define MB_M_FC01 1
#endif
#if defined(MB_MASTER_DISABLE_FC02)
#define MB_M_FC02 0
#else
#define MB_M_FC02 1
#endif
#if defined(MB_MASTER_DISABLE_FC03)
#define MB_M_FC03 0
#else
#define MB_M_FC03 1
#endif
#if defined(MB_MASTER_DISABLE_FC04)
#define MB_M_FC04 0
#else
#define MB_M_FC04 1
#endif
#if defined(MB_MASTER_DISABLE_FC05)
#define MB_M_FC05 0
#else
#define MB_M_FC05 1
#endif
#if defined(MB_MASTER_DISABLE_FC06)
#define MB_M_FC06 0
#else
#define MB_M_FC06 1
#endif
#if defined(MB_MASTER_DISABLE_FC15)
#define MB_M_FC15 0
#else
#define MB_M_FC15 1
#endif
#if defined(MB_MASTER_DISABLE_FC16)
#define MB_M_FC16 0
#else
#define MB_M_FC16 1
#endif
#define MB_M_READ_BITS (MB_M_FC01 || MB_M_FC02)
#define MB_M_READ_REGS (MB_M_FC03 || MB_M_FC04)
#define MB_M_WRITE_BITS (MB_M_FC05 || MB_M_FC15)
#define MB_M_WRITE_REGS (MB_M_FC06 || MB_M_FC16)
#define MB_M_READ (MB_M_READ_BITS || MB_M_READ_REGS)
#define MB_M_SINGLE_WRITE (MB_M_FC05 || MB_M_FC06)
#define MB_M_MULTI_WRITE (MB_M_FC15 || MB_M_FC16)
#define MB_M_WRITE (MB_M_SINGLE_WRITE || MB_M_MULTI_WRITE)
#define MB_M_STANDARD (MB_M_READ || MB_M_WRITE)
#define MB_M_BITS (MB_M_READ_BITS || MB_M_WRITE_BITS)
#define MB_M_REGS (MB_M_READ_REGS || MB_M_WRITE_REGS)
#if MB_M_READ_BITS && MB_M_READ_REGS
#define MB_M_READ_LIMIT(fc) ((fc)<=2u ? 2000u:125u)
#elif MB_M_READ_BITS
#define MB_M_READ_LIMIT(fc) 2000u
#else
#define MB_M_READ_LIMIT(fc) 125u
#endif
#if MB_M_SINGLE_WRITE && MB_M_MULTI_WRITE
#define MB_M_WRITE_DATA_OFFSET(fc) ((fc)<=6u ? 3u:6u)
#define MB_M_WRITE_PDU_SIZE(fc,bytes) ((fc)<=6u ? 5u:6u+(bytes))
#elif MB_M_SINGLE_WRITE
#define MB_M_WRITE_DATA_OFFSET(fc) 3u
#define MB_M_WRITE_PDU_SIZE(fc,bytes) 5u
#else
#define MB_M_WRITE_DATA_OFFSET(fc) 6u
#define MB_M_WRITE_PDU_SIZE(fc,bytes) (6u+(bytes))
#endif
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
#define MB_M_WRITE_OUTCOME 1
#else
#define MB_M_WRITE_OUTCOME MB_M_WRITE
#endif
#if defined(MB_FEATURE_MASTER_RTU)
#define MB_M_BROADCAST MB_M_WRITE_OUTCOME
#else
#define MB_M_BROADCAST 0
#endif
/* Arguments are transport values without side effects. Single-transport
   builds do not retain a runtime transport selector in framing code. */
#if defined(MB_FEATURE_MASTER_TCP) && defined(MB_FEATURE_MASTER_RTU)
#define MB_M_PDU_OFFSET(mode) ((mode)==MB_MODE_TCP ? 7u:1u)
#define MB_M_TRAILER_SIZE(mode) ((mode)==MB_MODE_RTU ? 2u:0u)
#elif defined(MB_FEATURE_MASTER_TCP)
#define MB_M_PDU_OFFSET(mode) 7u
#define MB_M_TRAILER_SIZE(mode) 0u
#else
#define MB_M_PDU_OFFSET(mode) 1u
#define MB_M_TRAILER_SIZE(mode) 2u
#endif
#if defined(MB_FEATURE_MASTER_FIELDS) || defined(MB_FEATURE_MASTER_GROUPS)
#define MB_M_FIELDS 1
#else
#define MB_M_FIELDS 0
#endif
#endif
