/* Optional X-macro declarations. No runtime objects beyond the chosen tables. */
#ifndef YAMBEX_XMACRO_H
#define YAMBEX_XMACRO_H

#include "yambex.h"

/* LIST(X): X(name, address, binding, access, check, post, broadcast).
 * Optional rules are tuples; NULL and empty arguments omit a rule.
 * Each projection emits its own trailing commas. Do not add a comma after LIST.
 * See docs/ru/technical/x-macro.md for mixed tables and disabled categories.
 */
#define MB_X_UNPAREN(...) __VA_ARGS__
#define MB_X_UNWRAP(tuple) MB_X_UNPAREN tuple
#define MB_X_CAT_(a, b) a##b
#define MB_X_CAT(a, b) MB_X_CAT_(a, b)
#define MB_X_HAS_COMMA_(a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,result,...) result
#define MB_X_HAS_COMMA(...) \
    MB_X_HAS_COMMA_(__VA_ARGS__,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0)
/* A supported rule always has at least two comma-separated tuple elements.
 * NULL, ((void*)0), __null, nullptr and an empty argument contain no such comma.
 */
#define MB_X_PRESENT(option) MB_X_HAS_COMMA(MB_X_UNPAREN option)
/* Only omission may expand to no initializer. Leave an unknown bare
 * spelling in the translation unit, including a misspelled function macro. */
#define MB_X_PAREN_PROBE(...) ,
#define MB_X_PAREN(option) MB_X_HAS_COMMA(MB_X_PAREN_PROBE option)
#define MB_X_OMIT_WORD_(word) MB_X_NULL_WORD_ ## word
#define MB_X_NULL_WORD_
#define MB_X_NULL_WORD_0
#define MB_X_NULL_WORD_0L
#define MB_X_NULL_WORD_0U
#define MB_X_NULL_WORD_0UL
#define MB_X_NULL_WORD___null
#define MB_X_NULL_WORD_nullptr
#define MB_X_OMIT_0(option) MB_X_OMIT_WORD_(option)
/* Strip ordinary parentheses around a bare name before checking its spelling.
 * Cast-style NULL has a leading parenthesis inside the outer pair. */
#define MB_X_OMIT_INNER_0(inner) MB_X_OMIT_WORD_(inner)
#define MB_X_OMIT_INNER_1(inner)
#define MB_X_OMIT_INNER(inner) MB_X_CAT(MB_X_OMIT_INNER_,MB_X_PAREN(inner))(inner)
#define MB_X_OMIT_1(option) MB_X_OMIT_INNER(MB_X_UNWRAP(option))
#define MB_X_OMIT(option) MB_X_CAT(MB_X_OMIT_,MB_X_PAREN(option))(option)
#define MB_X_EMIT_0(fn, address, span, option) MB_X_OMIT(option)

/* Check parenthesized NULL in the compiler; never inspect a present tuple's
 * payload, which can refer to callbacks absent in a disabled configuration. */
#define MB_X_CHECK_NULL_0(option) MB_X_OMIT_WORD_(option)
#ifdef __cplusplus
#define MB_X_CHECK_NULL_1(option) + MB_TABLE_REPEAT_CHECK((option) == nullptr)
#else
/* A C null pointer constant selects the other operand's pointer type.
 * sizeof does not evaluate the conditional and remains an integer constant. */
struct MbXNullCheck { char member; };
#define MB_X_CHECK_NULL_1(option) + 0u * sizeof((1 ? (option) : (struct MbXNullCheck*)0)->member)
#endif
#define MB_X_CHECK_OPTION_0(option) MB_X_CAT(MB_X_CHECK_NULL_,MB_X_PAREN(option))(option)
#define MB_X_CHECK_OPTION_1(option)
#define MB_X_CHECK_OPTION(option) MB_X_CAT(MB_X_CHECK_OPTION_,MB_X_PRESENT(option))(option)
#define MB_X_OPTIONS(access, check, post, broadcast) \
    MB_X_CHECK_OPTION(access) MB_X_CHECK_OPTION(check) MB_X_CHECK_OPTION(post) MB_X_CHECK_OPTION(broadcast)
#define MB_X_CHECK_ROW(name, address, binding, access, check, post, broadcast) \
    MB_X_OPTIONS(access, check, post, broadcast)

#define MB_X_EMIT_1(fn, address, span, option) fn(address, span, option),
#define MB_X_EMIT(fn, address, span, option) \
    MB_X_CAT(MB_X_EMIT_, MB_X_PRESENT(option))(fn, address, span, option)

