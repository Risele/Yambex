/* One map description for C99 and C++11. Included by yambex.h.
 * MB_TABLE selects constexpr on directly addressable, immutable C++11 tables.
 * MB_DEFINE_MAP defines a private map and a C-callable binding function.
 * Call MB_BIND_MAP only at setup, with every user of this map quiescent:
 * the runtime branch rebuilds shared metadata on each bind. No lazy cache,
 * heap, data mirror or synchronization is introduced.
 */
#ifndef MB_MAP_DEFINITION_H
#define MB_MAP_DEFINITION_H

#if MB_MAP_USE_CONSTEXPR
#include "../yambex_static_map.hpp"
#endif

/* Entries are tuples, not runtime objects. Each category occurs at most once. */
#if !defined(MB_DISABLE_HOLDING_REGS)
#define MB_MAP_HOLDING(table) (HOLDING, mbStaticHolding, mbTableRefsSetHoldingRegsCount, table)
#else
#define MB_MAP_HOLDING(table) MB_ERROR_MAP_HOLDING_DISABLED
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
#define MB_MAP_INPUT(table) (INPUT, mbStaticInput, mbTableRefsSetInputRegsCount, table)
#else
#define MB_MAP_INPUT(table) MB_ERROR_MAP_INPUT_DISABLED
#endif
#if !defined(MB_DISABLE_COILS)
#define MB_MAP_COILS(table) (COILS, mbStaticCoils, mbTableRefsSetCoilsCount, table)
#else
#define MB_MAP_COILS(table) MB_ERROR_MAP_COILS_DISABLED
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
#define MB_MAP_DISCRETE_INPUTS(table) (DISCRETE_INPUTS, mbStaticDiscreteInputs, mbTableRefsSetDiscreteInputsCount, table)
#else
#define MB_MAP_DISCRETE_INPUTS(table) MB_ERROR_MAP_DISCRETE_INPUTS_DISABLED
#endif
#if MB_MAP_HAS_HOLDING_VALIDATIONS
#define MB_MAP_HOLDING_VALIDATIONS(table) (HOLDING_VALIDATIONS, mbStaticHoldingValidations, mbTableRefsSetHoldingRegValidationsCount, table)
#else
#define MB_MAP_HOLDING_VALIDATIONS(table) MB_ERROR_MAP_HOLDING_VALIDATIONS_DISABLED
#endif
#if MB_MAP_HAS_COIL_VALIDATIONS
#define MB_MAP_COIL_VALIDATIONS(table) (COIL_VALIDATIONS, mbStaticCoilValidations, mbTableRefsSetCoilValidationsCount, table)
#else
#define MB_MAP_COIL_VALIDATIONS(table) MB_ERROR_MAP_COIL_VALIDATIONS_DISABLED
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
#define MB_MAP_HOLDING_ACCESS(table) (HOLDING_ACCESS, mbStaticHoldingAccess, mbTableRefsSetHoldingRegAccessCount, table)
#else
#define MB_MAP_HOLDING_ACCESS(table) MB_ERROR_MAP_HOLDING_ACCESS_DISABLED
#endif
#if MB_MAP_HAS_INPUT_ACCESS
#define MB_MAP_INPUT_ACCESS(table) (INPUT_ACCESS, mbStaticInputAccess, mbTableRefsSetInputRegAccessCount, table)
#else
#define MB_MAP_INPUT_ACCESS(table) MB_ERROR_MAP_INPUT_ACCESS_DISABLED
#endif
#if MB_MAP_HAS_COIL_ACCESS
#define MB_MAP_COIL_ACCESS(table) (COIL_ACCESS, mbStaticCoilAccess, mbTableRefsSetCoilAccessCount, table)
#else
#define MB_MAP_COIL_ACCESS(table) MB_ERROR_MAP_COIL_ACCESS_DISABLED
#endif
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
#define MB_MAP_DISCRETE_INPUT_ACCESS(table) (DISCRETE_INPUT_ACCESS, mbStaticDiscreteInputAccess, mbTableRefsSetDiscreteInputAccessCount, table)
#else
#define MB_MAP_DISCRETE_INPUT_ACCESS(table) MB_ERROR_MAP_DISCRETE_INPUT_ACCESS_DISABLED
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES) && !defined(MB_DISABLE_HOLDING_REGS)
#define MB_MAP_HOLDING_BROADCAST(table) (HOLDING_BROADCAST, mbStaticHoldingBroadcast, mbTableRefsSetHoldingRegBroadcastCount, table)
#else
#define MB_MAP_HOLDING_BROADCAST(table) MB_ERROR_MAP_HOLDING_BROADCAST_DISABLED
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES) && !defined(MB_DISABLE_COILS)
#define MB_MAP_COIL_BROADCAST(table) (COIL_BROADCAST, mbStaticCoilBroadcast, mbTableRefsSetCoilBroadcastCount, table)
#else
#define MB_MAP_COIL_BROADCAST(table) MB_ERROR_MAP_COIL_BROADCAST_DISABLED
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#define MB_MAP_POST_HANDLERS(table) (POST_HANDLERS, mbStaticPostHandlers, mbTableRefsSetPostWriteHandlersCount, table)
#else
#define MB_MAP_POST_HANDLERS(table) MB_ERROR_MAP_POST_HANDLERS_DISABLED
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS) && !defined(MB_DISABLE_HOLDING_REGS)
#define MB_MAP_HOLDING_POST_WRITES(table) (HOLDING_POST_WRITES, mbStaticHoldingPostWrites, mbTableRefsSetHoldingRegPostWritesCount, table)
#else
#define MB_MAP_HOLDING_POST_WRITES(table) MB_ERROR_MAP_HOLDING_POST_WRITES_DISABLED
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS) && !defined(MB_DISABLE_COILS)
#define MB_MAP_COIL_POST_WRITES(table) (COIL_POST_WRITES, mbStaticCoilPostWrites, mbTableRefsSetCoilPostWritesCount, table)
#else
#define MB_MAP_COIL_POST_WRITES(table) MB_ERROR_MAP_COIL_POST_WRITES_DISABLED
#endif

