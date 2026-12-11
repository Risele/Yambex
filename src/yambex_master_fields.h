#ifndef YAMBEX_MASTER_FIELDS_H
#define YAMBEX_MASTER_FIELDS_H
#include "yambex_master.h"
#include "yambex/mb_master_table_port.h"
#if MB_M_FIELDS
#include "yambex_data_types.h"
#include "yambex/mb_field_checks.h"
#include "yambex/mb_table_repeat.h"
#include "yambex/mb_master_types.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { MB_FIELD_OFFSET=1, MB_FIELD_SKIP=2, MB_FIELD_BREAK=4, MB_FIELD_BYTES=8,
       MB_FIELD_SOURCE=16, MB_FIELD_HANDLER=32 };
typedef struct MbMasterField MbMasterField;
/* Field pointers passed to callbacks are valid only during that call. */
typedef int (*MbMasterValueGet)(void *,const MbMasterField *,MbValue *);
typedef int (*MbMasterValueCheck)(void *,const MbMasterField *,const MbValue *);
typedef void (*MbMasterValueApply)(void *,const MbMasterField *,const MbValue *);
struct MbMasterField {
    uint16_t address, words;
    MbDataType type;
    const void *data;
    size_t offset, capacity;
    unsigned flags;
    MbMasterValueGet get;
    MbMasterValueCheck check;
    MbMasterValueApply apply;
};
typedef struct MbMasterProfile MbMasterProfile;
typedef struct {
    const MbMasterProfile *profile;
    void *data;
    size_t data_size;
    void *ctx;
    bool (*try_lock)(void *);
    void (*unlock)(void *);
    const uint32_t *version; /* Read under the same data lock. NULL disables checking. */
} MbMasterDevice;
#if defined(MB_FEATURE_MASTER_ACCESS_BINDING)
typedef struct {
    bool (*try_lock)(void *);
    void (*unlock)(void *);
    void *ctx;
    const uint32_t *version; /* Protected by this binding, NOT device's lock. */
} MbMasterAccessBinding;
#endif
typedef struct {
    const MbMasterField *fields;
    uint16_t first, count, applied;
    uint8_t function;
    const void *path;
    MbMasterToken token;
    uint32_t generation, version, completed_us;
} MbMasterPublication;
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
typedef void (*MbMasterPublishHook)(void *,const MbMasterPublication *);
#endif
typedef enum { MB_FIELDS_WAITING, MB_FIELDS_DONE, MB_FIELDS_INVALID,
    MB_FIELDS_DECODE_ERROR, MB_FIELDS_STALE, MB_FIELDS_CANCELLED,
    MB_FIELDS_REMOTE_ERROR } MbMasterFieldsStatus;
/* Zero-initialize. Configure optional access/hook and notification before Begin.
 * Begin attaches to an accepted standard read, before another owner takes its
 * result. Poll consumes/releases that result, then may defer publication.
 * Owner drives transport and core timeouts; this layer never sends requests.
 */
typedef struct {
    MbMaster *master;
    MbMasterDevice *device;
    uint8_t *workspace;
    MbMasterPublication publication;
    uint16_t address, quantity;
    MbMasterFieldsStatus status;
    MbMasterOutcome outcome;
    uint8_t exception;
    bool active, staged, notifying;
#if defined(MB_FEATURE_MASTER_ACCESS_BINDING)
    const MbMasterAccessBinding *access;
#endif
#if defined(MB_FEATURE_MASTER_PUBLISH_HOOK)
    MbMasterPublishHook publish_hook;
    void *publish_ctx;
#endif
    void (*published)(void *,const MbMasterPublication *);
    void *notify_ctx;
} MbMasterFieldRun;
#if MB_M_READ
/* Validate before starting/transmitting the request. No data are accessed. */
int mbMasterFieldsCheck(const MbMasterField *,uint16_t count,uint8_t function,
    uint16_t address,uint16_t quantity,MbMasterDevice *,size_t *required);
int mbMasterFieldsBegin(MbMasterFieldRun *,MbMaster *,MbMasterDevice *,
    const MbMasterField *,uint16_t count,void *workspace,size_t capacity,uint32_t expected_version);
