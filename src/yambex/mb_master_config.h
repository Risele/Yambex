#ifndef MB_MASTER_CONFIG_H
#define MB_MASTER_CONFIG_H
#include "mb_config_common_validate.h"
#define MB_M_STR_I(x) #x
#define MB_M_STR(x) MB_M_STR_I(x)
#if defined(MB_MASTER_TABLE_IN_PROGMEM)
#error "MB_MASTER_TABLE_IN_PROGMEM was removed: Flash is default; use MB_MASTER_TABLE_IN_RAM for RAM"
#endif
#if defined(MB_MASTER_TABLE_IN_RAM)
typedef char mb_m_check_table_ram[(sizeof(MB_M_STR(MB_MASTER_TABLE_IN_RAM)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER)
typedef char mb_m_check_MB_FEATURE_MASTER[(sizeof(MB_M_STR(MB_FEATURE_MASTER)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_RTU)
typedef char mb_m_check_MB_FEATURE_MASTER_RTU[(sizeof(MB_M_STR(MB_FEATURE_MASTER_RTU)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_TCP)
typedef char mb_m_check_MB_FEATURE_MASTER_TCP[(sizeof(MB_M_STR(MB_FEATURE_MASTER_TCP)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_GROUPS)
typedef char mb_m_check_MB_FEATURE_MASTER_GROUPS[(sizeof(MB_M_STR(MB_FEATURE_MASTER_GROUPS)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
typedef char mb_m_check_MB_FEATURE_MASTER_CUSTOM_FUNCTIONS[(sizeof(MB_M_STR(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_STATS)
typedef char mb_m_check_MB_FEATURE_MASTER_STATS[(sizeof(MB_M_STR(MB_FEATURE_MASTER_STATS)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_POLL)
typedef char mb_m_check_MB_FEATURE_MASTER_POLL[(sizeof(MB_M_STR(MB_FEATURE_MASTER_POLL)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_DISCOVERY)
typedef char mb_m_check_MB_FEATURE_MASTER_DISCOVERY[(sizeof(MB_M_STR(MB_FEATURE_MASTER_DISCOVERY)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC01)
typedef char mb_m_check_MB_MASTER_DISABLE_FC01[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC01)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC02)
typedef char mb_m_check_MB_MASTER_DISABLE_FC02[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC02)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC03)
typedef char mb_m_check_MB_MASTER_DISABLE_FC03[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC03)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC04)
typedef char mb_m_check_MB_MASTER_DISABLE_FC04[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC04)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC05)
typedef char mb_m_check_MB_MASTER_DISABLE_FC05[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC05)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC06)
typedef char mb_m_check_MB_MASTER_DISABLE_FC06[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC06)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC15)
typedef char mb_m_check_MB_MASTER_DISABLE_FC15[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC15)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_FC16)
typedef char mb_m_check_MB_MASTER_DISABLE_FC16[(sizeof(MB_M_STR(MB_MASTER_DISABLE_FC16)) == 1u) ? 1 : -1];
#endif
#if !defined(MB_FEATURE_MASTER) && (defined(MB_FEATURE_MASTER_RTU) || defined(MB_FEATURE_MASTER_TCP) || defined(MB_FEATURE_MASTER_GROUPS) || defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS) || defined(MB_FEATURE_MASTER_STATS) || defined(MB_FEATURE_MASTER_POLL) || defined(MB_FEATURE_MASTER_DISCOVERY))
#error "Master subfeatures require MB_FEATURE_MASTER"
#endif
#if defined(MB_FEATURE_MASTER) && !defined(MB_FEATURE_MASTER_RTU) && !defined(MB_FEATURE_MASTER_TCP)
#error "Master requires RTU or TCP"
#endif
#if defined(MB_FEATURE_MASTER_DISCOVERY) && !defined(MB_FEATURE_MASTER_POLL)
#error "Discovery requires master polling"
#endif
#if defined(MB_FEATURE_EXECUTOR)
typedef char mb_m_check_executor[(sizeof(MB_M_STR(MB_FEATURE_EXECUTOR))==1u)?1:-1];
#endif
#if defined(MB_FEATURE_EXECUTOR_FREERTOS)
typedef char mb_m_check_freertos[(sizeof(MB_M_STR(MB_FEATURE_EXECUTOR_FREERTOS))==1u)?1:-1];
#if !defined(MB_FEATURE_EXECUTOR)
#error "FreeRTOS adapter requires MB_FEATURE_EXECUTOR"
#endif
#endif
#if defined(MB_FEATURE_MASTER_FIELDS)
typedef char mb_m_check_MB_FEATURE_MASTER_FIELDS[(sizeof(MB_M_STR(MB_FEATURE_MASTER_FIELDS)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_ACCESS_BINDING)
typedef char mb_m_check_MB_FEATURE_MASTER_ACCESS_BINDING[(sizeof(MB_M_STR(MB_FEATURE_MASTER_ACCESS_BINDING)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
typedef char mb_m_check_MB_FEATURE_MASTER_PUBLISH_HOOK[(sizeof(MB_M_STR(MB_FEATURE_MASTER_PUBLISH_HOOK)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_STATIC_PLANS)
typedef char mb_m_check_MB_FEATURE_MASTER_STATIC_PLANS[(sizeof(MB_M_STR(MB_FEATURE_MASTER_STATIC_PLANS)) == 1u) ? 1 : -1];
#endif
#if defined(MB_MASTER_DISABLE_PLAN_BUILDER)
typedef char mb_m_check_MB_MASTER_DISABLE_PLAN_BUILDER[(sizeof(MB_M_STR(MB_MASTER_DISABLE_PLAN_BUILDER)) == 1u) ? 1 : -1];
#endif
#if defined(MB_FEATURE_MASTER_FIELDS) && !defined(MB_FEATURE_MASTER)
#error "Master fields require MB_FEATURE_MASTER"
#endif
#if (defined(MB_FEATURE_MASTER_ACCESS_BINDING) || defined(MB_FEATURE_MASTER_PUBLISH_HOOK)) && !defined(MB_FEATURE_MASTER_FIELDS) && !defined(MB_FEATURE_MASTER_GROUPS)
#error "Master access binding and publish hook require fields or groups"
#endif
#if (defined(MB_FEATURE_MASTER_STATIC_PLANS) || defined(MB_MASTER_DISABLE_PLAN_BUILDER)) && !defined(MB_FEATURE_MASTER_GROUPS)
#error "Master plan settings require groups"
#endif
#if defined(MB_MASTER_DISABLE_PLAN_BUILDER) && !defined(MB_FEATURE_MASTER_STATIC_PLANS)
#error "Disabled master plan builder requires static plans"
#endif
#include "mb_master_features.h"
#if defined(MB_FEATURE_MASTER) && !MB_M_STANDARD && !defined(MB_FEATURE_MASTER_CUSTOM_FUNCTIONS)
#error "Master requires at least one standard or custom function"
#endif
#if MB_M_FIELDS && !MB_M_STANDARD
#error "Master fields/groups require at least one standard function"
#endif
#if defined(MB_FEATURE_MASTER_FIELDS) && !defined(MB_FEATURE_MASTER_GROUPS) && !MB_M_READ
#error "Independent response fields require at least one read function"
#endif
#if defined(MB_FEATURE_MASTER_DISCOVERY) && !MB_M_READ
#error "Master discovery requires at least one standard read function"
#endif
#undef MB_M_STR
#undef MB_M_STR_I
#endif
