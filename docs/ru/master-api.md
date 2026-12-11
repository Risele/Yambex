# Справочник интерфейса Master

[English](../en/master-api.md)

Семейства перечислены по задаче приложения. Имена типов и функции можно найти поиском по странице. [Условия компиляции](master-configuration.md).

## Ядро одной операции

`MB_FEATURE_MASTER` открывает `MbMaster`, `MbMasterEndpoint`, `MbMasterRequest` и `MbMasterResult`. Поле `path` идентифицирует выбранный путь в приложении. Интервалы ядра задаются в микросекундах.

| Вызов | Условия и результат |
| --- | --- |
| `mbMasterInit` | Выделите экземпляр и непересекающиеся буферы на весь срок его использования. Ёмкость TX должна быть не менее 8 байт. Для RTU нужен RX как минимум на 5 байт и на весь ожидаемый ответ. Для TCP можно передать `NULL, 0` вместо отдельного RX. Проверьте код возврата. |
| `mbMasterStart`, `mbMasterStartPdu` | Начните операцию на свободном экземпляре. `quantity` задаётся в битах или регистрах. Данные записи имеют порядок байтов протокола. После принятия обычного запроса ядро хранит кадр в TX. |
| `mbMasterStartCustom` | Нужен `MB_FEATURE_MASTER_CUSTOM_FUNCTIONS`. Описание и контекст команды остаются действительными до освобождения результата и завершения восстановления. |
| `mbMasterGetTx`, `mbMasterOnTx` | Ненулевой указатель закрепляет TX. Сохраните номер операции. Передайте накопленное количество принятых байтов и раздельные признаки отправки и освобождения. |
| `mbMasterOnRtuRx`, `mbMasterOnTcpFrame` | Передайте номер операции, фактическое время и целый TCP-кадр либо часть RTU-кадра с признаками границ. Для TCP дополнительно проверьте поколение соединения. При удержании кадра дождитесь освобождения, проверяя `mbMasterRetainsTcpFrame`. |
| `mbMasterPoll`, `mbMasterCancel` | Обслуживайте сроки и инициируйте отмену в контексте владельца. Отмена сохраняет обязательство драйвера освободить TX. |
| `mbMasterTakeResult`, `mbMasterReleaseResult` | Успешный `TakeResult` выдаёт результат один раз. Прочитайте `pdu` и `pdu_size` до `ReleaseResult`. Проверьте `outcome`, `exception`, `uncertain_write` и `needs_recovery`. |
| `mbMasterOnTransportReady` | После восстановления транспорта передайте номер завершённой операции. Только затем используйте линию повторно, если результат требовал восстановления. |
| `mbMasterFunctionEnabled` | Проверяет доступность стандартного кода функции в выбранной сборке. |

`MB_MASTER_BUSY` при запуске означает занятый экземпляр, `MB_MASTER_ARGUMENT` — недопустимый аргумент, `MB_MASTER_CAPACITY` — недостаточную ёмкость, `MB_MASTER_UNSUPPORTED` — недоступную операцию. Для `MB_MASTER_RECONNECT` требуется новое соединение. Исход принятой операции читают отдельно. [Цикл операции](../MASTER_GUIDE_RU.md) · [Исключения и результаты](../error_codes.md).

[Объявления в yambex_master.h](../../src/yambex_master.h)

