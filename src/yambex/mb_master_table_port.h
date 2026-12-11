#ifndef MB_MASTER_TABLE_PORT_H
#define MB_MASTER_TABLE_PORT_H
#include "mb_config.h"
/* Applies only to immutable master fields/groups/profiles and discovery
 * profiles/probes/known-address lists, and explicitly static plans/parts.
 * Runtime-built plans, devices, buffers, requests and callback contexts
 * always use ordinary addressable memory.
 */
#if defined(MB_MASTER_TABLE_IN_RAM)
#define MB_MASTER_TABLE_PRE
#else
#define MB_MASTER_TABLE_PRE const
#endif
#if defined(__AVR__) && !defined(MB_MASTER_TABLE_IN_RAM)
#include <avr/pgmspace.h>
#define MB_MASTER_TABLE_POST PROGMEM
#define MB_MASTER_TABLE_READ(dst, table, index) \
    do { memcpy_P(&(dst), &((table)[(index)]), sizeof(dst)); } while (0)
/* The callback receives a temporary RAM descriptor; do not retain it. */
#define MB_MASTER_LOAD(type, name, source) \
    type name##_storage; const type *name = &name##_storage; \
    MB_MASTER_TABLE_READ(name##_storage, source, 0)
#else
#define MB_MASTER_TABLE_POST
#define MB_MASTER_TABLE_READ(dst, table, index) \
    do { (dst) = (table)[(index)]; } while (0)
#define MB_MASTER_LOAD(type, name, source) const type *name = (source)
#endif
#if defined(__cplusplus) && __cplusplus >= 201103L && defined(MB_FEATURE_MASTER_STATIC_PLANS) && !defined(MB_MASTER_TABLE_IN_RAM)
#define MB_MASTER_TABLE(type, name) constexpr type name[] MB_MASTER_TABLE_POST
#else
#define MB_MASTER_TABLE(type, name) MB_MASTER_TABLE_PRE type name[] MB_MASTER_TABLE_POST
#endif
#endif
