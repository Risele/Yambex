#ifndef MB_MASTER_PLAN_DEFINITION_H
#define MB_MASTER_PLAN_DEFINITION_H
#ifdef __cplusplus
#define MB_M_PLAN_EXTERN extern "C"
#else
#define MB_M_PLAN_EXTERN extern
#endif
#define MB_M_PLAN_ARGS MbMasterGroupRun *r,MbMasterDevice *d,const MbMasterEndpoint *e,void *w,size_t n,uint32_t v,uint32_t now,uint32_t timeout
#define MB_MASTER_DECLARE_PLAN(name) \
    MB_M_PLAN_EXTERN int mbMasterPrepare_##name(void); \
    MB_M_PLAN_EXTERN size_t mbMasterWorkspace_##name(void); \
    MB_M_PLAN_EXTERN int mbMasterBegin_##name(MB_M_PLAN_ARGS)
#define MB_MASTER_PREPARE_PLAN(name) mbMasterPrepare_##name()
#define MB_MASTER_PLAN_WORKSPACE(name) mbMasterWorkspace_##name()
#define MB_MASTER_BEGIN_PLAN(name,...) mbMasterBegin_##name(__VA_ARGS__)
#if defined(__cplusplus) && __cplusplus>=201103L && defined(MB_FEATURE_MASTER_STATIC_PLANS) && !defined(MB_MASTER_TABLE_IN_RAM)
#include "mb_master_static_plan.hpp"
#define MB_MASTER_DEFINE_PLAN(name,group,capacity) \
    static_assert(::yambex_master_detail::valid(group),"YAMBEX: invalid master group or disabled function/type"); \
    static constexpr auto name##_parts MB_MASTER_TABLE_POST = ::yambex_master_detail::makeParts(group, \
        ::yambex_master_detail::MakeIndices< ::yambex_master_detail::partCount(group) >::type()); \
    static constexpr MbMasterGroupPlan name##_plan MB_MASTER_TABLE_POST = { &(group),name##_parts.items, \
        (uint16_t)::yambex_master_detail::partCount(group),::yambex_master_detail::workspace(group) }; \
    MB_M_PLAN_EXTERN int mbMasterPrepare_##name(void) {return MB_MASTER_OK;} \
    MB_M_PLAN_EXTERN size_t mbMasterWorkspace_##name(void) {return ::yambex_master_detail::workspace(group);} \
    MB_M_PLAN_EXTERN int mbMasterBegin_##name(MB_M_PLAN_ARGS) \
        {return mbMasterGroupBeginStatic(r,&name##_plan,d,e,w,n,v,now,timeout);} \
    typedef char name##_plan_defined[1]
#elif !defined(MB_MASTER_DISABLE_PLAN_BUILDER)
/* C99 and mutable RAM descriptions keep the ordinary builder. Prepare once,
 * before any run; do not mutate descriptions or rebuild while a run is active. */
#define MB_MASTER_DEFINE_PLAN(name,group,capacity) \
    static MbMasterGroupPart name##_parts[(capacity)]; \
    static MbMasterGroupPlan name##_plan; \
    MB_M_PLAN_EXTERN int mbMasterPrepare_##name(void) {return mbMasterGroupPrepare(&name##_plan,&(group),name##_parts,(capacity));} \
    MB_M_PLAN_EXTERN size_t mbMasterWorkspace_##name(void) {return name##_plan.workspace_size;} \
    MB_M_PLAN_EXTERN int mbMasterBegin_##name(MB_M_PLAN_ARGS) \
        {return mbMasterGroupBegin(r,&name##_plan,d,e,w,n,v,now,timeout);} \
    typedef char name##_plan_defined[1]
#else
#define MB_MASTER_DEFINE_PLAN(name,group,capacity) \
    typedef char name##_requires_cpp11_immutable_description[-1]
#endif
/* One description, exact field-count capacity for the C99 builder. */
#define MB_MASTER_DEFINE_GROUP_PLAN(name,fields,fc,limit,publication) \
    static MB_MASTER_TABLE(MbMasterGroup,name##_group) = { \
        {(fields),(uint16_t)(MB_FIELD_ARRAY_COUNT(fields) + MB_FIELD_CHECK(MB_FIELD_ARRAY_COUNT(fields)>0 && MB_FIELD_ARRAY_COUNT(fields)<=256)),(fc),(limit),(publication)} }; \
    MB_MASTER_DEFINE_PLAN(name,name##_group[0],MB_FIELD_ARRAY_COUNT(fields))
#endif