#define MB_MAP_CAT_(a, b) a##b
#define MB_MAP_CAT(a, b) MB_MAP_CAT_(a, b)
#define MB_MAP_NARG_(_1,_2,_3,_4,_5,_6,_7,_8,_9,_10,_11,_12,_13,_14,_15,N,...) N
#define MB_MAP_NARG(...) MB_MAP_NARG_(__VA_ARGS__,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0)
#define MB_MAP_COMMA() ,
#define MB_MAP_SEMICOLON() ;
#define MB_MAP_EACH_1(fn, sep, a) fn(a)
#define MB_MAP_EACH_2(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_1(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_3(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_2(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_4(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_3(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_5(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_4(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_6(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_5(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_7(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_6(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_8(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_7(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_9(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_8(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_10(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_9(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_11(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_10(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_12(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_11(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_13(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_12(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_14(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_13(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH_15(fn, sep, a, ...) fn(a) sep() MB_MAP_EACH_14(fn, sep, __VA_ARGS__)
#define MB_MAP_EACH(fn, sep, ...) \
    MB_MAP_CAT(MB_MAP_EACH_, MB_MAP_NARG(__VA_ARGS__))(fn, sep, __VA_ARGS__)
#define MB_MAP_CPP_ENTRY_(tag, cpp, setter, table) cpp(table)
#define MB_MAP_CPP_ENTRY(entry) MB_MAP_CPP_ENTRY_ entry
#define MB_MAP_RUNTIME_ENTRY_(tag, cpp, setter, table) \
    enum { MB_MAP_CAT(mb_map_seen_, tag) = 1 }; \
    setter(&mb_map_refs, (table), MB_TABLE_ARRAY_COUNT(table))
#define MB_MAP_RUNTIME_ENTRY(entry) MB_MAP_RUNTIME_ENTRY_ entry

#ifdef __cplusplus
#define MB_MAP_C_LINKAGE extern "C"
#else
#define MB_MAP_C_LINKAGE extern
#endif
/* Use in a shared header, regardless of the language used to DEFINE the map. */
#define MB_DECLARE_MAP(name) MB_MAP_C_LINKAGE int8_t MB_MAP_CAT(mbMapBind_, name)(MbBase* mb)
#define MB_BIND_MAP(mb, name) MB_MAP_CAT(mbMapBind_, name)(mb)

#if MB_MAP_USE_CONSTEXPR
#define MB_DEFINE_MAP(name, ...) \
    MB_DECLARE_MAP(name); \
    static_assert(mbStaticMap(MB_MAP_EACH(MB_MAP_CPP_ENTRY, MB_MAP_COMMA, __VA_ARGS__)).valid(), \
                  "Yambex: invalid map; inspect tables and rules"); \
    static constexpr MbTableMap name = \
        mbStaticMap(MB_MAP_EACH(MB_MAP_CPP_ENTRY, MB_MAP_COMMA, __VA_ARGS__)).map(); \
    int8_t MB_MAP_CAT(mbMapBind_, name)(MbBase* mb) { \
        if (!mb) return -1; \
        mbBindMap(mb, &name); \
        return 0; \
    } \
    typedef int MB_MAP_CAT(mb_map_definition_, name)
#elif defined(MB_STATIC_MAP_ONLY)
/* Only expansion is rejected: C core/consumer files may include this header. */
#define MB_DEFINE_MAP(name, ...) \
    typedef char MB_ERROR_MAP_REQUIRES_RUNTIME_BUILDER_OR_CONSTEXPR_CPP11[-1]
#else
#define MB_DEFINE_MAP(name, ...) \
    MB_DECLARE_MAP(name); \
    static MbTableMap name; \
    int8_t MB_MAP_CAT(mbMapBind_, name)(MbBase* mb) { \
        MbTableRefs mb_map_refs = mbTableRefsInit(); \
        if (!mb) return -1; \
        MB_MAP_EACH(MB_MAP_RUNTIME_ENTRY, MB_MAP_SEMICOLON, __VA_ARGS__); \
        return mbBuildAndBindMap(mb, &name, &mb_map_refs); \
    } \
    typedef int MB_MAP_CAT(mb_map_definition_, name)
#endif
#endif /* MB_MAP_DEFINITION_H */
