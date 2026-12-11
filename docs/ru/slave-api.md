# Справочник интерфейса Slave

[English](../en/slave-api.md)

Объявления приведены по [yambex.h](../../src/yambex.h). Выберите семейство функций или найдите имя поиском по странице. Состав структур зависит от [конфигурации](06-configuration.md).

## Инициализация и адрес

Передайте в `mbInit` свободный экземпляр, локальный адрес 1…247, выходной массив не менее 12 байт и функцию отправки. Для полного кадра подберите ёмкость по разрешённым запросам. Массив и контексты должны оставаться доступными. При ошибке инициализации обработку не начинайте. `mbSetAddress` возвращает −1 при недопустимом или занятом адресе. Для дополнительных адресов включите `MB_FEATURE_MULTI_ADDRESS`. Смена транспорта применяется при начале следующего кадра. Для TCP включите `MB_ENABLE_TCP`.

```c
int8_t mbInit(MbBase* mb,
              uint8_t slave_address,
              uint8_t* output_buffer,
              uint16_t output_size,
              MbSendFn send_func,
              void* send_ctx,
              void* user_ctx);
uint8_t mbIsValidAddress(uint8_t address);
int8_t mbSetAddress(MbBase* mb, uint8_t new_address);
int8_t mbSetAddressListItem(MbBase* mb, uint8_t list_index, uint8_t new_address);
int8_t mbSetProtocolMode(MbBase* mb, uint8_t mode);
int8_t mbGetProtocolMode(const MbBase* mb);
```

## Карта

В `MbTableRefs` укажите ссылки на таблицы и количество строк. При успехе построителя используйте заполненный `MbTableMap`. Карта, строки, поля и функции должны сохраняться после подключения. `mbBindMap` подключает подготовленную карту. В профиле `MB_STATIC_MAP_ONLY` построитель исключён. [Формы строк и макросы таблиц](../registers/REGISTER_CAPABILITIES_RU.md) · [Постоянная карта](technical/static-map-profile.md).

```c
int8_t mbBuildMap(MbTableMap* out_map, const MbTableRefs* refs);
void mbBindMap(MbBase* mb, const MbTableMap* map);
int8_t mbBuildAndBindMap(MbBase* mb,
                         MbTableMap* out_map,
                         const MbTableRefs* refs);
```

## Допуск к запросу

Функции подключения вызывают для свободного экземпляра. Для `MbWriteGuard` нужны `MB_FEATURE_WRITE_GUARD` и пара функций захвата и освобождения. Структура и контекст существуют всё время привязки. Для внешней занятости включите `MB_FEATURE_EXTERNAL_BUSY`, для состояния порта — `MB_FEATURE_SERVICE_STATE`. `MB_FEATURE_REQUEST_HOOKS` разрешает функции до и после запроса и описание диапазона. У `mbDescribeRequestAccess` проверьте статус, прежде чем использовать выходную структуру. [Выбор мьютекса](technical/request-access.md).

```c
int8_t mbSetWriteGuard(MbBase* mb, const MbWriteGuard* guard);
int8_t mbBindBusyFlag(MbBase* mb, const bool* flag, MbBusyScope scope);
int8_t mbBindBusyReader(MbBase* mb, MbBusyReader reader, const void* ctx, MbBusyScope scope);
int8_t mbSetPreRequestHook(MbBase* mb, MbPreRequestHook hook, void* ctx);
int8_t mbSetPostRequestHook(MbBase* mb, MbPostRequestHook hook, void* ctx);
MbRequestAccessStatus mbDescribeRequestAccess(MbBase* mb,
    const MbValidationResult* request, MbRequestAccess* access);
int8_t mbSetServiceState(MbBase* mb, MbServiceState state);
MbServiceState mbGetServiceState(const MbBase* mb);
```

## Доступ и таймеры

Уровни чтения и записи задаются раздельно. При включённых `MB_FEATURE_ACCESS_CONTROL` и `MB_FEATURE_ACCESS_TIMEOUT` приложение задаёт период одного тика и вызывает `mbAccessTimeoutTick`. Значения времени задаются в этих тиках. [Действие уровней и условия сброса](05-access-and-validation.md).

```c
void mbSetReadAccessLevel(MbBase* mb, MbAccessLevel level);
MbAccessLevel mbGetReadAccessLevel(MbBase* mb);
void mbSetWriteAccessLevel(MbBase* mb, MbAccessLevel level);
MbAccessLevel mbGetWriteAccessLevel(MbBase* mb);
void mbSetReadAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks);
void mbSetWriteAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks);
uint16_t mbGetReadAccessTimeoutRemaining(MbBase* mb);
uint16_t mbGetWriteAccessTimeoutRemaining(MbBase* mb);
void mbAccessTimeoutTick(MbBase* mb);
```

## Кадр и результат

Передайте полный кадр и действительную длину в байтах. Сохраняйте доступ к массиву до возврата. `MbProcessResult` содержит `validation_status`, `exception_code`, `application_success`, `send_attempted`, `send_status`, `outcome` и длину ответа. Функции проверки читают входное состояние экземпляра. `mbValidateTcpFrame` доступна при `MB_ENABLE_TCP`. Для кольцевого буфера включите `MB_FEATURE_FRAME_READER`. Функция чтения должна скопировать весь запрошенный диапазон. При её отказе ответ не отправляется.

```c
MbProcessResult mbProcessFrame(MbBase* mb, uint8_t* ucInData, uint16_t usLength);
MbProcessResult mbProcessFrameFromReader(MbBase* mb,
                                         uint16_t frame_len,
                                         MbFrameReadFn read,
                                         void* ctx);
MbValidationResult mbValidateRequest(MbBase* mb);
MbValidationResult mbValidateRtuFrame(MbBase* mb);
MbValidationResult mbValidateTcpFrame(MbBase* mb);
```

