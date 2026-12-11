#ifndef MB_POST_WRITE_H
#define MB_POST_WRITE_H

#include <stdbool.h>
#include <stdint.h>

#include "mb_config.h"

#if defined(MB_FEATURE_POST_WRITE_HOOKS)

#ifndef MB_POST_HANDLERS_MAX
#define MB_POST_HANDLERS_MAX 8u
#endif

#if (MB_POST_HANDLERS_MAX <= 8u)
typedef uint8_t mb_post_mask_t;
#elif (MB_POST_HANDLERS_MAX <= 16u)
typedef uint16_t mb_post_mask_t;
#elif (MB_POST_HANDLERS_MAX <= 32u)
typedef uint32_t mb_post_mask_t;
#else
typedef uint64_t mb_post_mask_t;
#endif

/* success is true only when the complete write operation succeeded. */
typedef void (*MbPostWriteHandler)(bool success, void* ctx);

typedef struct {
    MbPostWriteHandler handler;
    void* ctx;
} MbPostWriteHandlerItem;

typedef struct {
    uint16_t first_addr;
    uint16_t reg_count;
    mb_post_mask_t post_mask;
} MbRegPostWriteRule;

typedef struct {
    uint16_t first_addr;
    uint16_t bit_count;
    mb_post_mask_t post_mask;
} MbCoilPostWriteRule;

#define MB_POST_HANDLER(fn, ctxp) \
    { (fn), (ctxp) }

#define MB_POST_MASK(index) \
    ((mb_post_mask_t)(((uint64_t)1u) << (index)))

#define MB_REG_POST_WRITE(first_addr_v, reg_count_v, post_mask_v) \
    { (uint16_t)(first_addr_v), (uint16_t)(reg_count_v), (mb_post_mask_t)(post_mask_v) }

#define MB_COIL_POST_WRITE(first_addr_v, bit_count_v, post_mask_v) \
    { (uint16_t)(first_addr_v), (uint16_t)(bit_count_v), (mb_post_mask_t)(post_mask_v) }

#endif

#endif