/* factory(address, ...) must describe precisely span consecutive Modbus units.
 * The generic binding also supports existing *_A, *_FROM, *_F and buffer macros.
 */
#define MB_X_BIND(span, factory, ...) ((span), factory, (__VA_ARGS__))
#define MB_X_SPAN_(span, factory, args) span
#define MB_X_SPAN(binding) MB_X_SPAN_ binding
#define MB_X_ADDRESS(address, span) \
    ((uintmax_t)(address) + \
     MB_TABLE_REPEAT_CHECK(((uintmax_t)(address) >> 16) == 0u) + \
     MB_TABLE_REPEAT_CHECK((uintmax_t)(span) - 1u < UINT16_MAX) + \
     MB_TABLE_REPEAT_CHECK((uintmax_t)(span) <= (uintmax_t)UINT16_MAX + 1u - (uintmax_t)(address)))
#define MB_X_DATA_CALL_(factory, address, ...) factory(address, __VA_ARGS__)
#define MB_X_DATA_CALL(factory, address, args) MB_X_DATA_CALL_(factory, address, MB_X_UNPAREN args)
#define MB_X_DATA_BIND_(address, span, factory, args) \
    MB_X_DATA_CALL(factory, MB_X_ADDRESS(address, span), args)
#define MB_X_DATA_BIND(address, ...) MB_X_DATA_BIND_(address, __VA_ARGS__)
#define MB_X_DATA(name, address, binding, access, check, post, broadcast) \
    MB_X_DATA_BIND((address MB_X_OPTIONS(access, check, post, broadcast)), MB_X_UNPAREN binding),

#define MB_X_HREG(type, pointer) \
    MB_X_BIND(MB_FIELD_TYPE_WORDS(type), HREG, MB_FIELD_TYPE_WORDS(type), type, pointer)
#define MB_X_IREG(type, pointer) \
    MB_X_BIND(MB_FIELD_TYPE_WORDS(type), IREG, MB_FIELD_TYPE_WORDS(type), type, pointer)
#define MB_X_COIL(type, pointer) MB_X_BIND(MB_BIT_TYPE_SCALAR_BITS(type), COIL, MB_BIT_TYPE_SCALAR_BITS(type), type, pointer)
#define MB_X_DI(type, pointer) MB_X_BIND(MB_BIT_TYPE_SCALAR_BITS(type), DI, MB_BIT_TYPE_SCALAR_BITS(type), type, pointer)

#define MB_X_HREG_N(words, type, pointer) MB_X_BIND(words, HREG, words, type, pointer)
#define MB_X_IREG_N(words, type, pointer) MB_X_BIND(words, IREG, words, type, pointer)
#define MB_X_HREG_STRING(words, buffer) MB_X_BIND(words, HREG_STRING_BUFFER, words, buffer)
#define MB_X_IREG_STRING(words, buffer) MB_X_BIND(words, IREG_STRING_BUFFER, words, buffer)

/* Array-of-structures helpers create independent pointers to real fields.
 * Rules cover the whole consecutive remote range, not the native RAM stride.
 */
#define MB_X_HREG_FIELD_A(type, array, field, count) \
    MB_X_BIND((uintmax_t)MB_FIELD_TYPE_WORDS(type)*(count), HREG_FIELD_A, type, array, field, count)
#define MB_X_IREG_FIELD_A(type, array, field, count) \
    MB_X_BIND((uintmax_t)MB_FIELD_TYPE_WORDS(type)*(count), IREG_FIELD_A, type, array, field, count)
#define MB_X_COIL_FIELD_A(type, array, field, count) \
    MB_X_BIND((uintmax_t)MB_BIT_TYPE_SCALAR_BITS(type)*(count), COIL_FIELD_A, type, array, field, count)
#define MB_X_DI_FIELD_A(type, array, field, count) \
    MB_X_BIND((uintmax_t)MB_BIT_TYPE_SCALAR_BITS(type)*(count), DI_FIELD_A, type, array, field, count)

#define MB_X_ACCESS(read_level, write_level) (read_level, write_level)
#define MB_X_CHECK(rule, ...) (rule, __VA_ARGS__)
#define MB_X_POST(mask) (mask, 0)
#define MB_X_BROADCAST() (0, 0)

