#ifndef MB_MASTER_TYPES_H
#define MB_MASTER_TYPES_H
/* Master-only dispatch. Shared IDs, MbValue and slave conversions are unchanged. */
#if defined(YAMBEX_MASTER_TYPES)
#define MB_M_SELECTED(t) MB_PP_REPEAT_CAT(MB_M_SELECTED_,t)
#define MB_M_SELECT(t) MB_M_SELECTED(t)=1,
enum { YAMBEX_MASTER_TYPES(MB_M_SELECT) MB_M_SELECTED_END=0 };
#undef MB_M_SELECT
#define MB_M_TYPE_CHECK(t) MB_FIELD_CHECK(MB_M_SELECTED(t))
#define MB_M_ACTIVE(symbol,native,member) \
static inline int mb_m_active_MB_TYPE_##symbol(MbValue *v) { \
    native n; memcpy(&n,v,sizeof(n)); v->member=n; return 0; }
#if MB_LONGEST_TYPE_BYTES >= 1u
MB_M_ACTIVE(UINT8,uint8_t,u8)
static inline int mb_m_wire_MB_TYPE_UINT8(void *p,uint16_t words)
{
    if(words!=1u) return -1;
#if !defined(MB_8BIT_IN_HIGH_BYTE)
    mb_swap_word_bytes((uint8_t *)p,1);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_UINT8 mb_m_wire_MB_TYPE_UINT8
#define mb_m_to_MB_TYPE_UINT8 mb_m_wire_MB_TYPE_UINT8
#endif
#if MB_LONGEST_TYPE_BYTES >= 1u
MB_M_ACTIVE(INT8,int8_t,i8)
static inline int mb_m_wire_MB_TYPE_INT8(void *p,uint16_t words)
{
    if(words!=1u) return -1;
#if !defined(MB_8BIT_IN_HIGH_BYTE)
    mb_swap_word_bytes((uint8_t *)p,1);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_INT8 mb_m_wire_MB_TYPE_INT8
#define mb_m_to_MB_TYPE_INT8 mb_m_wire_MB_TYPE_INT8
#endif
#if MB_LONGEST_TYPE_BYTES >= 2u
MB_M_ACTIVE(UINT16,uint16_t,u16)
static inline int mb_m_wire_MB_TYPE_UINT16(void *p,uint16_t words)
{
    if(words!=1u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,2);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_UINT16 mb_m_wire_MB_TYPE_UINT16
#define mb_m_to_MB_TYPE_UINT16 mb_m_wire_MB_TYPE_UINT16
#endif
#if MB_LONGEST_TYPE_BYTES >= 2u
MB_M_ACTIVE(INT16,int16_t,i16)
static inline int mb_m_wire_MB_TYPE_INT16(void *p,uint16_t words)
{
    if(words!=1u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,2);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_INT16 mb_m_wire_MB_TYPE_INT16
#define mb_m_to_MB_TYPE_INT16 mb_m_wire_MB_TYPE_INT16
#endif
#if MB_LONGEST_TYPE_BYTES >= 4u
MB_M_ACTIVE(UINT32_ABCD,uint32_t,u32)
static inline int mb_m_wire_MB_TYPE_UINT32_ABCD(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_UINT32_ABCD mb_m_wire_MB_TYPE_UINT32_ABCD
#define mb_m_to_MB_TYPE_UINT32_ABCD mb_m_wire_MB_TYPE_UINT32_ABCD
MB_M_ACTIVE(UINT32_BADC,uint32_t,u32)
static inline int mb_m_wire_MB_TYPE_UINT32_BADC(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_swap_word_bytes((uint8_t *)p,2);
    return 0;
}
#define mb_m_from_MB_TYPE_UINT32_BADC mb_m_wire_MB_TYPE_UINT32_BADC
#define mb_m_to_MB_TYPE_UINT32_BADC mb_m_wire_MB_TYPE_UINT32_BADC
MB_M_ACTIVE(UINT32_CDAB,uint32_t,u32)
static inline int mb_m_wire_MB_TYPE_UINT32_CDAB(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_reverse_word_order((uint8_t *)p,2);
    return 0;
}
#define mb_m_from_MB_TYPE_UINT32_CDAB mb_m_wire_MB_TYPE_UINT32_CDAB
#define mb_m_to_MB_TYPE_UINT32_CDAB mb_m_wire_MB_TYPE_UINT32_CDAB
MB_M_ACTIVE(UINT32_DCBA,uint32_t,u32)
static inline int mb_m_wire_MB_TYPE_UINT32_DCBA(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_reverse_bytes((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_UINT32_DCBA mb_m_wire_MB_TYPE_UINT32_DCBA
#define mb_m_to_MB_TYPE_UINT32_DCBA mb_m_wire_MB_TYPE_UINT32_DCBA
#endif
#if MB_LONGEST_TYPE_BYTES >= 4u
MB_M_ACTIVE(INT32_ABCD,int32_t,i32)
static inline int mb_m_wire_MB_TYPE_INT32_ABCD(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_INT32_ABCD mb_m_wire_MB_TYPE_INT32_ABCD
#define mb_m_to_MB_TYPE_INT32_ABCD mb_m_wire_MB_TYPE_INT32_ABCD
MB_M_ACTIVE(INT32_BADC,int32_t,i32)
static inline int mb_m_wire_MB_TYPE_INT32_BADC(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_swap_word_bytes((uint8_t *)p,2);
    return 0;
}
#define mb_m_from_MB_TYPE_INT32_BADC mb_m_wire_MB_TYPE_INT32_BADC
#define mb_m_to_MB_TYPE_INT32_BADC mb_m_wire_MB_TYPE_INT32_BADC
MB_M_ACTIVE(INT32_CDAB,int32_t,i32)
static inline int mb_m_wire_MB_TYPE_INT32_CDAB(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_reverse_word_order((uint8_t *)p,2);
    return 0;
}
#define mb_m_from_MB_TYPE_INT32_CDAB mb_m_wire_MB_TYPE_INT32_CDAB
#define mb_m_to_MB_TYPE_INT32_CDAB mb_m_wire_MB_TYPE_INT32_CDAB
MB_M_ACTIVE(INT32_DCBA,int32_t,i32)
static inline int mb_m_wire_MB_TYPE_INT32_DCBA(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_reverse_bytes((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_INT32_DCBA mb_m_wire_MB_TYPE_INT32_DCBA
#define mb_m_to_MB_TYPE_INT32_DCBA mb_m_wire_MB_TYPE_INT32_DCBA
#endif
#if MB_LONGEST_TYPE_BYTES >= 4u
MB_M_ACTIVE(FLOAT_ABCD,float,f32)
static inline int mb_m_wire_MB_TYPE_FLOAT_ABCD(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_FLOAT_ABCD mb_m_wire_MB_TYPE_FLOAT_ABCD
#define mb_m_to_MB_TYPE_FLOAT_ABCD mb_m_wire_MB_TYPE_FLOAT_ABCD
MB_M_ACTIVE(FLOAT_BADC,float,f32)
static inline int mb_m_wire_MB_TYPE_FLOAT_BADC(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_swap_word_bytes((uint8_t *)p,2);
    return 0;
}
#define mb_m_from_MB_TYPE_FLOAT_BADC mb_m_wire_MB_TYPE_FLOAT_BADC
#define mb_m_to_MB_TYPE_FLOAT_BADC mb_m_wire_MB_TYPE_FLOAT_BADC
MB_M_ACTIVE(FLOAT_CDAB,float,f32)
static inline int mb_m_wire_MB_TYPE_FLOAT_CDAB(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_reverse_word_order((uint8_t *)p,2);
    return 0;
}
#define mb_m_from_MB_TYPE_FLOAT_CDAB mb_m_wire_MB_TYPE_FLOAT_CDAB
#define mb_m_to_MB_TYPE_FLOAT_CDAB mb_m_wire_MB_TYPE_FLOAT_CDAB
MB_M_ACTIVE(FLOAT_DCBA,float,f32)
static inline int mb_m_wire_MB_TYPE_FLOAT_DCBA(void *p,uint16_t words)
{
    if(words!=2u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,4);
#else
    (void)p;
#endif
    mb_reverse_bytes((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_FLOAT_DCBA mb_m_wire_MB_TYPE_FLOAT_DCBA
#define mb_m_to_MB_TYPE_FLOAT_DCBA mb_m_wire_MB_TYPE_FLOAT_DCBA
#endif
#if MB_LONGEST_TYPE_BYTES >= 8u
MB_M_ACTIVE(UINT64_ABCDEFGH,uint64_t,u64)
static inline int mb_m_wire_MB_TYPE_UINT64_ABCDEFGH(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_UINT64_ABCDEFGH mb_m_wire_MB_TYPE_UINT64_ABCDEFGH
#define mb_m_to_MB_TYPE_UINT64_ABCDEFGH mb_m_wire_MB_TYPE_UINT64_ABCDEFGH
MB_M_ACTIVE(UINT64_BADCFEHG,uint64_t,u64)
static inline int mb_m_wire_MB_TYPE_UINT64_BADCFEHG(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    mb_swap_word_bytes((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_UINT64_BADCFEHG mb_m_wire_MB_TYPE_UINT64_BADCFEHG
#define mb_m_to_MB_TYPE_UINT64_BADCFEHG mb_m_wire_MB_TYPE_UINT64_BADCFEHG
MB_M_ACTIVE(UINT64_GHEFCDAB,uint64_t,u64)
static inline int mb_m_wire_MB_TYPE_UINT64_GHEFCDAB(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    mb_reverse_word_order((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_UINT64_GHEFCDAB mb_m_wire_MB_TYPE_UINT64_GHEFCDAB
#define mb_m_to_MB_TYPE_UINT64_GHEFCDAB mb_m_wire_MB_TYPE_UINT64_GHEFCDAB
MB_M_ACTIVE(UINT64_HGFEDCBA,uint64_t,u64)
static inline int mb_m_wire_MB_TYPE_UINT64_HGFEDCBA(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    mb_reverse_bytes((uint8_t *)p,8);
    return 0;
}
#define mb_m_from_MB_TYPE_UINT64_HGFEDCBA mb_m_wire_MB_TYPE_UINT64_HGFEDCBA
#define mb_m_to_MB_TYPE_UINT64_HGFEDCBA mb_m_wire_MB_TYPE_UINT64_HGFEDCBA
#endif
#if MB_LONGEST_TYPE_BYTES >= 8u
MB_M_ACTIVE(INT64_ABCDEFGH,int64_t,i64)
static inline int mb_m_wire_MB_TYPE_INT64_ABCDEFGH(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    return 0;
}
#define mb_m_from_MB_TYPE_INT64_ABCDEFGH mb_m_wire_MB_TYPE_INT64_ABCDEFGH
#define mb_m_to_MB_TYPE_INT64_ABCDEFGH mb_m_wire_MB_TYPE_INT64_ABCDEFGH
MB_M_ACTIVE(INT64_BADCFEHG,int64_t,i64)
static inline int mb_m_wire_MB_TYPE_INT64_BADCFEHG(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    mb_swap_word_bytes((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_INT64_BADCFEHG mb_m_wire_MB_TYPE_INT64_BADCFEHG
#define mb_m_to_MB_TYPE_INT64_BADCFEHG mb_m_wire_MB_TYPE_INT64_BADCFEHG
MB_M_ACTIVE(INT64_GHEFCDAB,int64_t,i64)
static inline int mb_m_wire_MB_TYPE_INT64_GHEFCDAB(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    mb_reverse_word_order((uint8_t *)p,4);
    return 0;
}
#define mb_m_from_MB_TYPE_INT64_GHEFCDAB mb_m_wire_MB_TYPE_INT64_GHEFCDAB
#define mb_m_to_MB_TYPE_INT64_GHEFCDAB mb_m_wire_MB_TYPE_INT64_GHEFCDAB
MB_M_ACTIVE(INT64_HGFEDCBA,int64_t,i64)
static inline int mb_m_wire_MB_TYPE_INT64_HGFEDCBA(void *p,uint16_t words)
{
    if(words!=4u) return -1;
#if !defined(MB_EXPECT_BIG_ENDIAN)
    mb_reverse_bytes((uint8_t *)p,8);
#else
    (void)p;
#endif
    mb_reverse_bytes((uint8_t *)p,8);
    return 0;
}
#define mb_m_from_MB_TYPE_INT64_HGFEDCBA mb_m_wire_MB_TYPE_INT64_HGFEDCBA
#define mb_m_to_MB_TYPE_INT64_HGFEDCBA mb_m_wire_MB_TYPE_INT64_HGFEDCBA
#endif
#define MB_M_USER_CODEC(symbol,id,native,member,words,to,from) \
    MB_M_ACTIVE(symbol,native,member) \
    static inline int mb_m_to_MB_TYPE_##symbol(void *p,uint16_t n) { return to(p,n); } \
    static inline int mb_m_from_MB_TYPE_##symbol(void *p,uint16_t n) { return from(p,n); }
YAMBEX_USER_TYPES(MB_M_USER_CODEC)
#undef MB_M_USER_CODEC
#undef MB_M_ACTIVE
static inline uint16_t mb_m_words(MbDataType t) {
    switch(t) {
#define MB_M_CASE(t) case t: return MB_FIELD_TYPE_WORDS(t);
    YAMBEX_MASTER_TYPES(MB_M_CASE)
#undef MB_M_CASE
    default:return 0;
    }
}
static inline size_t mb_m_size(MbDataType t,uint16_t words) {
    (void)words;
    switch(t) {
#define MB_M_CASE(t) case t: return sizeof(MB_FIELD_NATIVE_TYPE(t));
    YAMBEX_MASTER_TYPES(MB_M_CASE)
#undef MB_M_CASE
    default:return 0;
    }
}
static inline int mb_m_activate(MbDataType t,MbValue *v,uint16_t words) {
    (void)words;
    switch(t) {
#define MB_M_CASE(t) case t: return MB_PP_REPEAT_CAT(mb_m_active_,t)(v);
    YAMBEX_MASTER_TYPES(MB_M_CASE)
#undef MB_M_CASE
    default:return -1;
    }
}
#if MB_M_READ_REGS
static inline int mb_m_from(MbDataType t,void *p,uint16_t words) {
    switch(t) {
#define MB_M_CASE(t) case t: return MB_PP_REPEAT_CAT(mb_m_from_,t)(p,words);
    YAMBEX_MASTER_TYPES(MB_M_CASE)
#undef MB_M_CASE
    default:return -1;
    }
}
#endif
#if MB_M_WRITE_REGS
static inline int mb_m_to(MbDataType t,void *p,uint16_t words) {
    switch(t) {
#define MB_M_CASE(t) case t: return MB_PP_REPEAT_CAT(mb_m_to_,t)(p,words);
    YAMBEX_MASTER_TYPES(MB_M_CASE)
#undef MB_M_CASE
    default:return -1;
    }
}
#endif
#else
#define MB_M_TYPE_CHECK(t) 0u
#define mb_m_words mbDataTypeDefaultWordCount
#define mb_m_size mbDataTypeValueByteCount
#define mb_m_activate mbDataTypeActivateValue
#define mb_m_from mbDataTypeFromWire
#define mb_m_to mbDataTypeToWire
#endif
#endif
