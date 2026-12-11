# Обработчики завершения записи

[English](../en/08-post-write-handlers.md)

Кратко: функция записи проверяет и меняет отдельное значение. Обработчик
завершения выполняет действие по итогам записи диапазона: устанавливает флаг,
обновляет производные данные или помогает компенсировать действия приложения.
Он получает `bool success` и не меняет уже сформированный ответ Modbus.

## Включение и таблица функций

В общей конфигурации включите `MB_FEATURE_POST_WRITE_HOOKS`.
`MB_POST_HANDLERS_MAX` задаёт число позиций таблицы от `1` до `64`, по умолчанию
`8`. Маска автоматически использует подходящий тип `uint8_t`, `uint16_t`,
`uint32_t` или `uint64_t`.

Объявите функции и таблицу. В этом фрагменте `AppState` и `g_app` принадлежат
приложению; ниже есть самостоятельное описание состояния для одного флага.

```c
static void save_settings(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    if (success) {
        app->save_settings_request = 1u;
    }
}

static void refresh_outputs(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    if (success) {
        app->refresh_outputs_request = 1u;
    }
}

static void notify_application(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    app->modbus_write_seen = 1u;
    app->last_modbus_write_ok = success;
}

#define POST_SAVE_SETTINGS MB_POST_MASK(0u)
#define POST_REFRESH_OUTPUTS MB_POST_MASK(1u)
#define POST_NOTIFY_APP MB_POST_MASK(2u)

static MB_TABLE_PRE MbPostWriteHandlerItem g_post_handlers[] MB_TABLE_POST = {
    MB_POST_HANDLER(save_settings, &g_app),
    MB_POST_HANDLER(refresh_outputs, &g_app),
    MB_POST_HANDLER(notify_application, &g_app),
};
```

`MB_POST_MASK(index)` выбирает позицию таблицы, а не адрес Modbus.
Одна функция может быть связана с несколькими диапазонами.