#define MB_X_ACCESS_CALL_(rule, address, span, ...) rule(address, span, __VA_ARGS__)
#define MB_X_ACCESS_CALL(rule, address, span, option) \
    MB_X_ACCESS_CALL_(rule, address, span, MB_X_UNPAREN option)
#define MB_X_REG_ACCESS_(address, span, option) MB_X_ACCESS_CALL(AREG, address, span, option)
#define MB_X_BIT_ACCESS_(address, span, option) MB_X_ACCESS_CALL(ABIT, address, span, option)
#define MB_X_CHECK_CALL_(address, span, rule, ...) rule(address, span, __VA_ARGS__)
#define MB_X_CHECK_CALL(address, span, ...) MB_X_CHECK_CALL_(address, span, __VA_ARGS__)
#define MB_X_CHECK_(address, span, option) MB_X_CHECK_CALL(address, span, MB_X_UNPAREN option)
#define MB_X_POST_MASK_(mask, unused) mask
#define MB_X_REG_POST_(address, span, option) MB_REG_POST_WRITE(address, span, MB_X_POST_MASK_ option)
#define MB_X_COIL_POST_(address, span, option) MB_COIL_POST_WRITE(address, span, MB_X_POST_MASK_ option)
#define MB_X_REG_BROADCAST_(address, span, option) MB_BROADCAST_REG(address, span)
#define MB_X_COIL_BROADCAST_(address, span, option) MB_BROADCAST_COIL(address, span)
#define MB_X_RULE(fn, address, binding, option) \
    MB_X_EMIT(fn, MB_X_ADDRESS(address, MB_X_SPAN(binding)), MB_X_SPAN(binding), option)

/* Feature-specific projections drop unused options without creating references
 * to application callbacks. Table declarations themselves remain explicit.
 */
#if MB_MAP_HAS_HOLDING_ACCESS || MB_MAP_HAS_INPUT_ACCESS
#define MB_X_REG_ACCESS(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_REG_ACCESS_, address, binding, access)
#else
#define MB_X_REG_ACCESS(name, address, binding, access, check, post, broadcast)
#endif
#if MB_MAP_HAS_COIL_ACCESS || MB_MAP_HAS_DISCRETE_INPUT_ACCESS
#define MB_X_BIT_ACCESS(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_BIT_ACCESS_, address, binding, access)
#else
#define MB_X_BIT_ACCESS(name, address, binding, access, check, post, broadcast)
#endif
#if MB_MAP_HAS_HOLDING_VALIDATIONS || MB_MAP_HAS_COIL_VALIDATIONS
#define MB_X_CHECKS(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_CHECK_, address, binding, check)
#else
#define MB_X_CHECKS(name, address, binding, access, check, post, broadcast)
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS) && !defined(MB_DISABLE_HOLDING_REGS)
#define MB_X_REG_POST(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_REG_POST_, address, binding, post)
#else
#define MB_X_REG_POST(name, address, binding, access, check, post, broadcast)
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS) && !defined(MB_DISABLE_COILS)
#define MB_X_COIL_POST(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_COIL_POST_, address, binding, post)
#else
#define MB_X_COIL_POST(name, address, binding, access, check, post, broadcast)
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES) && !defined(MB_DISABLE_HOLDING_REGS)
#define MB_X_REG_BROADCAST(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_REG_BROADCAST_, address, binding, broadcast)
#else
#define MB_X_REG_BROADCAST(name, address, binding, access, check, post, broadcast)
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES) && !defined(MB_DISABLE_COILS)
#define MB_X_COIL_BROADCAST(name, address, binding, access, check, post, broadcast) \
    MB_X_RULE(MB_X_COIL_BROADCAST_, address, binding, broadcast)
#else
#define MB_X_COIL_BROADCAST(name, address, binding, access, check, post, broadcast)
#endif

/* Explicit nonempty categories: no zero-length arrays or dummy descriptors.
 * Use only enabled categories, just as with MB_MAP_* in MB_DEFINE_MAP.
 * The category prefix also selects the descriptor type and row projection.
 */
