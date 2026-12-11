#ifndef MB_FIELD_CHECKS_H
#define MB_FIELD_CHECKS_H
#include "mb_pp_repeat.h"
/* These helpers are compile-time only; no descriptor layout change. */
#define MB_FIELD_CHECK(condition) (0u * sizeof(char[(condition) ? 1 : -1]))
#include "mb_field_types.h"
#define MB_FIELD_NATIVE_BYTES(type) sizeof(MB_FIELD_NATIVE_TYPE(type))

#if defined(__cplusplus)
namespace yambex_detail {
    template<class T, size_t N>
    constexpr size_t fieldArrayCount(const T (&)[N]) { return N; }
    template<class T> struct FieldPlain { typedef T type; };
    template<class T> struct FieldPlain<T&> : FieldPlain<T> {};
    template<class T> struct FieldPlain<T&&> : FieldPlain<T> {};
    template<class T> struct FieldPlain<const T> : FieldPlain<T> {};
    template<class T> struct FieldPlain<volatile T> : FieldPlain<T> {};
    template<class T> struct FieldPlain<const volatile T> : FieldPlain<T> {};
    template<class A, class B> struct FieldSame { enum { value = 0 }; };
    template<class A> struct FieldSame<A, A> { enum { value = 1 }; };
    template<class T> struct FieldKind { enum { value = 0 }; };
    template<class T> struct FieldKind<T&> : FieldKind<T> {};
    template<class T> struct FieldKind<T&&> : FieldKind<T> {};
    template<class T> struct FieldKind<const T> : FieldKind<T> {};
    template<class T> struct FieldKind<volatile T> : FieldKind<T> {};
    template<class T> struct FieldKind<const volatile T> : FieldKind<T> {};
    template<> struct FieldKind<uint8_t>  { enum { value = 1 }; };
    template<> struct FieldKind<int8_t>   { enum { value = 2 }; };
    template<> struct FieldKind<uint16_t> { enum { value = 3 }; };
    template<> struct FieldKind<int16_t>  { enum { value = 4 }; };
    template<> struct FieldKind<uint32_t> { enum { value = 5 }; };
    template<> struct FieldKind<int32_t>  { enum { value = 6 }; };
    template<> struct FieldKind<float>   { enum { value = 7 }; };
    template<> struct FieldKind<uint64_t> { enum { value = 8 }; };
    template<> struct FieldKind<int64_t>  { enum { value = 9 }; };
    template<> struct FieldKind<bool>     { enum { value = 10 }; };
}
#define MB_FIELD_ARRAY_COUNT(array) (::yambex_detail::fieldArrayCount(array))
#define MB_FIELD_NATIVE_KIND(expr) (::yambex_detail::FieldKind<decltype(expr)>::value)
#else
#if defined(__GNUC__)
#define MB_FIELD_ARRAY_COUNT(array) \
    (sizeof(array) / sizeof((array)[0]) + \
     MB_FIELD_CHECK(!__builtin_types_compatible_p(__typeof__(array), __typeof__(&(array)[0]))))
#else
/* Other C compilers require an actual array by contract, like HREG_A. */
#define MB_FIELD_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))
#endif
#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define MB_FIELD_NATIVE_KIND(value) _Generic((value), \
    uint8_t: 1, int8_t: 2, uint16_t: 3, int16_t: 4, uint32_t: 5, int32_t: 6, \
    float: 7, uint64_t: 8, int64_t: 9, _Bool: 10, default: 0)
#elif defined(__GNUC__)
#define MB_FIELD_NATIVE_KIND(value) \
    (__builtin_types_compatible_p(__typeof__(value), uint8_t) ? 1 : \
     __builtin_types_compatible_p(__typeof__(value), int8_t) ? 2 : \
     __builtin_types_compatible_p(__typeof__(value), uint16_t) ? 3 : \
     __builtin_types_compatible_p(__typeof__(value), int16_t) ? 4 : \
     __builtin_types_compatible_p(__typeof__(value), uint32_t) ? 5 : \
     __builtin_types_compatible_p(__typeof__(value), int32_t) ? 6 : \
     __builtin_types_compatible_p(__typeof__(value), float) ? 7 : \
     __builtin_types_compatible_p(__typeof__(value), uint64_t) ? 8 : \
     __builtin_types_compatible_p(__typeof__(value), int64_t) ? 9 : \
     __builtin_types_compatible_p(__typeof__(value), _Bool) ? 10 : 0)
#endif
#endif

#if defined(__cplusplus)
#define MB_FIELD_TYPE_CHECK(typev, expr) \
    MB_FIELD_CHECK((::yambex_detail::FieldSame< \
        ::yambex_detail::FieldPlain<decltype(expr)>::type, MB_FIELD_NATIVE_TYPE(typev)>::value))
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
#define MB_FIELD_TYPE_CHECK(type, expr) \
    MB_FIELD_CHECK(_Generic((expr), MB_FIELD_NATIVE_TYPE(type): 1, default: 0))
#elif defined(__GNUC__)
#define MB_FIELD_TYPE_CHECK(type, expr) \
    MB_FIELD_CHECK(__builtin_types_compatible_p(__typeof__(expr), MB_FIELD_NATIVE_TYPE(type)))
#else
/* Portable C99 fallback: size is checked; matching native type is a contract. */
#define MB_FIELD_TYPE_CHECK(type, expr) 0u
#endif

/* Shared by slave bit projections and master destinations/sources. */
#if defined(MB_FIELD_NATIVE_KIND)
#define MB_FIELD_IS_BOOL(value) \
    (MB_FIELD_NATIVE_KIND(value) == 1 || MB_FIELD_NATIVE_KIND(value) == 10)
#define MB_FIELD_BOOL_TYPE_CHECK(value) \
    MB_FIELD_CHECK(MB_FIELD_IS_BOOL(value))
#else
/* Portable C99 fallback: matching native type remains an application contract. */
#define MB_FIELD_BOOL_TYPE_CHECK(value) 0u
#endif
#define MB_FIELD_WRITABLE(pointer) (0u * sizeof((*(pointer)) = (*(pointer))))

#endif
