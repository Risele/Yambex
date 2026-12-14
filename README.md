# Yambex

[English](#english) · [Русский](#русский)

## English

**Yet Another Modbus (Extended)** is a C library for Modbus RTU and Modbus TCP on embedded systems.

The [Slave](#modbus-slave) and [Master](#modbus-master) roles operate independently. Both support RTU and TCP. You can build either role or both into your firmware. Memory allocation is static. Each independent communication link needs its own instance and buffers.

Yambex builds requests and responses and validates incoming Modbus frames before processing them. The application sends and receives data over a serial port or TCP socket.

[Examples](examples/README.en.md) · [User guide](docs/README.en.md) · [Integration and API](#integration-and-api) · [Memory usage and tests](docs/en/technical/measurements.md)

### Modbus Slave

- **[Data map](docs/en/03-register-model.md).** Access data through pointers or callbacks.
- **[Arrays and structures](docs/en/03-register-model.md#fields-in-an-array-of-structures).** Map an entire array, a slice, nested structure members or arrays within structures. In an array of structures, you can map the same member of each element to consecutive registers regardless of the memory layout.
- **[Data types](docs/en/04-data-types-and-callbacks.md).** Integers, floating-point numbers, strings, bit fields and custom types. Byte order on the wire is configurable. For 32-bit values, choose `ABCD`, `BADC`, `CDAB` or `DCBA`.
- **[Access levels](docs/en/05-access-and-validation.md).** Set separate levels and expiration times for reads and writes. The application can change a level in response to any event, such as turning a service key or [entering a code](examples/03_access_control/README.en.md). Yambex supports read-only access (`RO`) and built-in exception codes `0x02` and `0x03` for denied requests.
- **[Validators](docs/en/05-access-and-validation.md).** Check values against a range, a list, a bit mask or an application-defined rule.
- **[Post-write handlers](docs/en/08-post-write-handlers.md).** After attempting to send the response, Yambex passes the write result to the handler. For example, after a successful write, the handler can set a flag so the main loop saves the settings to flash.
- **[Multiple RTU addresses](docs/en/slave-api.md).** One instance can serve a primary address and up to 32 additional addresses.
- **[Request and response data](docs/en/slave-api.md).** Callbacks can use the library API to read bits and registers from the request and write them to the response.
- **[Indirect access to the input buffer](docs/en/technical/protocol-pipeline.md).** Yambex calls an application function to read a complete frame by offset. The frame can reside in a ring buffer or a DMA buffer.
- **[Incremental CRC calculation](docs/en/09-rtu-stream-check.md).** You can calculate the CRC of an RTU frame as the bytes arrive.

#### Supported function codes (FC)

| Data area | Function codes and operations |
| --- | --- |
| Coils | FC01 read, FC05 write a single coil, FC15 write multiple coils |
| Discrete Inputs | FC02 read |
| Holding Registers | FC03 read, FC06 write a single register, FC16 write multiple registers |
| Input Registers | FC04 read |
| [Custom functions](docs/en/11-custom-function-codes.md) | Define your own function codes, such as [FC65](examples/09_custom_function_codes/README.en.md) |

#### Choosing a write policy

A single FC15 or FC16 request can change several values. Choose a [write policy](docs/en/write-policies.md) at build time based on how you access the data and whether partial writes are acceptable.

| Policy | When to use it | What happens on failure |
| --- | --- | --- |
| `PREVALIDATE` | Recommended for writes through callbacks. Yambex validates all values before applying any changes. | If validation fails, the write never starts. If a failure occurs while applying changes, earlier changes remain in effect. |
| `BUFFERED` | Recommended for fields accessed directly through pointers. The buffer must hold the entire request. | If Yambex cannot stage the entire request, direct fields retain their original values. |
| `DIRECT` | The simplest option. Use it when partial writes are acceptable. | There is no rollback. Earlier changes remain in effect. |

The policy applies to one request at a time. The application is responsible for reversing any side effects of callbacks. Failure to send the response does not undo the write.

#### Example — an array of structures

In [example 15](examples/15_channel_map/main.c), each `Channel` structure describes one channel. The `device.ch` array holds data for three channels. The following code declares the array and two Modbus tables.

```c
#define NCH 3
typedef struct {
    uint16_t status;
    float value;
    uint8_t enabled, alarm;
    struct { float limit[2]; uint16_t delay; } config;
} Channel;

static struct {
    uint16_t mode;
    uint16_t offsets[NCH];
    Channel ch[NCH];
} device;

static MB_TABLE(MbInputRegItem, inputs) = {
    IREG_FIELD_A(0, MB_TYPE_UINT16, device.ch, status, NCH),
    IREG_FIELD_A(3, MB_TYPE_FLOAT, device.ch, value, NCH),
};
static MB_TABLE(MbHoldingRegItem, settings) = {
    HREG(0, 1, MB_TYPE_UINT16, &device.mode),
    HREG_A(1, MB_TYPE_UINT16, device.offsets, NCH),
    HREG_FIELD_A_F(4, MB_TYPE_FLOAT, device.ch, config.limit[0], NCH, 1),
    HREG_FIELD_A_F(10, MB_TYPE_FLOAT, device.ch, config.limit[1], NCH, 1),
    HREG_FIELD_A_FROM(16, MB_TYPE_UINT16, device.ch, config.delay, 1, 2),
};
```

One FC04 request reads registers 3–8 and returns all three `value` fields in sequence. Holding registers 4–9 map to the first threshold (`config.limit[0]`) of each channel. Registers 10–15 map to the second threshold. Registers 16 and 17 expose the delays for the second and third channels only.

### Modbus Master

- **[Individual requests](docs/en/master-api.md).** Read and write over RTU and TCP with response validation and timeout handling.
- **[Mapping responses to structures](docs/MASTER_FIELDS_EN.md).** Store received values directly in application fields.
- **[Device profiles and request groups](docs/en/master-groups.md).** Reuse one profile for multiple devices of the same model. Update data after each response or when the entire group is complete.
- **[Job queue](docs/en/master-executor.md) and [periodic polling](docs/en/master-poll.md).** Jobs on the same link run in sequence. Each job can have its own polling interval.
- **[Device discovery](docs/en/master-discovery.md).** The Master uses device profiles to scan a specified address range.

#### Example — two sensors of the same model

In [example 11](examples/11_master_integration/main.c), register 0 holds the measured value and register 1 holds the sensor status.

```c
typedef struct { uint16_t value, status; } SensorData;

static MB_MASTER_TABLE(MbMasterField, fields) = {
    MREG_MEMBER(0, MB_TYPE_UINT16, SensorData, value),
    MREG_MEMBER(1, MB_TYPE_UINT16, SensorData, status)
};
```

Both sensors share the same field definitions. Each sensor has its own `SensorData` instance.

### Integration and API

| Role | Header | First exchange | Reference |
| --- | --- | --- | --- |
| Slave | [yambex.h](src/yambex.h) | [Respond to a request](docs/en/01-quick-start.md) | [Slave API](docs/en/slave-api.md) |
| Master | [yambex_master.h](src/yambex_master.h) | [Read registers](docs/en/01-master-quick-start.md) | [Master API](docs/en/master-api.md) |

- **[Build-time configuration](docs/en/06-configuration.md).** Disable unused data areas, checks, statistics and logging. This flexibility requires familiarity with the built-in [macro API](docs/en/technical/macro-dispatch.md) for configuring the library and defining maps.
- **[Modbus RTU](docs/en/09-rtu-stream-check.md).** The application determines frame boundaries. The Slave handler takes a complete frame and does not assemble fragments. The [Master](docs/MASTER_GUIDE_EN.md) can receive an RTU response in chunks.
- **[Modbus TCP](docs/en/tcp-integration.md).** The handler takes a complete frame. The application can use the separate `MbTcpFramer` module to assemble frames from a TCP stream.
- **[Sharing a link with another protocol](examples/11_master_integration/ASYNC_LINE_EN.md#another-protocol).** Modbus RTU can share a communication link with another protocol. The application coordinates access to the link.
- **[Synchronization](examples/reference/mb_sync_patterns.c).** Built-in hooks let you acquire a mutex before processing a request and release it afterwards. The package includes a [FreeRTOS adapter](examples/reference/mb_freertos_mutex.c).
- **[Logging](src/yambex_config.h).** Six log levels are available — `ERROR`, `WARN`, `INFO`, `DEBUG`, `TRACE` and `BUS`. The application chooses where to send log messages.

### Examples and documentation

- [Example catalog](examples/README.en.md) — 30 host scenarios, Arduino sketches and STM32 examples.
- [Flash and RAM usage](docs/en/technical/measurements.md) — memory usage by profile on Cortex-M4 and request processing times on a PC.
- [Specification](docs/SPECIFICATION.en.md) · [Error codes](docs/error_codes.en.md) · [Exchange diagrams](docs/UML_DIAGRAMS.en.md) · [AI resources](llms.txt).

After extracting the archive, open `index.en.html` to read the guide or `Yambex-examples.en.html` to search the examples and source code.

[MIT license](LICENSE)

[↑ Top](#yambex) · [Русский](#русский)

---

## Русский

**Yet Another Modbus (Extended)** — библиотека Modbus RTU и Modbus TCP на языке C для встраиваемых систем.

[Slave](#slave) и [Master](#master) работают независимо. Обе роли поддерживают RTU и TCP. В прошивку можно включить одну роль или обе. Выделение памяти — статическое. Каждой независимой линии нужны отдельный экземпляр и буферы.

Yambex формирует запросы и ответы, проверяет и обрабатывает кадры Modbus. Приложение само принимает и отправляет данные через последовательный порт или TCP-сокет.

[Примеры](examples/README.md) · [Руководство](docs/README.md) · [Подключение и API](#подключение-и-api) · [Расход памяти и испытания](docs/ru/technical/measurements.md)

### Slave

- **[Карта данных](docs/ru/03-register-model.md).** Доступ по указателям или через функции обратного вызова (callback).
- **[Массивы и структуры](docs/ru/03-register-model.md#поля-массива-структур).** В карту можно включить массив или его часть, поля вложенных структур и массивы внутри них. Одноимённые поля массива структур можно разместить в соседних регистрах независимо от расположения полей в памяти.
- **[Типы данных](docs/ru/04-data-types-and-callbacks.md).** Целые числа, числа с плавающей точкой, строки, битовые поля и пользовательские типы. Порядок байтов на шине настраивается. Для 32-битных значений доступны `ABCD`, `BADC`, `CDAB` и `DCBA`.
- **[Уровни доступа](docs/ru/05-access-and-validation.md).** Для чтения и записи можно задать разные уровни и сроки их действия. Приложение может изменить уровень по любому событию, например при повороте сервисного ключа или после [ввода кода](examples/03_access_control/README.md). Предусмотрены режим «только чтение» (`RO`) и встроенные коды отказа `0x02` и `0x03`.
- **[Валидаторы](docs/ru/05-access-and-validation.md).** Проверка значений по диапазону, списку, битовой маске или правилу приложения.
- **[Обработчики после записи (Post-write)](docs/ru/08-post-write-handlers.md).** После попытки отправить ответ библиотека передаёт обработчику результат записи. Например, при успешной записи обработчик устанавливает флаг, а основной цикл по этому флагу сохраняет настройки во флеш-памяти.
- **[Несколько адресов RTU](docs/ru/slave-api.md).** Один экземпляр обслуживает основной адрес и до 32 дополнительных адресов.
- **[Доступ к данным запроса и ответа](docs/ru/slave-api.md).** Функции обратного вызова могут читать биты и регистры из запроса и записывать их в ответ через API библиотеки.
- **[Непрямой доступ к входному буферу](docs/ru/technical/protocol-pipeline.md).** Библиотека читает готовый кадр по смещению через функцию приложения. Кадр может находиться в кольцевом буфере или буфере DMA.
- **[Расчёт CRC на лету](docs/ru/09-rtu-stream-check.md).** Контрольную сумму кадра RTU можно вычислять по мере поступления байтов.

#### Поддерживаемые коды функций (FC)

| Область данных | Коды функций и операции |
| --- | --- |
| Coils | FC01 — чтение, FC05 — запись одного бита, FC15 — запись группы битов |
| Discrete Inputs | FC02 — чтение |
| Holding Registers | FC03 — чтение, FC06 — запись одного регистра, FC16 — запись группы регистров |
| Input Registers | FC04 — чтение |
| [Дополнительные команды](docs/ru/11-custom-function-codes.md) | Собственные коды функций, например [FC65](examples/09_custom_function_codes/README.md) |

#### Как выбрать режим записи

Один запрос FC15 или FC16 может изменить несколько значений. При сборке выберите [режим записи](docs/ru/write-policies.md) с учётом способа доступа к данным и того, допустима ли частичная запись.

| Режим | Когда использовать | Что произойдёт при ошибке |
| --- | --- | --- |
| `PREVALIDATE` | Рекомендуется для записи через функции обратного вызова. Сначала библиотека проверяет все значения. | Если проверка не пройдена, запись не начинается. При ошибке применения уже внесённые изменения сохраняются. |
| `BUFFERED` | Рекомендуется для полей с прямым доступом. Буфер должен вмещать весь запрос. | Если подготовить весь запрос не удалось, прямые поля сохраняют прежние значения. |
| `DIRECT` | Самый простой режим. Подходит, если допустима частичная запись. | Отката нет. Уже записанные значения сохраняются. |

Режим действует в пределах одного запроса. За откат действий функций обратного вызова отвечает приложение. Ошибка отправки ответа не отменяет запись.

#### Пример — массив структур

В [примере 15](examples/15_channel_map/main.c) структура `Channel` описывает один канал. Массив `device.ch` хранит данные трёх каналов. Ниже приведены объявление массива и две таблицы карты Modbus.

```c
#define NCH 3
typedef struct {
    uint16_t status;
    float value;
    uint8_t enabled, alarm;
    struct { float limit[2]; uint16_t delay; } config;
} Channel;

static struct {
    uint16_t mode;
    uint16_t offsets[NCH];
    Channel ch[NCH];
} device;

static MB_TABLE(MbInputRegItem, inputs) = {
    IREG_FIELD_A(0, MB_TYPE_UINT16, device.ch, status, NCH),
    IREG_FIELD_A(3, MB_TYPE_FLOAT, device.ch, value, NCH),
};
static MB_TABLE(MbHoldingRegItem, settings) = {
    HREG(0, 1, MB_TYPE_UINT16, &device.mode),
    HREG_A(1, MB_TYPE_UINT16, device.offsets, NCH),
    HREG_FIELD_A_F(4, MB_TYPE_FLOAT, device.ch, config.limit[0], NCH, 1),
    HREG_FIELD_A_F(10, MB_TYPE_FLOAT, device.ch, config.limit[1], NCH, 1),
    HREG_FIELD_A_FROM(16, MB_TYPE_UINT16, device.ch, config.delay, 1, 2),
};
```

Один запрос FC04 читает регистры 3–8 и возвращает три значения `value` подряд. В Holding Registers адреса 4–9 соответствуют первому порогу `config.limit[0]` каждого канала, а адреса 10–15 — второму. По адресам 16 и 17 доступны только задержки второго и третьего каналов.

### Master

- **[Одиночные запросы](docs/ru/master-api.md).** Чтение и запись по RTU и TCP с проверкой ответа и контролем времени ожидания.
- **[Запись ответа в структуру](docs/MASTER_FIELDS_RU.md).** Полученные значения можно поместить непосредственно в поля приложения.
- **[Профили приборов и группы запросов](docs/ru/master-groups.md).** Один профиль подходит для нескольких приборов одной модели. Данные можно обновлять после каждого ответа или после получения всей группы.
- **[Очередь заданий](docs/ru/master-executor.md) и [периодический опрос](docs/ru/master-poll.md).** Задания на одной линии выполняются последовательно. Для каждого задания можно задать свой период.
- **[Поиск устройств](docs/ru/master-discovery.md).** Master опрашивает заданный диапазон адресов по профилям приборов.

#### Пример — два датчика одной модели

В [примере 11](examples/11_master_integration/main.c) регистр 0 содержит измеренное значение, а регистр 1 — состояние датчика.

```c
typedef struct { uint16_t value, status; } SensorData;

static MB_MASTER_TABLE(MbMasterField, fields) = {
    MREG_MEMBER(0, MB_TYPE_UINT16, SensorData, value),
    MREG_MEMBER(1, MB_TYPE_UINT16, SensorData, status)
};
```

У датчиков общее описание полей. У каждого датчика свой экземпляр `SensorData`.

### Подключение и API

| Роль | Заголовочный файл | Первый обмен | Справочник |
| --- | --- | --- | --- |
| Slave | [yambex.h](src/yambex.h) | [Ответ на запрос](docs/ru/01-quick-start.md) | [API Slave](docs/ru/slave-api.md) |
| Master | [yambex_master.h](src/yambex_master.h) | [Чтение регистров](docs/ru/01-master-quick-start.md) | [API Master](docs/ru/master-api.md) |

- **[Настройка при сборке](docs/ru/06-configuration.md).** Можно отключить ненужные области данных, проверки, статистику и журналирование. Такая гибкость требует знакомства со встроенным [макро-API](docs/ru/technical/macro-dispatch.md). Он используется для настройки библиотеки и описания карт.
- **[Modbus RTU](docs/ru/09-rtu-stream-check.md).** Приложение определяет границы кадра. Обработчик Slave получает полный кадр и не собирает его из фрагментов. [Master](docs/MASTER_GUIDE_RU.md) может принимать ответ RTU частями.
- **[Modbus TCP](docs/ru/tcp-integration.md).** Обработчик получает готовый кадр. Для сборки кадров из потока TCP приложение может использовать отдельный модуль `MbTcpFramer`.
- **[Мультипротокольность](examples/11_master_integration/ASYNC_LINE_RU.md#другой-протокол).** Modbus RTU может делить одну линию с другим протоколом. Доступ к линии распределяет приложение.
- **[Синхронизация](examples/reference/mb_sync_patterns.c).** Готовые хуки до и после обработки запроса позволяют захватить и освободить мьютекс. В комплекте есть [адаптер для FreeRTOS](examples/reference/mb_freertos_mutex.c).
- **[Журналирование](src/yambex_config.h).** Шесть уровней детализации — `ERROR`, `WARN`, `INFO`, `DEBUG`, `TRACE` и `BUS`. Приложение выбирает, куда выводить сообщения.

### Примеры и документация

- [Каталог примеров](examples/README.md) — 30 сценариев для ПК, скетчи Arduino и примеры для STM32.
- [Расход Flash и RAM](docs/ru/technical/measurements.md) — размеры для разных профилей Cortex-M4 и время обработки запросов на ПК.
- [Спецификация](docs/SPECIFICATION.md) · [Коды ошибок](docs/error_codes.md) · [Диаграммы обмена](docs/UML_DIAGRAMS.md) · [Материалы для ИИ](llms.txt).

В распакованном архиве откройте `index.html` для чтения руководства или `Yambex-examples.html` для поиска по примерам и исходному коду.

[Лицензия MIT](LICENSE)

[↑ Наверх](#yambex) · [English](#english)
