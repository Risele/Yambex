/* Optional C++11 front end. The core and consumers may remain C99.
 * MB_DEFINE_STATIC_MAP forces all preparation and validation at translation time.
 * See docs/ru/technical/static-map-profile.md. */
#ifndef YAMBEX_STATIC_MAP_HPP
#define YAMBEX_STATIC_MAP_HPP
#include "yambex.h"
#ifndef MB_HAS_CPP_TABLE_CONSTEXPR
#error "Yambex static map requires C++11 and directly addressable constant tables"
#else

namespace yambex_static_detail {
template<unsigned Tag, typename T> struct Table {
    const T* items;
    uint16_t count;
    constexpr Table() : items(nullptr), count(0u) {}
    template<size_t N> constexpr Table(const T (&v)[N]) : items(v), count((uint16_t)N) {
        static_assert(N > 0u && N <= 65535u, "Yambex: invalid table count");
    }
};
template<unsigned Tag, typename T, unsigned Other, typename U> struct Select {
    static constexpr Table<Tag,T> get(Table<Other,U>) { return {}; }
};
template<unsigned Tag, typename T> struct Select<Tag,T,Tag,T> {
    static constexpr Table<Tag,T> get(Table<Tag,T> v) { return v; }
};
template<unsigned Tag, typename T> constexpr Table<Tag,T> find() { return {}; }
template<unsigned Tag, typename T, unsigned Other, typename U, typename... Tail>
constexpr Table<Tag,T> find(Table<Other,U> v, Tail... tail) {
    return Tag == Other ? Select<Tag,T,Other,U>::get(v) : find<Tag,T>(tail...);
}
template<unsigned Tag> constexpr unsigned occurrences() { return 0u; }
template<unsigned Tag, unsigned Other, typename T, typename... Tail>
constexpr unsigned occurrences(Table<Other,T>, Tail... tail) {
    return (Tag == Other ? 1u : 0u) + occurrences<Tag>(tail...);
}

constexpr uint16_t validationSpan(const MbRegValidationRule& rule) { return rule.reg_count; }
constexpr uint16_t validationSpan(const MbCoilValidationRule& rule) { return rule.bit_count; }
constexpr uint16_t largerSpan(uint16_t a, uint16_t b) { return a > b ? a : b; }
/* Divide the range to keep C++11 constexpr call depth logarithmic. */
template<typename T> constexpr uint16_t maxSpan(const T* items, uint16_t count) {
    return count == 0 ? 0 : count == 1 ? validationSpan(*items) :
        largerSpan(maxSpan(items, count / 2), maxSpan(items + count / 2, count - count / 2));
}

constexpr bool stageFits(uint8_t type, uint16_t words) {
    return 2ul * ((mbCppRegScalarWords(type) && words % mbCppRegScalarWords(type) == 0u)
        ? mbCppRegScalarWords(type) : words) <= MB_LONGEST_TYPE_BYTES;
}
constexpr bool itemValid(const MbHoldingRegItem& v) {
    return (MB_ITEM_VALUE_PTR(v) != nullptr
#if defined(MB_FEATURE_REG_CALLBACKS)
        || MB_ITEM_GETTER(v) != nullptr || MB_ITEM_SETTER(v) != nullptr
#endif
        ) && stageFits(MB_ITEM_TYPE(v), MB_ITEM_LEN(v));
}
constexpr bool tableSorted(const MbHoldingRegItem* t, uint16_t n) {
    return mbCppValidateHoldingItemsAt(t, n).ok;
}
constexpr uint16_t length(const MbHoldingRegItem& v) { return MB_ITEM_LEN(v); }
constexpr MbTableInfo info(const MbHoldingRegItem* t, uint16_t n) {
    return {t, n, (uint16_t)(n ? t[0].addr : 0u),
        (uint16_t)(n ? mbCppEndAddr(t[n-1u].addr, length(t[n-1u])) : 0u)};
}
constexpr bool itemValid(const MbInputRegItem& v) {
    return (MB_IREG_ITEM_VALUE_PTR(v) != nullptr
#if defined(MB_FEATURE_REG_CALLBACKS)
        || MB_IREG_ITEM_GETTER(v) != nullptr
#endif
        ) && stageFits(MB_IREG_ITEM_TYPE(v), MB_IREG_ITEM_LEN(v));
}
constexpr bool tableSorted(const MbInputRegItem* t, uint16_t n) {
    return mbCppValidateInputItemsAt(t, n).ok;
}
constexpr uint16_t length(const MbInputRegItem& v) { return MB_IREG_ITEM_LEN(v); }
constexpr MbTableInfo info(const MbInputRegItem* t, uint16_t n) {
    return {t, n, (uint16_t)(n ? t[0].addr : 0u),
        (uint16_t)(n ? mbCppEndAddr(t[n-1u].addr, length(t[n-1u])) : 0u)};
}
constexpr bool itemValid(const MbCoilItem& v) {
    return (MB_COIL_ITEM_VALUE_PTR(v) != nullptr
#if defined(MB_FEATURE_BIT_CALLBACKS)
        || MB_COIL_ITEM_GETTER(v) != nullptr || MB_COIL_ITEM_SETTER(v) != nullptr
#endif
        ) && MB_BIT_TYPE_IS_ENABLED(MB_COIL_ITEM_TYPE(v));
}
constexpr bool tableSorted(const MbCoilItem* t, uint16_t n) {
    return mbCppValidateCoilItemsAt(t, n).ok;
}
constexpr uint16_t length(const MbCoilItem& v) { return MB_COIL_ITEM_LEN(v); }
constexpr MbTableInfo info(const MbCoilItem* t, uint16_t n) {
    return {t, n, (uint16_t)(n ? t[0].addr : 0u),
        (uint16_t)(n ? mbCppEndAddr(t[n-1u].addr, length(t[n-1u])) : 0u)};
}
constexpr bool itemValid(const MbDiscreteInputItem& v) {
    return (MB_DI_ITEM_VALUE_PTR(v) != nullptr
#if defined(MB_FEATURE_BIT_CALLBACKS)
        || MB_DI_ITEM_GETTER(v) != nullptr
#endif
        ) && MB_BIT_TYPE_IS_ENABLED(MB_DI_ITEM_TYPE(v));
}
constexpr bool tableSorted(const MbDiscreteInputItem* t, uint16_t n) {
    return mbCppValidateDiscreteInputItemsAt(t, n).ok;
}
constexpr uint16_t length(const MbDiscreteInputItem& v) { return MB_DI_ITEM_LEN(v); }
constexpr MbTableInfo info(const MbDiscreteInputItem* t, uint16_t n) {
    return {t, n, (uint16_t)(n ? t[0].addr : 0u),
        (uint16_t)(n ? mbCppEndAddr(t[n-1u].addr, length(t[n-1u])) : 0u)};
}
template<typename T> constexpr bool itemsValid(const T* t, uint16_t n, uint16_t i=0u) {
    return i >= n || (n - i == 1 ? itemValid(t[i]) :
        itemsValid(t, mbCppMiddle(i,n), i) && itemsValid(t, n, mbCppMiddle(i,n)));
}
template<unsigned Tag, typename T> constexpr bool dataValid(Table<Tag,T> t) {
    return tableSorted(t.items,t.count) && itemsValid(t.items,t.count);
}
constexpr bool validationEnabled(const MbRegValidationRule& v) {
    return (MB_RUNTIME_REG_VALIDATION_RANGE && MB_VALIDATION_KIND(v.validation)==MB_CHECK_RANGE) ||
           (MB_RUNTIME_REG_VALIDATION_LIST && MB_VALIDATION_KIND(v.validation)==MB_CHECK_LIST) ||
           (MB_RUNTIME_REG_VALIDATION_MASK && MB_VALIDATION_KIND(v.validation)==MB_CHECK_MASK) ||
           (MB_RUNTIME_REG_VALIDATION_USER && MB_VALIDATION_KIND(v.validation)==MB_CHECK_USER);
}
constexpr bool validationEnabled(const MbCoilValidationRule& v) {
    return (MB_RUNTIME_COIL_VALIDATION_VALUE && v.kind==MB_COIL_VALIDATION_VALUE) ||
           (MB_RUNTIME_COIL_VALIDATION_USER && v.kind==MB_COIL_VALIDATION_USER) ||
           (MB_RUNTIME_COIL_VALIDATION_MASK && v.kind==MB_COIL_VALIDATION_MASK && v.bit_count<=64u);
}
template<typename T> constexpr bool validationsEnabled(const T* t, uint16_t n, uint16_t i=0u) {
    return i==n || (validationEnabled(t[i]) && validationsEnabled(t,n,(uint16_t)(i+1u)));
}
/* Broadcast and post-write ranges use the same coverage rules as access rules. */
constexpr bool covered(const MbHoldingRegItem* t, uint16_t n, uint16_t first, uint16_t end) {
    return mbCppRegAccessSpanCoveredAt(t,n,first,end).ok;
}
constexpr bool covered(const MbCoilItem* t, uint16_t n, uint16_t first, uint16_t end) {
    return mbCppBitAccessSpanCoveredAt(t,n,first,end).ok;
}
#if defined(MB_FEATURE_BROADCAST_RANGES)
constexpr uint16_t length(const MbBroadcastRegRule& r) { return r.reg_count; }
constexpr uint16_t length(const MbBroadcastBitRule& r) { return r.bit_count; }
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
constexpr uint16_t length(const MbRegPostWriteRule& r) { return r.reg_count; }
constexpr uint16_t length(const MbCoilPostWriteRule& r) { return r.bit_count; }
constexpr uint64_t declaredMask(uint16_t n) { return n>=64u ? UINT64_MAX : ((UINT64_C(1)<<n)-1u); }
template<typename T> constexpr bool masksValid(const T* t, uint16_t n, uint16_t handlers, uint16_t i=0u) {
    return i==n || (t[i].post_mask != 0u &&
        (t[i].post_mask & ~declaredMask(handlers)) == 0u && masksValid(t,n,handlers,(uint16_t)(i+1u)));
}
constexpr bool handlersValid(const MbPostWriteHandlerItem* t, uint16_t n, uint16_t i=0u) {
    return n<=MB_POST_HANDLERS_MAX && (i==n || (t[i].handler != nullptr && handlersValid(t,n,(uint16_t)(i+1u))));
}
#endif
template<typename R, typename T>
constexpr bool rangesValid(const R* r, uint16_t n, const T* t, uint16_t tn, uint16_t i=0u) {
    return i==n || (length(r[i]) != 0u && mbCppEndAddr(r[i].first_addr,length(r[i]))<=65535u &&
        (i==0u || r[i].first_addr > mbCppEndAddr(r[i-1u].first_addr,length(r[i-1u]))) &&
        covered(t,tn,r[i].first_addr,(uint16_t)mbCppEndAddr(r[i].first_addr,length(r[i]))) &&
        rangesValid(r,n,t,tn,(uint16_t)(i+1u)));
}
} // namespace yambex_static_detail

