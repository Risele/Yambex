#ifndef MB_MASTER_STATIC_PLAN_HPP
#define MB_MASTER_STATIC_PLAN_HPP
/* C++11 constant evaluation only. The executor remains C99. */
namespace yambex_master_detail {
constexpr bool bits(unsigned fc) { return fc==1 || fc==2 || fc==5 || fc==15; }
constexpr bool writing(unsigned fc) { return fc>=5; }
constexpr bool enabled(unsigned fc) {
    return (fc==1 && MB_M_FC01) || (fc==2 && MB_M_FC02) ||
        (fc==3 && MB_M_FC03) || (fc==4 && MB_M_FC04) ||
        (fc==5 && MB_M_FC05) || (fc==6 && MB_M_FC06) ||
        (fc==15 && MB_M_FC15) || (fc==16 && MB_M_FC16);
}
constexpr unsigned limit(const MbMasterGroup &g) {
    return g.max_quantity && g.max_quantity<(bits(g.function)?(writing(g.function)?1968u:2000u):(writing(g.function)?123u:125u)) ?
        g.max_quantity:(bits(g.function)?(writing(g.function)?1968u:2000u):(writing(g.function)?123u:125u));
}
constexpr bool allowed(MbDataType t) {
#if defined(YAMBEX_MASTER_TYPES)
#define MB_M_ALLOWED_CASE(type) || t==type
    return false YAMBEX_MASTER_TYPES(MB_M_ALLOWED_CASE);
#undef MB_M_ALLOWED_CASE
#else
#define MB_M_ALLOWED_USER(symbol,id,native,member,words,to,from) || t==MB_TYPE_##symbol
    return ((unsigned)t<=MB_TYPE_INT64_HGFEDCBA && t!=MB_TYPE_STRING) YAMBEX_USER_TYPES(MB_M_ALLOWED_USER);
#undef MB_M_ALLOWED_USER
#endif
}
constexpr size_t typeSize(MbDataType t) {
#define MB_M_SIZE_USER(symbol,id,native,member,words,to,from) t==MB_TYPE_##symbol?sizeof(native):
    return YAMBEX_USER_TYPES(MB_M_SIZE_USER)
        (t==MB_TYPE_UINT8 || t==MB_TYPE_INT8)?1u:
        (t==MB_TYPE_UINT16 || t==MB_TYPE_INT16)?2u:
        (t==MB_TYPE_UINT32_ABCD || t==MB_TYPE_INT32_ABCD || t==MB_TYPE_FLOAT_ABCD ||
         (t>=MB_TYPE_UINT32_BADC && t<=MB_TYPE_FLOAT_DCBA))?4u:
        (t==MB_TYPE_UINT64_ABCDEFGH || t==MB_TYPE_INT64_ABCDEFGH ||
         (t>=MB_TYPE_UINT64_BADCFEHG && t<=MB_TYPE_INT64_HGFEDCBA))?8u:0u;
#undef MB_M_SIZE_USER
}
constexpr unsigned typeWords(MbDataType t) {
#define MB_M_WORDS_USER(symbol,id,native,member,words,to,from) t==MB_TYPE_##symbol?(words):
    return YAMBEX_USER_TYPES(MB_M_WORDS_USER) typeSize(t)==1?1u:(unsigned)(typeSize(t)/2u);
#undef MB_M_WORDS_USER
}
constexpr size_t nativeSize(const MbMasterField &f,unsigned fc) {
    return (f.flags&MB_FIELD_SKIP)?0u:bits(fc)?1u:(f.flags&MB_FIELD_BYTES)?(size_t)f.words*2u:typeSize(f.type);
}
constexpr bool validField(const MbMasterField &f,const MbMasterGroup &g) {
    return f.words && f.words<=limit(g) && (uint32_t)f.address+f.words<=65536u &&
        !(f.flags&~(MB_FIELD_OFFSET|MB_FIELD_SKIP|MB_FIELD_BREAK|MB_FIELD_BYTES|MB_FIELD_SOURCE|MB_FIELD_HANDLER)) &&
        ((f.flags&MB_FIELD_SKIP)?!writing(g.function):
         ((!(f.flags&MB_FIELD_SOURCE) || writing(g.function)) &&
          nativeSize(f,g.function)>0 && f.capacity>=nativeSize(f,g.function) &&
          (bits(g.function)?(f.words==1 && f.type==MB_TYPE_UINT8 && f.capacity==1 && !(f.flags&MB_FIELD_BYTES)):
           ((f.flags&MB_FIELD_BYTES) || (allowed(f.type) && f.words==typeWords(f.type) &&
             nativeSize(f,g.function)<=MB_LONGEST_TYPE_BYTES && (size_t)f.words*2u<=MB_LONGEST_TYPE_BYTES))) &&
          ((f.flags&MB_FIELD_HANDLER)?(!(f.flags&(MB_FIELD_OFFSET|MB_FIELD_BYTES)) &&
            (writing(g.function)?f.get!=NULL:f.apply!=NULL)):((f.flags&MB_FIELD_OFFSET) || f.data!=NULL))));
}
constexpr bool validFields(const MbMasterGroup &g,unsigned i=0) {
    return i==g.field_count || (validField(g.fields[i],g) &&
        (!i || g.fields[i].address>=(uint32_t)g.fields[i-1].address+g.fields[i-1].words) && validFields(g,i+1));
}
constexpr unsigned end(const MbMasterGroup &g,unsigned next,unsigned quantity) {
    return next==g.field_count || (g.fields[next].flags&MB_FIELD_BREAK) ||
        g.fields[next].address!=(uint32_t)g.fields[next-1].address+g.fields[next-1].words ||
        quantity+g.fields[next].words>limit(g) ? next:end(g,next+1,quantity+g.fields[next].words);
}
constexpr unsigned end(const MbMasterGroup &g,unsigned first) { return end(g,first+1,g.fields[first].words); }
constexpr unsigned partCount(const MbMasterGroup &g,unsigned first=0) {
    return first==g.field_count?0u:1u+partCount(g,end(g,first));
}
constexpr unsigned start(const MbMasterGroup &g,unsigned index,unsigned first=0) {
    return index?start(g,index-1,end(g,first)):first;
}
constexpr uintmax_t stageSize(const MbMasterGroup &g,unsigned first,unsigned last) {
    return first==last?0u:nativeSize(g.fields[first],g.function)+stageSize(g,first+1,last);
}
constexpr unsigned quantity(const MbMasterGroup &g,unsigned first,unsigned last) {
    return (unsigned)((uint32_t)g.fields[last-1].address+g.fields[last-1].words-g.fields[first].address);
}
constexpr unsigned function(const MbMasterGroup &g,unsigned q) {
    return g.function==5 && q>1?15u:g.function==6 && q>1?16u:g.function;
}
constexpr MbMasterGroupPart part(const MbMasterGroup &g,unsigned first,unsigned last) {
    return MbMasterGroupPart{(uint16_t)first,(uint16_t)(last-first),g.fields[first].address,
        (uint16_t)quantity(g,first,last),(uint8_t)function(g,quantity(g,first,last)),
        (size_t)stageSize(g,0,first),(size_t)stageSize(g,first,last)};
}
constexpr MbMasterGroupPart part(const MbMasterGroup &g,unsigned index) {
    return part(g,start(g,index),end(g,start(g,index)));
}
constexpr bool validParts(const MbMasterGroup &g,unsigned first=0) {
    return first==g.field_count || (enabled(function(g,quantity(g,first,end(g,first)))) && validParts(g,end(g,first)));
}
constexpr size_t maximum(size_t a,size_t b) {return a>b?a:b;}
constexpr size_t maxStage(const MbMasterGroup &g,unsigned first=0) {
    return first==g.field_count?0u:maximum((size_t)stageSize(g,first,end(g,first)),maxStage(g,end(g,first)));
}
constexpr size_t workspace(const MbMasterGroup &g) {
    return writing(g.function)?0u:g.publication==MB_GROUP_PUBLISH_COMPLETE?(size_t)stageSize(g,0,g.field_count):maxStage(g);
}
constexpr bool valid(const MbMasterGroup &g) {
    return g.fields && g.field_count && g.field_count<=256u && enabled(g.function) &&
        (g.publication==MB_GROUP_PUBLISH_RESPONSE || g.publication==MB_GROUP_PUBLISH_COMPLETE) &&
        validFields(g) && stageSize(g,0,g.field_count)<=SIZE_MAX && validParts(g);
}
template<unsigned... I> struct Indices {};
template<unsigned N,unsigned... I> struct MakeIndices:MakeIndices<N-1,N-1,I...> {};
template<unsigned... I> struct MakeIndices<0,I...> {typedef Indices<I...> type;};
template<unsigned N> struct Parts { MbMasterGroupPart items[N]; };
template<unsigned... I> constexpr Parts<sizeof...(I)> makeParts(const MbMasterGroup &g,Indices<I...>) {
    return Parts<sizeof...(I)>{{part(g,I)...}};
}
}
#endif