#define MB_X_TABLE_HOLDING (MbHoldingRegItem, MB_X_DATA)
#define MB_X_TABLE_INPUT (MbInputRegItem, MB_X_DATA)
#define MB_X_TABLE_COILS (MbCoilItem, MB_X_DATA)
#define MB_X_TABLE_DISCRETE_INPUTS (MbDiscreteInputItem, MB_X_DATA)
#define MB_X_TABLE_HOLDING_ACCESS (MbRegAccessRule, MB_X_REG_ACCESS)
#define MB_X_TABLE_INPUT_ACCESS (MbRegAccessRule, MB_X_REG_ACCESS)
#define MB_X_TABLE_COIL_ACCESS (MbBitAccessRule, MB_X_BIT_ACCESS)
#define MB_X_TABLE_DISCRETE_INPUT_ACCESS (MbBitAccessRule, MB_X_BIT_ACCESS)
#define MB_X_TABLE_HOLDING_VALIDATIONS (MbRegValidationRule, MB_X_CHECKS)
#define MB_X_TABLE_COIL_VALIDATIONS (MbCoilValidationRule, MB_X_CHECKS)
#define MB_X_TABLE_HOLDING_POST_WRITES (MbRegPostWriteRule, MB_X_REG_POST)
#define MB_X_TABLE_COIL_POST_WRITES (MbCoilPostWriteRule, MB_X_COIL_POST)
#define MB_X_TABLE_HOLDING_BROADCAST (MbBroadcastRegRule, MB_X_REG_BROADCAST)
#define MB_X_TABLE_COIL_BROADCAST (MbBroadcastBitRule, MB_X_COIL_BROADCAST)
#define MB_X_VALIDATE_LIST(name, list) \
    typedef char MB_X_CAT(name, _valid_options)[1 list(MB_X_CHECK_ROW)]
#define MB_X_TABLE_(name, list, type, projection) \
    MB_X_VALIDATE_LIST(name, list); \
    static MB_TABLE(type, name) = { list(projection) }; \
    typedef char MB_X_CAT(name, _must_not_be_empty)[(MB_TABLE_ARRAY_COUNT(name)>0u)?1:-1]
#define MB_X_TABLE_EXPAND(name, list, ...) MB_X_TABLE_(name, list, __VA_ARGS__)
#define MB_X_TABLE(category, name, list) \
    typedef char MB_X_CAT(name, _category_must_be_enabled)[MB_X_CAT(MB_X_ENABLED_, category)?1:-1]; \
    MB_X_TABLE_EXPAND(name, list, MB_X_UNWRAP(MB_X_CAT(MB_X_TABLE_, category)))

#if defined(MB_DISABLE_HOLDING_REGS)
#define MB_X_ENABLED_HOLDING 0
#else
#define MB_X_ENABLED_HOLDING 1
#endif
#if defined(MB_DISABLE_INPUT_REGS)
#define MB_X_ENABLED_INPUT 0
#else
#define MB_X_ENABLED_INPUT 1
#endif
#if defined(MB_DISABLE_COILS)
#define MB_X_ENABLED_COILS 0
#else
#define MB_X_ENABLED_COILS 1
#endif
#if defined(MB_DISABLE_DISCRETE_INPUTS)
#define MB_X_ENABLED_DISCRETE_INPUTS 0
#else
#define MB_X_ENABLED_DISCRETE_INPUTS 1
#endif
#define MB_X_ENABLED_HOLDING_ACCESS MB_MAP_HAS_HOLDING_ACCESS
#define MB_X_ENABLED_INPUT_ACCESS MB_MAP_HAS_INPUT_ACCESS
#define MB_X_ENABLED_COIL_ACCESS MB_MAP_HAS_COIL_ACCESS
#define MB_X_ENABLED_DISCRETE_INPUT_ACCESS MB_MAP_HAS_DISCRETE_INPUT_ACCESS
#define MB_X_ENABLED_HOLDING_VALIDATIONS MB_MAP_HAS_HOLDING_VALIDATIONS
#define MB_X_ENABLED_COIL_VALIDATIONS MB_MAP_HAS_COIL_VALIDATIONS
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#define MB_X_ENABLED_HOLDING_POST_WRITES MB_X_ENABLED_HOLDING
#define MB_X_ENABLED_COIL_POST_WRITES MB_X_ENABLED_COILS
#else
#define MB_X_ENABLED_HOLDING_POST_WRITES 0
#define MB_X_ENABLED_COIL_POST_WRITES 0
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#define MB_X_ENABLED_HOLDING_BROADCAST MB_X_ENABLED_HOLDING
#define MB_X_ENABLED_COIL_BROADCAST MB_X_ENABLED_COILS
#else
#define MB_X_ENABLED_HOLDING_BROADCAST 0
#define MB_X_ENABLED_COIL_BROADCAST 0
#endif

#endif /* YAMBEX_XMACRO_H */