MbMasterFieldsStatus mbMasterFieldsPoll(MbMasterFieldRun *);
/* Cancels publication only. Owner still cancels/drains/releases the core. */
void mbMasterFieldsCancel(MbMasterFieldRun *);
#endif
#define MB_M_FIELD_SIZE(type, pointer) (sizeof(*(pointer)) + MB_M_TYPE_CHECK(type) + MB_FIELD_TYPE_CHECK(type, *(pointer)) + MB_FIELD_CHECK(sizeof(*(pointer)) == sizeof(MB_FIELD_NATIVE_TYPE(type))))
#define MREG_F(address, type, pointer, flags_) {(address), MB_FIELD_TYPE_WORDS(type), (type), (pointer), 0, MB_M_FIELD_SIZE(type,pointer) + MB_FIELD_WRITABLE(pointer), (flags_), NULL, NULL, NULL}
#define MREG(address,type,pointer) MREG_F(address,type,pointer,0)
#define MREG_SOURCE(address, type, pointer) {(address), MB_FIELD_TYPE_WORDS(type), (type), (pointer), 0, MB_M_FIELD_SIZE(type,pointer), MB_FIELD_SOURCE, NULL, NULL, NULL}
#define MREG_MEMBER(address, type, structure, member) {(address), MB_FIELD_TYPE_WORDS(type), (type), NULL, offsetof(structure,member), MB_M_FIELD_SIZE(type,&((structure *)0)->member) + MB_FIELD_WRITABLE(&((structure *)0)->member), MB_FIELD_OFFSET, NULL, NULL, NULL}
#define MREG_MEMBER_SOURCE(address, type, structure, member) {(address), MB_FIELD_TYPE_WORDS(type), (type), NULL, offsetof(structure,member), MB_M_FIELD_SIZE(type,&((structure *)0)->member), MB_FIELD_OFFSET|MB_FIELD_SOURCE, NULL, NULL, NULL}
#define MREG_HANDLER(address, type, getter, validator, setter) {(address), MB_FIELD_TYPE_WORDS(type), (type), NULL, 0, sizeof(MB_FIELD_NATIVE_TYPE(type)) + MB_M_TYPE_CHECK(type), MB_FIELD_HANDLER, (getter), (validator), (setter)}
#define MREG_BYTES(address, words, pointer, capacity) {(address),(words),MB_TYPE_STRING,(pointer),0,(capacity) + MB_FIELD_CHECK(sizeof(*(pointer))==1u) + MB_FIELD_WRITABLE(pointer),MB_FIELD_BYTES,NULL,NULL,NULL}
#define MREG_BYTES_SOURCE(address, words, pointer, capacity) {(address),(words),MB_TYPE_STRING,(pointer),0,(capacity) + MB_FIELD_CHECK(sizeof(*(pointer))==1u),MB_FIELD_BYTES|MB_FIELD_SOURCE,NULL,NULL,NULL}
#define MREG_SKIP(address, words) {(address),(words),MB_TYPE_UINT16,NULL,0,0,MB_FIELD_SKIP,NULL,NULL,NULL}
#define MB_M_BIT_SIZE(pointer) (sizeof(*(pointer)) + MB_FIELD_CHECK(sizeof(*(pointer))==1u) + MB_FIELD_BOOL_TYPE_CHECK(*(pointer)))
#define MBIT(address, pointer) {(address),1,MB_TYPE_UINT8,(pointer),0,MB_M_BIT_SIZE(pointer) + MB_FIELD_WRITABLE(pointer),0,NULL,NULL,NULL}
#define MBIT_SOURCE(address, pointer) {(address),1,MB_TYPE_UINT8,(pointer),0,MB_M_BIT_SIZE(pointer),MB_FIELD_SOURCE,NULL,NULL,NULL}
#define MBIT_MEMBER(address, structure, member) {(address),1,MB_TYPE_UINT8,NULL,offsetof(structure,member),MB_M_BIT_SIZE(&((structure *)0)->member) + MB_FIELD_WRITABLE(&((structure *)0)->member),MB_FIELD_OFFSET,NULL,NULL,NULL}
#define MBIT_MEMBER_SOURCE(address, structure, member) {(address),1,MB_TYPE_UINT8,NULL,offsetof(structure,member),MB_M_BIT_SIZE(&((structure *)0)->member),MB_FIELD_OFFSET|MB_FIELD_SOURCE,NULL,NULL,NULL}
#define MB_M_ARRAY_ROW(index, address, type, array, member, first) \
    MREG((address)+(index)*MB_FIELD_TYPE_WORDS(type) + MB_FIELD_CHECK((uintmax_t)(address)+((index)+1u)*MB_FIELD_TYPE_WORDS(type)<=65536u) + MB_FIELD_CHECK((first)+(index)<MB_FIELD_ARRAY_COUNT(array)),type,&(array)[(first)+(index)].member)
#define MREG_FIELD_A(address,type,array,member,count) MB_PP_REPEAT(count,MB_M_ARRAY_ROW,address,type,array,member,0)
#define MREG_FIELD_A_FROM(address,type,array,member,first,count) MB_PP_REPEAT(count,MB_M_ARRAY_ROW,address,type,array,member,first)
#define MB_M_BIT_ROW(index,address,array,member,first) MBIT((address)+(index) + MB_FIELD_CHECK((uintmax_t)(address)+(index)<65536u) + MB_FIELD_CHECK((first)+(index)<MB_FIELD_ARRAY_COUNT(array)), &(array)[(first)+(index)].member)
#define MBIT_FIELD_A(address,array,member,count) MB_PP_REPEAT(count,MB_M_BIT_ROW,address,array,member,0)
#define MBIT_FIELD_A_FROM(address,array,member,first,count) MB_PP_REPEAT(count,MB_M_BIT_ROW,address,array,member,first)

#ifdef __cplusplus
}
#endif
#endif
#endif