Повторяющиеся диапазоны удобно задать через `MB_RULE_REPEAT`, а функции
с разными контекстами — через `MB_TABLE_REPEAT`. Примеры:
[повторение строк правил](05-access-and-validation.md#повторение-строк-правил).
Эти макросы не меняют число доступных позиций `MB_POST_HANDLERS_MAX` и порядок
выполнения. Один обработчик, указанный несколькими правилами, вызывается один раз.

## Правила диапазонов

Для Holding Registers:

```c
static MB_TABLE_PRE MbRegPostWriteRule g_holding_post[] MB_TABLE_POST = {
    MB_REG_POST_WRITE(100u, 2u, POST_SAVE_SETTINGS | POST_NOTIFY_APP),
    MB_REG_POST_WRITE(120u, 4u, POST_REFRESH_OUTPUTS | POST_NOTIFY_APP),
};
```

Для Coils:

```c
static MB_TABLE_PRE MbCoilPostWriteRule g_coil_post[] MB_TABLE_POST = {
    MB_COIL_POST_WRITE(20u, 8u, POST_REFRESH_OUTPUTS | POST_NOTIFY_APP),
};
```

Правило хранит маску. В одну маску можно объединить несколько
`MB_POST_MASK(...)` через `|`. Диапазоны правил одной области должны быть
отсортированы, не пересекаться и полностью покрываться таблицей данных.

Подключение:

```c
MbTableRefs refs = mbTableRefsInit();

mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
mbTableRefsSetPostWriteHandlers(&refs, g_post_handlers);
mbTableRefsSetHoldingRegPostWrites(&refs, g_holding_post);

if (mbBuildAndBindMap(&g_mb, &g_map, &refs) != 0) {
    app_report_modbus_map_error();
}
```


```c
mbTableRefsSetCoilPostWrites(&refs, g_coil_post);
```

Эти вспомогательные макросы принимают настоящие массивы.
Для указателя используйте соответствующую функцию с суффиксом `Count`
и точным числом строк. Категории данных подключаются через функции с явными
парами указатель/число строк. Подробности:
[подключение таблиц](technical/table-ref-macros.md).

## Когда выполняется обработчик

Ядро очищает накопленную маску в начале обработки. В ходе применения записи
добавляет обработчики затронутых диапазонов. После формирования ответа и
попытки отправки вызывает каждый накопленный обработчик один раз по возрастанию
индекса. Для широковещательной записи отправки нет.

| Ситуация | Результат |
| --- | --- |
| Запись дошла до исполнения и завершилась успешно | Накопленные обработчики получают `true`. |
| Функция записи отказала на этапе исполнения | Накопленные обработчики получают `false`. |
| `PREVALIDATE` отказал при предварительной проверке | Применение не началось; обработчики записи не вызываются. |
| Ошибка кадра, адреса, команды или структурной проверки до исполнения | Обработчики не вызываются. |
| Участок пропущен разрешающей политикой | Этот участок не добавляет обработчик. |
| Один обработчик указан несколькими затронутыми правилами | Один вызов. |
| Транспорт отказал после успешной записи | Обработчики всё равно выполняются с результатом записи `true`. |

`success` не подтверждает доставку ответа. Ошибка отправки не отменяет данные.
При `BUFFERED` обработчик с `false` может компенсировать побочные эффекты
функций приложения, но ядро не знает, какие действия обратимы.
Проверочный этап `PREVALIDATE` обязан обходиться без побочных эффектов: на
последующую компенсацию при отказе проверки рассчитывать нельзя.

## Отложенное сохранение

Приложение может подтвердить запись в своё рабочее состояние, установить флаг,
а физическую запись во Flash выполнить позже. Минимальное состояние и правило:

```c
typedef struct {
    uint16_t temperature_limit;
    uint8_t save_settings_request;
} AppState;

static AppState g_app;

static void request_settings_save(bool success, void* ctx)
{
    AppState* app = (AppState*)ctx;
    if (app && success) {
        app->save_settings_request = 1u;
    }
}

#define POST_SAVE_SETTINGS MB_POST_MASK(0u)

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(100, 1, MB_TYPE_UINT16, &g_app.temperature_limit),
};

static MB_TABLE_PRE MbPostWriteHandlerItem g_post_handlers[] MB_TABLE_POST = {
    MB_POST_HANDLER(request_settings_save, &g_app),
};

static MB_TABLE_PRE MbRegPostWriteRule g_holding_post[] MB_TABLE_POST = {
    MB_REG_POST_WRITE(100, 1, POST_SAVE_SETTINGS),
};
```

Основной цикл проверяет `save_settings_request` и сохраняет настройки.
Программист согласует флаг, копию сохраняемых данных и новые изменения во время
сохранения. Один обычный флаг не гарантирует согласованность при конкурентном
доступе. Выбор схемы сохранения относится к изделию.

Если настроен `MbWriteGuard`, допуск удерживается во время обработчиков и
освобождается после завершения запроса. Отложенная операция после возврата
не защищается автоматически. Если она должна запрещать новые записи,
приложение учитывает её состояние в общем механизме допуска.

## Отличие от функции завершения запроса

`MbPostRequestHook` через `mbSetPostRequestHook(...)` относится к запросу,
включая чтение и отказ предварительной функции. Он требует
`MB_FEATURE_REQUEST_HOOKS` и не зависит от таблиц завершения записи.
Он не вызывается при отказе `MbWriteGuard`, повреждённом кадре, чужом
RTU-адресе или неподдержанной команде.

Если предварительная функция захватывает ресурс, завершающая освобождает его
только при подтверждённом захвате именно этим запросом. Для каждого порта
храните отдельное состояние адаптера.

## Проверка карты

При включённой проверке `mbBuildMap(...)` отклоняет нулевые и выходящие за
адресное пространство диапазоны, несортированные и пересекающиеся правила,
непокрытые адреса, нулевые маски, ссылки на отсутствующие позиции и `NULL`
вместо функции. Проверяйте результат построения до приёма запросов.

Далее: [обработка кадра](technical/protocol-pipeline.md),
[интеграция двух интерфейсов](02-integration-model.md).

## Границы запросов и конкурентного доступа

Разделение записи клиентом на несколько FC16 не создаёт одну транзакцию.
`PREVALIDATE` — два прохода внутри одного запроса, а не команды Prepare/Commit.
Условия работы с мьютексом FreeRTOS, маской отложенных действий и построителем
собраны в [подробном разборе интеграции](technical/integration-boundaries.md).

Чтобы определить, какие данные приложение увидит в обработчике при `success=false`, сначала установите [политику записи](write-policies.md) и фазу отказа. Для контроля доставки ответа используйте `MbProcessResult.send_status`.

[Диаграмма «Завершение записи»](../UML_DIAGRAMS.md#завершение-записи).
