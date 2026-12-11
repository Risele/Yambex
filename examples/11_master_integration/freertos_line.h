#ifndef YAMBEX_EXAMPLE_FREERTOS_LINE_H
#define YAMBEX_EXAMPLE_FREERTOS_LINE_H
#include "async_line.h"
#include "yambex_executor_freertos.h"
#if defined(MB_FEATURE_EXECUTOR_FREERTOS) && defined(MB_FEATURE_MASTER_GROUPS)
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    StaticQueue_t control;
    uint8_t storage[8*sizeof(MbExecutorJob)];
    ExampleLine owner;
} ExampleFreeRtosLine;
int exampleFreeRtosLineInit(ExampleFreeRtosLine *,ExampleGroup *,uint16_t count);
/* Small second protocol only demonstrates shared-line lifetime. Not DiBUS. */
typedef struct {
    void *port;
    bool (*send)(void *,uint8_t);
    bool (*released)(void *);
    void (*abort)(void *);
    uint32_t started_us;
    bool answer,cancelled,failed;
} ExampleProbe;
extern const MbExecutorProtocol exampleProbeProtocol;
#ifdef __cplusplus
}
#endif
#endif
#endif
