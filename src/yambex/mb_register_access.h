/**
 * @file mb_register_access.h
 * @brief Unified register descriptor access macro layer.
 */

#ifndef MB_REGISTER_ACCESS_H
#define MB_REGISTER_ACCESS_H

#include "mb_register_item.h"

#define MB_ITEM_ADDR(it) \
    ((it).addr)

#define MB_ITEM_TYPE(it) \
    ((MbDataType)((it).type))

#define MB_ITEM_LEN(it) \
    MB_REG_LEN_VALUE((it).len)

#define MB_ITEM_VALUE_PTR(it) \
    ((it).value_ptr)

#if defined(MB_USE_PACKED_TABLE)
#define MB_ITEM_WRITE_FULL(it) \
    MB_REG_WRITE_FULL_VALUE((it).len)
#else
#define MB_ITEM_WRITE_FULL(it) \
    ((uint8_t)((it).write_full ? 1u : 0u))
#endif

#define MB_ITEM_GETTER(it) \
    ((MbGetter)NULL)
#if defined(MB_FEATURE_REG_CALLBACKS)
#undef MB_ITEM_GETTER
#define MB_ITEM_GETTER(it) \
    ((it).get)
#endif

#define MB_ITEM_SETTER(it) \
    ((MbSetter)NULL)
#if defined(MB_FEATURE_REG_CALLBACKS)
#undef MB_ITEM_SETTER
#define MB_ITEM_SETTER(it) \
    ((it).set)
#endif

#define MB_HREG_ITEM_ADDR(it) MB_ITEM_ADDR(it)
#define MB_HREG_ITEM_TYPE(it) MB_ITEM_TYPE(it)
#define MB_HREG_ITEM_LEN(it) MB_ITEM_LEN(it)
#define MB_HREG_ITEM_VALUE_PTR(it) MB_ITEM_VALUE_PTR(it)
#define MB_HREG_ITEM_WRITE_FULL(it) MB_ITEM_WRITE_FULL(it)
#define MB_HREG_ITEM_GETTER(it) MB_ITEM_GETTER(it)
#define MB_HREG_ITEM_SETTER(it) MB_ITEM_SETTER(it)

#define MB_IREG_ITEM_ADDR(it) \
    ((it).addr)

#define MB_IREG_ITEM_TYPE(it) \
    ((MbDataType)((it).type))

#define MB_IREG_ITEM_LEN(it) \
    MB_REG_LEN_VALUE((it).len)

#define MB_IREG_ITEM_VALUE_PTR(it) \
    ((it).value_ptr)

#define MB_IREG_ITEM_GETTER(it) \
    ((MbGetter)NULL)
#if defined(MB_FEATURE_REG_CALLBACKS)
#undef MB_IREG_ITEM_GETTER
#define MB_IREG_ITEM_GETTER(it) \
    ((it).get)
#endif

#endif  /* MB_REGISTER_ACCESS_H */