```c
int mbMasterInit(MbMaster *, uint8_t *tx, uint16_t tx_capacity, uint8_t *rx, uint16_t rx_capacity);
int mbMasterStart(MbMaster *, const MbMasterEndpoint *, const MbMasterRequest *, uint32_t now_us);
int mbMasterStartPdu(MbMaster *, const MbMasterEndpoint *, const uint8_t *, uint16_t, uint32_t now_us);
int mbMasterStartCustom(MbMaster *, const MbMasterEndpoint *, const MbMasterCustomFunction *, const uint8_t *pdu, uint16_t size, uint32_t now_us);
const uint8_t *mbMasterGetTx(MbMaster *, uint16_t *size, MbMasterToken *token);
void mbMasterOnTx(MbMaster *, MbMasterToken, uint16_t cumulative_accepted, unsigned flags, int error, uint32_t event_us);
int mbMasterOnRtuRx(MbMaster *, MbMasterToken, const uint8_t *, uint16_t, unsigned flags, uint32_t event_us);
int mbMasterOnTcpFrame(MbMaster *, MbMasterToken, uint32_t generation, const uint8_t *, uint16_t, uint32_t event_us);
bool mbMasterRetainsTcpFrame(const MbMaster *);
void mbMasterPoll(MbMaster *, uint32_t now_us);
void mbMasterCancel(MbMaster *, uint32_t now_us);
void mbMasterOnTransportReady(MbMaster *, MbMasterToken);
bool mbMasterTakeResult(MbMaster *, MbMasterResult *);
int mbMasterReleaseResult(MbMaster *);
bool mbMasterFunctionEnabled(uint8_t function);
```

## Поля ответа

Для чтения включите `MB_FEATURE_MASTER_FIELDS` или группы. `mbMasterFieldsCheck` проверяет описание и возвращает требуемый размер рабочей области через `required`. Обнулите `MbMasterFieldRun` перед первым использованием. После принятия запроса вызовите `mbMasterFieldsBegin`. Удерживайте таблицу и рабочую область до завершения публикации. При `MB_FIELDS_WAITING` повторите `mbMasterFieldsPoll`. `mbMasterFieldsCancel` отменяет публикацию. Цикл транспорта завершает владелец. [Сроки и защита данных](../MASTER_FIELDS_RU.md).

[Объявления в yambex_master_fields.h](../../src/yambex_master_fields.h)

```c
int mbMasterFieldsCheck(const MbMasterField *,uint16_t count,uint8_t function, uint16_t address,uint16_t quantity,MbMasterDevice *,size_t *required);
int mbMasterFieldsBegin(MbMasterFieldRun *,MbMaster *,MbMasterDevice *, const MbMasterField *,uint16_t count,void *workspace,size_t capacity,uint32_t expected_version);
MbMasterFieldsStatus mbMasterFieldsPoll(MbMasterFieldRun *);
void mbMasterFieldsCancel(MbMasterFieldRun *);
```

## Группы и планы

Нужен `MB_FEATURE_MASTER_GROUPS`. `mbMasterProfileGroup` возвращает адрес описателя либо `NULL` при ошибке индекса. Для `mbMasterGroupPrepare` предоставьте массив частей. Ёмкости по числу полей достаточно. План и части сохраняются до завершения всех пользователей. Перед первым `Begin` обнулите `MbMasterGroupRun`. У каждого одновременного выполнения своя рабочая область. `mbMasterGroupBeginStatic` выбирает хранение постоянного плана при `MB_FEATURE_MASTER_STATIC_PLANS`. После `mbMasterGroupStartNext` обслуживайте `mbMasterGroupPoll`. При `MB_GROUP_MORE` запланируйте следующую часть. Отмену передайте в `mbMasterGroupCancel`. [Публикация результатов и ошибки](master-groups.md).

[Объявления в yambex_master_groups.h](../../src/yambex_master_groups.h)

```c
const MbMasterGroup *mbMasterProfileGroup(const MbMasterProfile *,uint16_t index);
int mbMasterGroupPrepare(MbMasterGroupPlan *,const MbMasterGroup *,MbMasterGroupPart *,uint16_t capacity);
int mbMasterGroupBegin(MbMasterGroupRun *,const MbMasterGroupPlan *,MbMasterDevice *, const MbMasterEndpoint *,void *workspace,size_t capacity, uint32_t expected_version,uint32_t now_us,uint32_t timeout_us);
int mbMasterGroupBeginStatic(MbMasterGroupRun *,const MbMasterGroupPlan *,MbMasterDevice *, const MbMasterEndpoint *,void *workspace,size_t capacity, uint32_t expected_version,uint32_t now_us,uint32_t timeout_us);
MbMasterGroupStatus mbMasterGroupStartNext(MbMasterGroupRun *,uint32_t now_us);
MbMasterGroupStatus mbMasterGroupPoll(MbMasterGroupRun *,uint32_t now_us);
void mbMasterGroupCancel(MbMasterGroupRun *,uint32_t now_us);
```