## Поток RTU и контрольная сумма

Обнулите состояние нового кадра вызовом инициализации. Обновляйте его каждым байтом ровно один раз. Прочитайте статус после определения конца кадра. Для готового массива `mbCalculateCrc` возвращает контрольную сумму. В кадре сначала передаётся её младший байт. [Приём RTU](09-rtu-stream-check.md).

```c
void mbRtuStreamCheckInit(MbRtuStreamCheck* check);
void mbRtuStreamCheckUpdate(MbRtuStreamCheck* check, uint8_t byte);
MbRtuStreamResult mbRtuStreamCheckResult(const MbBase* mb,
                                         const MbRtuStreamCheck* check);
uint16_t mbCrcInit(void);
uint16_t mbCrcUpdate(uint16_t crc, uint8_t byte);
uint8_t mbRtuCrcIsComplete(uint16_t crc);
uint16_t mbCalculateCrc(const uint8_t* data, uint16_t length);
```

## Данные внутри запроса и ответа

Функции используют активные буферы экземпляра. Проверьте форму команды и допустимость индекса до обращения. Для функций с `Bytes` начальная позиция и количество задаются в байтах упакованных битов. Они возвращают 0 при успехе и −1 при ошибке аргументов или выходе за границу. Индекс одиночного регистра или бита относится к данным текущего запроса.

```c
void mbWriteCoilBitToResponse(MbBase* mb, uint16_t index, uint8_t value);
void mbWriteCoilsToResponse(MbBase* mb, uint16_t start, const uint8_t* data, uint16_t length);
int8_t mbWriteCoilBytesToResponse(MbBase* mb, uint16_t start_byte,
                                   const uint8_t* data, uint16_t byte_count);
void mbWriteRegisterToResponse(MbBase* mb, uint16_t index, uint16_t value);
void mbWriteRegistersToResponse(MbBase* mb, uint16_t start, const uint16_t* data, uint16_t length);
uint8_t mbReadCoilFromRequest(MbBase* mb, uint16_t index);
int8_t mbReadCoilBytesFromRequest(MbBase* mb, uint16_t start_byte,
                                   uint8_t* data, uint16_t byte_count);
uint16_t mbReadRegisterFromRequest(MbBase* mb, uint16_t index);
```

## Статистика

Передайте изменяемый `MbStats` для копии счётчиков. Включите `MB_FEATURE_STATS` для сбора статистики. Согласуйте чтение и сброс с владельцем экземпляра.

```c
void mbGetStatistics(MbBase* mb, MbStats* stats);
void mbResetStatistics(MbBase* mb);
```

## Привязка таблиц и правила

Создайте `MbTableRefs` через `mbTableRefsInit`. Для данных используйте `mbTableRefsSetHoldingRegs`, `mbTableRefsSetInputRegs`, `mbTableRefsSetCoils` или `mbTableRefsSetDiscreteInputs`. Для каждой таблицы передайте указатель и фактическое число строк. Макрос `MB_TABLE_ARRAY` раскрывается в эту пару аргументов. Для необязательной таблицы без строк передайте `NULL, 0`. Точный тип строки зависит от области и назначения правила. Макросы `MB_DEFINE_MAP`, `MB_DECLARE_MAP` и `MB_BIND_MAP` позволяют подготовить и подключить единое описание карты.

[Функции подключения таблиц](technical/table-ref-macros.md) · [Строки по областям](../registers/REGISTER_CAPABILITIES_RU.md) · [Поля и правила через X-macro](technical/x-macro.md)

## Прикладные команды

При `MB_FEATURE_CUSTOM_FUNCTIONS` передайте в `mbBindCustomFunctions` неизменяемую таблицу `MbCustomFunctionItem` в порядке кодов функций. Передача `NULL, 0` снимает привязку. Ошибка проверки оставляет действующей ранее подключённую таблицу.

В обработчике `MbCustomFunctionContext` действует для текущего запроса. Узнайте код, длину и признак широковещательного запроса. Смещение чтения отсчитывается от первого байта данных после кода функции. Прочитайте и проверьте все нужные байты перед `mbCustomResponseBegin`. После начала ответа доступ к исходным байтам закрыт. Проверяйте результат каждой функции чтения и записи, прежде чем продолжать. [Порядок обработки и пример](11-custom-function-codes.md).

```c
int8_t mbBindCustomFunctions(MbBase* mb,
                             const MbCustomFunctionItem* items,
                             uint16_t count);
uint8_t mbCustomFunctionCode(const MbCustomFunctionContext* request);
uint8_t mbCustomIsBroadcast(const MbCustomFunctionContext* request);
uint16_t mbCustomRequestLength(const MbCustomFunctionContext* request);
int8_t mbCustomRequestReadSpan(MbCustomFunctionContext* request,
                               uint16_t offset,
                               uint8_t* dst,
                               uint16_t length);
int8_t mbCustomRequestReadU8(MbCustomFunctionContext* request,
                             uint16_t offset,
                             uint8_t* value);
int8_t mbCustomRequestReadU16(MbCustomFunctionContext* request,
                              uint16_t offset,
                              uint16_t* value);
int8_t mbCustomResponseBegin(MbCustomFunctionContext* request);
int8_t mbCustomResponseWriteSpan(MbCustomFunctionContext* request,
                                 const uint8_t* src,
                                 uint16_t length);
int8_t mbCustomResponseWriteU8(MbCustomFunctionContext* request,
                               uint8_t value);
int8_t mbCustomResponseWriteU16(MbCustomFunctionContext* request,
                                uint16_t value);
```