/* Each category can be supplied once, in any order. Absent categories are empty. */
template<size_t N>
constexpr yambex_static_detail::Table<0, MbCoilItem> mbStaticCoils(const MbCoilItem (&v)[N]) {
    return yambex_static_detail::Table<0, MbCoilItem>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<1, MbDiscreteInputItem> mbStaticDiscreteInputs(const MbDiscreteInputItem (&v)[N]) {
    return yambex_static_detail::Table<1, MbDiscreteInputItem>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<2, MbHoldingRegItem> mbStaticHolding(const MbHoldingRegItem (&v)[N]) {
    return yambex_static_detail::Table<2, MbHoldingRegItem>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<3, MbInputRegItem> mbStaticInput(const MbInputRegItem (&v)[N]) {
    return yambex_static_detail::Table<3, MbInputRegItem>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<4, MbRegValidationRule> mbStaticHoldingValidations(const MbRegValidationRule (&v)[N]) {
    return yambex_static_detail::Table<4, MbRegValidationRule>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<5, MbCoilValidationRule> mbStaticCoilValidations(const MbCoilValidationRule (&v)[N]) {
    return yambex_static_detail::Table<5, MbCoilValidationRule>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<6, MbBitAccessRule> mbStaticCoilAccess(const MbBitAccessRule (&v)[N]) {
    return yambex_static_detail::Table<6, MbBitAccessRule>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<7, MbBitAccessRule> mbStaticDiscreteInputAccess(const MbBitAccessRule (&v)[N]) {
    return yambex_static_detail::Table<7, MbBitAccessRule>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<8, MbRegAccessRule> mbStaticHoldingAccess(const MbRegAccessRule (&v)[N]) {
    return yambex_static_detail::Table<8, MbRegAccessRule>(v);
}
template<size_t N>
constexpr yambex_static_detail::Table<9, MbRegAccessRule> mbStaticInputAccess(const MbRegAccessRule (&v)[N]) {
    return yambex_static_detail::Table<9, MbRegAccessRule>(v);
}
#if defined(MB_FEATURE_BROADCAST_RANGES)
template<size_t N>
constexpr yambex_static_detail::Table<10, MbBroadcastRegRule> mbStaticHoldingBroadcast(const MbBroadcastRegRule (&v)[N]) {
    return yambex_static_detail::Table<10, MbBroadcastRegRule>(v);
}
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
template<size_t N>
constexpr yambex_static_detail::Table<11, MbBroadcastBitRule> mbStaticCoilBroadcast(const MbBroadcastBitRule (&v)[N]) {
    return yambex_static_detail::Table<11, MbBroadcastBitRule>(v);
}
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
template<size_t N>
constexpr yambex_static_detail::Table<12, MbPostWriteHandlerItem> mbStaticPostHandlers(const MbPostWriteHandlerItem (&v)[N]) {
    return yambex_static_detail::Table<12, MbPostWriteHandlerItem>(v);
}
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
template<size_t N>
constexpr yambex_static_detail::Table<13, MbRegPostWriteRule> mbStaticHoldingPostWrites(const MbRegPostWriteRule (&v)[N]) {
    return yambex_static_detail::Table<13, MbRegPostWriteRule>(v);
}
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
template<size_t N>
constexpr yambex_static_detail::Table<14, MbCoilPostWriteRule> mbStaticCoilPostWrites(const MbCoilPostWriteRule (&v)[N]) {
    return yambex_static_detail::Table<14, MbCoilPostWriteRule>(v);
}
#endif

class MbStaticMapDefinition {
    yambex_static_detail::Table<0, MbCoilItem> coils;
    yambex_static_detail::Table<1, MbDiscreteInputItem> discrete_inputs;
    yambex_static_detail::Table<2, MbHoldingRegItem> holding_regs;
    yambex_static_detail::Table<3, MbInputRegItem> input_regs;
    yambex_static_detail::Table<4, MbRegValidationRule> holding_reg_validations;
    yambex_static_detail::Table<5, MbCoilValidationRule> coil_validations;
    yambex_static_detail::Table<6, MbBitAccessRule> coil_access;
    yambex_static_detail::Table<7, MbBitAccessRule> discrete_input_access;
    yambex_static_detail::Table<8, MbRegAccessRule> holding_reg_access;
    yambex_static_detail::Table<9, MbRegAccessRule> input_reg_access;
#if defined(MB_FEATURE_BROADCAST_RANGES)
    yambex_static_detail::Table<10, MbBroadcastRegRule> holding_reg_broadcast;
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
    yambex_static_detail::Table<11, MbBroadcastBitRule> coil_broadcast;
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    yambex_static_detail::Table<12, MbPostWriteHandlerItem> post_write_handlers;
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    yambex_static_detail::Table<13, MbRegPostWriteRule> holding_reg_post_writes;
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    yambex_static_detail::Table<14, MbCoilPostWriteRule> coil_post_writes;
#endif
public:
    template<typename... Tables> constexpr MbStaticMapDefinition(Tables... tables)
        : coils(yambex_static_detail::find<0, MbCoilItem>(tables...))
        , discrete_inputs(yambex_static_detail::find<1, MbDiscreteInputItem>(tables...))
        , holding_regs(yambex_static_detail::find<2, MbHoldingRegItem>(tables...))
        , input_regs(yambex_static_detail::find<3, MbInputRegItem>(tables...))
        , holding_reg_validations(yambex_static_detail::find<4, MbRegValidationRule>(tables...))
        , coil_validations(yambex_static_detail::find<5, MbCoilValidationRule>(tables...))
        , coil_access(yambex_static_detail::find<6, MbBitAccessRule>(tables...))
        , discrete_input_access(yambex_static_detail::find<7, MbBitAccessRule>(tables...))
        , holding_reg_access(yambex_static_detail::find<8, MbRegAccessRule>(tables...))
        , input_reg_access(yambex_static_detail::find<9, MbRegAccessRule>(tables...))
#if defined(MB_FEATURE_BROADCAST_RANGES)
        , holding_reg_broadcast(yambex_static_detail::find<10, MbBroadcastRegRule>(tables...))
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
        , coil_broadcast(yambex_static_detail::find<11, MbBroadcastBitRule>(tables...))
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
        , post_write_handlers(yambex_static_detail::find<12, MbPostWriteHandlerItem>(tables...))
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
        , holding_reg_post_writes(yambex_static_detail::find<13, MbRegPostWriteRule>(tables...))
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
        , coil_post_writes(yambex_static_detail::find<14, MbCoilPostWriteRule>(tables...))
#endif
    {
        static_assert(yambex_static_detail::occurrences<0>(Tables()...) <= 1u, "Yambex: duplicate coils");
        static_assert(yambex_static_detail::occurrences<1>(Tables()...) <= 1u, "Yambex: duplicate discrete_inputs");
        static_assert(yambex_static_detail::occurrences<2>(Tables()...) <= 1u, "Yambex: duplicate holding_regs");
        static_assert(yambex_static_detail::occurrences<3>(Tables()...) <= 1u, "Yambex: duplicate input_regs");
        static_assert(yambex_static_detail::occurrences<4>(Tables()...) <= 1u, "Yambex: duplicate holding_reg_validations");
        static_assert(yambex_static_detail::occurrences<5>(Tables()...) <= 1u, "Yambex: duplicate coil_validations");
        static_assert(yambex_static_detail::occurrences<6>(Tables()...) <= 1u, "Yambex: duplicate coil_access");
        static_assert(yambex_static_detail::occurrences<7>(Tables()...) <= 1u, "Yambex: duplicate discrete_input_access");
        static_assert(yambex_static_detail::occurrences<8>(Tables()...) <= 1u, "Yambex: duplicate holding_reg_access");
        static_assert(yambex_static_detail::occurrences<9>(Tables()...) <= 1u, "Yambex: duplicate input_reg_access");
#if defined(MB_FEATURE_BROADCAST_RANGES)
        static_assert(yambex_static_detail::occurrences<10>(Tables()...) <= 1u, "Yambex: duplicate holding_reg_broadcast");
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
        static_assert(yambex_static_detail::occurrences<11>(Tables()...) <= 1u, "Yambex: duplicate coil_broadcast");
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
        static_assert(yambex_static_detail::occurrences<12>(Tables()...) <= 1u, "Yambex: duplicate post_write_handlers");
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
        static_assert(yambex_static_detail::occurrences<13>(Tables()...) <= 1u, "Yambex: duplicate holding_reg_post_writes");
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
        static_assert(yambex_static_detail::occurrences<14>(Tables()...) <= 1u, "Yambex: duplicate coil_post_writes");
#endif
    }
    constexpr bool validCoils() const {
#if !defined(MB_DISABLE_COILS)
        return yambex_static_detail::dataValid(coils);
#else
        return coils.count == 0u;
#endif
    }
    constexpr bool validDiscreteInputs() const {
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
        return yambex_static_detail::dataValid(discrete_inputs);
#else
        return discrete_inputs.count == 0u;
#endif
    }
    constexpr bool validHolding() const {
#if !defined(MB_DISABLE_HOLDING_REGS)
        return yambex_static_detail::dataValid(holding_regs);
#else
        return holding_regs.count == 0u;
#endif
    }
    constexpr bool validInput() const {
#if !defined(MB_DISABLE_INPUT_REGS)
        return yambex_static_detail::dataValid(input_regs);
#else
        return input_regs.count == 0u;
#endif
    }
    constexpr bool validHoldingValidations() const {
#if MB_MAP_HAS_HOLDING_VALIDATIONS
        return mbCppValidateRegValidationRulesAt(holding_reg_validations.items,holding_reg_validations.count,holding_regs.items,holding_regs.count).ok &&
            yambex_static_detail::validationsEnabled(holding_reg_validations.items,holding_reg_validations.count);
#else
        return holding_reg_validations.count == 0u;
#endif
    }
    constexpr bool validCoilValidations() const {
#if MB_MAP_HAS_COIL_VALIDATIONS
        return mbCppValidateCoilValidationRulesAt(coil_validations.items,coil_validations.count,coils.items,coils.count).ok &&
            yambex_static_detail::validationsEnabled(coil_validations.items,coil_validations.count);
#else
        return coil_validations.count == 0u;
#endif
    }
    constexpr bool validCoilAccess() const {
#if MB_MAP_HAS_COIL_ACCESS
        return mbCppValidateBitAccessRulesAt(coil_access.items,coil_access.count,coils.items,coils.count).ok;
#else
        return coil_access.count == 0u;
#endif
    }
    constexpr bool validDiscreteInputAccess() const {
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
        return mbCppValidateBitAccessRulesAt(discrete_input_access.items,discrete_input_access.count,discrete_inputs.items,discrete_inputs.count).ok;
#else
        return discrete_input_access.count == 0u;
#endif
    }
    constexpr bool validHoldingAccess() const {
#if MB_MAP_HAS_HOLDING_ACCESS
        return mbCppValidateRegAccessRulesAt(holding_reg_access.items,holding_reg_access.count,holding_regs.items,holding_regs.count).ok;
#else
        return holding_reg_access.count == 0u;
#endif
    }
    constexpr bool validInputAccess() const {
#if MB_MAP_HAS_INPUT_ACCESS
        return mbCppValidateRegAccessRulesAt(input_reg_access.items,input_reg_access.count,input_regs.items,input_regs.count).ok;
#else
        return input_reg_access.count == 0u;
#endif
    }
#if defined(MB_FEATURE_BROADCAST_RANGES)
    constexpr bool validHoldingBroadcast() const {
#if !defined(MB_DISABLE_HOLDING_REGS)
        return yambex_static_detail::rangesValid(holding_reg_broadcast.items,holding_reg_broadcast.count,holding_regs.items,holding_regs.count);
#else
        return holding_reg_broadcast.count == 0u;
#endif
    }
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
    constexpr bool validCoilBroadcast() const {
#if !defined(MB_DISABLE_COILS)
        return yambex_static_detail::rangesValid(coil_broadcast.items,coil_broadcast.count,coils.items,coils.count);
#else
        return coil_broadcast.count == 0u;
#endif
    }
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    constexpr bool validPostHandlers() const {
#if 1
        return yambex_static_detail::handlersValid(post_write_handlers.items,post_write_handlers.count);
#else
        return post_write_handlers.count == 0u;
#endif
    }
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    constexpr bool validHoldingPostWrites() const {
#if !defined(MB_DISABLE_HOLDING_REGS)
        return yambex_static_detail::rangesValid(holding_reg_post_writes.items,holding_reg_post_writes.count,holding_regs.items,holding_regs.count) &&
            yambex_static_detail::masksValid(holding_reg_post_writes.items,holding_reg_post_writes.count,post_write_handlers.count);
#else
        return holding_reg_post_writes.count == 0u;
#endif
    }
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
    constexpr bool validCoilPostWrites() const {
#if !defined(MB_DISABLE_COILS)
        return yambex_static_detail::rangesValid(coil_post_writes.items,coil_post_writes.count,coils.items,coils.count) &&
            yambex_static_detail::masksValid(coil_post_writes.items,coil_post_writes.count,post_write_handlers.count);
#else
        return coil_post_writes.count == 0u;
#endif
    }
#endif
    constexpr bool valid() const {
        return true
            && validCoils()
            && validDiscreteInputs()
            && validHolding()
            && validInput()
            && validHoldingValidations()
            && validCoilValidations()
            && validCoilAccess()
            && validDiscreteInputAccess()
            && validHoldingAccess()
            && validInputAccess()
#if defined(MB_FEATURE_BROADCAST_RANGES)
            && validHoldingBroadcast()
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
            && validCoilBroadcast()
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
            && validPostHandlers()
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
            && validHoldingPostWrites()
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
            && validCoilPostWrites()
#endif
            ;
    }
    constexpr MbTableMap map() const {
        return {
#if defined(MB_DISABLE_COILS) && defined(MB_DISABLE_DISCRETE_INPUTS) && \
    defined(MB_DISABLE_HOLDING_REGS) && defined(MB_DISABLE_INPUT_REGS) && \
    !defined(MB_FEATURE_POST_WRITE_HOOKS)
            0u,
#endif
#if !defined(MB_DISABLE_COILS)
            yambex_static_detail::info(coils.items,coils.count),
#endif
#if !defined(MB_DISABLE_DISCRETE_INPUTS)
            yambex_static_detail::info(discrete_inputs.items,discrete_inputs.count),
#endif
#if !defined(MB_DISABLE_HOLDING_REGS)
            yambex_static_detail::info(holding_regs.items,holding_regs.count),
#endif
#if !defined(MB_DISABLE_INPUT_REGS)
            yambex_static_detail::info(input_regs.items,input_regs.count),
#endif
#if MB_MAP_HAS_HOLDING_VALIDATIONS
            {holding_reg_validations.items,holding_reg_validations.count,
             yambex_static_detail::maxSpan(holding_reg_validations.items,holding_reg_validations.count)},
#endif
#if MB_MAP_HAS_COIL_VALIDATIONS
            {coil_validations.items,coil_validations.count,
             yambex_static_detail::maxSpan(coil_validations.items,coil_validations.count)},
#endif
#if MB_MAP_HAS_COIL_ACCESS
            {coil_access.items,coil_access.count},
#endif
#if MB_MAP_HAS_DISCRETE_INPUT_ACCESS
            {discrete_input_access.items,discrete_input_access.count},
#endif
#if MB_MAP_HAS_HOLDING_ACCESS
            {holding_reg_access.items,holding_reg_access.count},
#endif
#if MB_MAP_HAS_INPUT_ACCESS
            {input_reg_access.items,input_reg_access.count},
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_HOLDING_REGS)
            {holding_reg_broadcast.items,holding_reg_broadcast.count},
#endif
#endif
#if defined(MB_FEATURE_BROADCAST_RANGES)
#if !defined(MB_DISABLE_COILS)
            {coil_broadcast.items,coil_broadcast.count},
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#if 1
            {post_write_handlers.items,post_write_handlers.count},
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#if !defined(MB_DISABLE_HOLDING_REGS)
            {holding_reg_post_writes.items,holding_reg_post_writes.count},
#endif
#endif
#if defined(MB_FEATURE_POST_WRITE_HOOKS)
#if !defined(MB_DISABLE_COILS)
            {coil_post_writes.items,coil_post_writes.count},
#endif
#endif
        };
    }
};
template<typename... Tables> constexpr MbStaticMapDefinition mbStaticMap(Tables... tables) {
    return MbStaticMapDefinition(tables...);
}

/* constexpr is mandatory: no dynamic initialization fallback is possible.
 * For a C consumer, declare `extern const MbTableMap name` in an extern "C"
 * header before this definition. Do not add static before this macro. */
#define MB_DEFINE_STATIC_MAP(name, ...) \
    static_assert(mbStaticMap(__VA_ARGS__).valid(), "Yambex: invalid static map; inspect valid<Category>()"); \
    constexpr MbTableMap name = mbStaticMap(__VA_ARGS__).map()

#endif /* MB_HAS_CPP_TABLE_CONSTEXPR */
#endif /* YAMBEX_STATIC_MAP_HPP */