## Очередь

Для работы исполнителя включите `MB_FEATURE_EXECUTOR`. Передайте очередь с функциями приложения в `mbExecutorInit`. `mbExecutorSubmit` возвращает признак принятия задания. Сохраняйте его контекст до завершения. `mbExecutorEvent` получает идентификатор задания. Владелец вызывает `mbExecutorPoll`, управляет отменой активного задания и освобождением очереди. [Договор владельца очереди](master-executor.md).

[Объявления в yambex_executor.h](../../src/yambex_executor.h)

```c
int mbExecutorInit(MbExecutor *,MbExecutorQueue);
bool mbExecutorSubmit(const MbExecutorQueue *,const MbExecutorJob *);
void mbExecutorPoll(MbExecutor *,uint32_t now_us);
void mbExecutorEvent(MbExecutor *,uint64_t job_id,const void *);
void mbExecutorCancelActive(MbExecutor *,uint32_t now_us);
void mbExecutorDrain(MbExecutor *,uint32_t now_us);
```

## Статическая очередь FreeRTOS

При `MB_FEATURE_EXECUTOR_FREERTOS` передайте структуру управления, память очереди, её ёмкость в байтах и глубину. Храните их всё время работы. Операции выполняются из задачи с нулевым ожиданием. Для обслуживания части группы используйте `mbMasterGroupProtocol` из [адаптера Master](../../src/yambex_master_executor.h).

[Объявления в yambex_executor_freertos.h](../../src/yambex_executor_freertos.h)

```c
int mbExecutorFreeRtosQueue(MbExecutorQueue *out,StaticQueue_t *control, uint8_t *storage,size_t storage_size,UBaseType_t depth);
```

## Периодический опрос

При `MB_FEATURE_MASTER_POLL` сохраните массив задач на весь срок службы планировщика. `mbMasterPollerStep` возвращает число принятых заданий. Сообщите об окончании каждого принятого задания, в том числе отменённого. Время задаётся в миллисекундах. [Расчёт следующего периода и повторный запрос](master-poll.md).

[Объявления в yambex_master_poll.h](../../src/yambex_master_poll.h)

```c
int mbMasterPollerInit(MbMasterPoller *,MbPollTask *,uint16_t,MbPollOffer,void *);
uint16_t mbMasterPollerStep(MbMasterPoller *,uint64_t now_ms,uint16_t max_offers);
void mbMasterPollerComplete(MbPollTask *,bool success,uint64_t now_ms);
int mbMasterPollerRequest(MbPollTask *,uint64_t now_ms);
```

## Поиск устройств

При `MB_FEATURE_MASTER_DISCOVERY` передайте массив профилей и внешний массив состояний по числу профилей. Функция приёма результата использует ответ, пока он доступен. При остановке дождитесь результата уже принятой пробы. [Условия проб и значения статусов](master-discovery.md).

[Объявления в yambex_master_discovery.h](../../src/yambex_master_discovery.h)

```c
int mbMasterDiscoveryInit(MbMasterDiscovery *,const MbDiscoveryProfile *,uint16_t, MbDiscoveryCandidate *,const uint8_t *known,uint16_t known_count,uint8_t first,uint8_t last, uint64_t deadline_ms,uint32_t probe_cost_ms,uint32_t minimum_gap_ms, bool (*offer)(void *,uint8_t,const MbMasterRequest *),void (*found)(void *,const MbDiscoveryResult *),void *);
void mbMasterDiscoveryStep(MbMasterDiscovery *,uint64_t now_ms);
void mbMasterDiscoveryResult(MbMasterDiscovery *,const MbMasterResult *,uint64_t now_ms);
void mbMasterDiscoveryPause(MbMasterDiscovery *,bool pause);
void mbMasterDiscoveryStop(MbMasterDiscovery *);
```
