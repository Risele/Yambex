# Представление регистровых и битовых данных

[English](../en/04-data-types-and-callbacks.md)

Кратко: тип определяет представление значения в памяти и протоколе. Прямой
указатель открывает хранилище, а функции приложения позволяют вычислять значения
или управлять доступом к оборудованию. Преобразование байтов выполняет ядро.

## Встроенные типы регистров

| Тип | Регистров на элемент |
| --- | ---: |
| `MB_TYPE_UINT8`, `MB_TYPE_INT8` | 1 |
| `MB_TYPE_UINT16`, `MB_TYPE_INT16` | 1 |
| `MB_TYPE_UINT32`, `MB_TYPE_INT32`, `MB_TYPE_FLOAT` | 2 |
| `MB_TYPE_UINT64`, `MB_TYPE_INT64` | 4 |
| `MB_TYPE_STRING` | Задаётся длиной описателя. |

8-битное значение занимает целый регистр; положение байта задаётся
`MB_8BIT_IN_HIGH_BYTE`. Два таких значения в один регистр автоматически
не упаковываются. `MB_LONGEST_TYPE_BYTES` должен вмещать используемые значения.

### Порядок байтов 32- и 64-битных значений

Буквы обозначают байты от старшего к младшему. Для `0x11223344`:

| Суффикс | Байты в протоколе |
| --- | --- |
| `_ABCD` | `11 22 33 44` |
| `_BADC` | `22 11 44 33` |
| `_CDAB` | `33 44 11 22` |
| `_DCBA` | `44 33 22 11` |

Эти варианты есть у `MB_TYPE_UINT32_*`, `MB_TYPE_INT32_*`, `MB_TYPE_FLOAT_*`.
Для 64-битных целых используются `_ABCDEFGH`, `_BADCFEHG`, `_GHEFCDAB`,
`_HGFEDCBA`. Явные имена сохраняют значение во всех конфигурациях:

```c
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0, 2, MB_TYPE_FLOAT_ABCD, &g_temperature),
    HREG(2, 2, MB_TYPE_FLOAT_CDAB, &g_pressure),
    HREG(4, 2, MB_TYPE_UINT32_DCBA, &g_counter),
};
```

Короткие имена по умолчанию выбирают `_ABCD` / `_ABCDEFGH`. В общем заголовке
приложения можно задать другой вариант:

```c
#include <yambex_config.h>
#define MB_TYPE_FLOAT  MB_TYPE_FLOAT_CDAB
#define MB_TYPE_UINT32 MB_TYPE_UINT32_CDAB
```

Псевдоним должен оставаться в той же категории исходного типа.
`MB_TYPE_FLOAT` нельзя направить на целочисленный тип. Порядок применяется
одинаково к указателям, массивам, функциям приложения и частичным операциям.
Порядок байтов процессора задаёт отдельно `MB_EXPECT_BIG_ENDIAN`.

## Строки `MB_TYPE_STRING`

Строка — фиксированное окно `len * 2` байт. Длина задаётся в регистрах
и не меняется между запросами. Для настоящего массива используйте макрос
с проверкой ёмкости:

```c
static char g_name[8];

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG_STRING_BUFFER(20, 4, g_name),
};
```

Доступны `HREG_STRING_BUFFER(addr, words, buffer)`,
`HREG_STRING_BUFFER_F(addr, words, buffer, write_full)` и
`IREG_STRING_BUFFER(addr, words, buffer)`. Передавайте массив с однобайтовыми
элементами. Размер объекта за обычным указателем библиотеке неизвестен.

При прямом чтении байты копируются до первого нуля, остаток заполняется
`MB_STRING_PAD_CHAR`. Функция чтения получает предварительно заполненный
`MbValue` и сама задаёт итоговые байты окна. Запись переносит принятые байты
без добавления завершающего нуля; при частичной записи сохраняется остальная
часть значения. Если нужен ноль для функций C, приложение обеспечивает его
отдельно и не выходит за ёмкость объекта.

Пример вычисляемого содержимого строки:

```c
static char g_label[9] = "RUN";

static int read_label(uint16_t base_addr,
                      uint16_t offset,
                      MbValue* out,
                      uint16_t words,
                      void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;

    if (!out || words != 4u) {
        return MB_GETTER_ERROR;
    }

    memcpy(out->str, g_label, 8u);
    return MB_GETTER_OK;
}

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(20, 4, MB_TYPE_STRING, g_label, read_label, NULL),
};
```

Функция может вернуть другой текст, но не изменить длину окна.
`MB_STRING_SWAP_BYTES_IN_WORDS` меняет два байта внутри каждого слова.

## Доступ к значению

Для именованного поля укажите его адрес в строке карты. Когда значение вычисляется при чтении или запись требует участия оборудования, используйте [функции чтения и записи](../CONTEXT_GUIDE_RU.md). Порядок их вызова и состояние полей при отказе определяет [политика записи](write-policies.md).

## Битовые значения

`MbBitValue` имеет размер, определяемый `MB_LONGEST_BIT_TYPE_BYTES`.
`MB_BIT_TYPE_BOOL` обрабатывается по одному биту через поле `bit`.
`MB_BIT_TYPE_BITFIELD8/16/32/64` обрабатывается по скалярам через `bytes`
или соответствующее целочисленное поле. Сигнатуры:

```c
int bit_getter(uint16_t base_addr,
               uint16_t offset,
               MbBitValue* out,
               uint16_t bit_count,
               void* ctx);
```


```c
int bit_setter(uint16_t base_addr,
               uint16_t offset,
               const MbBitValue* in,
               uint16_t bit_count,
               uint8_t is_validation_pass,
               void* ctx);
```

`bit_count` равен одному для `BOOL` и ширине скаляра для `BITFIELD*`.
Частичная запись маски требует получить прежнее значение, сохранить
незатронутые биты и передать обновлённый скаляр функции записи.

## Прикладные типы

Создайте заголовок `yambex_user_types.h`. Каталог `YAMBEX_USER_TYPES(X)`
разворачивается при компиляции и не создаёт таблицу функций в RAM.
Пример для трёх 32-битных значений `float`:

```c
#ifndef MY_DEVICE_YAMBEX_USER_TYPES_H
#define MY_DEVICE_YAMBEX_USER_TYPES_H

#include <stdint.h>

#undef MB_LONGEST_TYPE_BYTES
#define MB_LONGEST_TYPE_BYTES 12u

typedef struct {
    float inlet_bar;
    float outlet_bar;
    float bypass_bar;
} PressureTriple;

#if defined(__cplusplus)
static_assert(sizeof(PressureTriple) == 12u, "unexpected PressureTriple layout");
#else
_Static_assert(sizeof(PressureTriple) == 12u, "unexpected PressureTriple layout");
#endif

static inline void pressureReverseFloatBytes(uint8_t* bytes)
{
    uint8_t temporary = bytes[0];
    bytes[0] = bytes[3];
    bytes[3] = temporary;
    temporary = bytes[1];
    bytes[1] = bytes[2];
    bytes[2] = temporary;
}

/*
 * Эта перестановка обратима, поэтому одна функция подходит для
 * обоих направлений преобразования: память и протокол.
 */
static inline int8_t pressureTripleCodec(void* storage, uint16_t words)
{
    uint8_t* bytes = (uint8_t*)storage;

    if (!bytes || words != 6u) {
        return -1;
    }
#if !defined(MB_EXPECT_BIG_ENDIAN)
    pressureReverseFloatBytes(bytes);
    pressureReverseFloatBytes(bytes + 4u);
    pressureReverseFloatBytes(bytes + 8u);
#endif
    return 0;
}

#define YAMBEX_USER_TYPES(X) \
    X(PRESSURE_TRIPLE, 0x80u, PressureTriple, pressure_triple, 6u, \
      pressureTripleCodec, pressureTripleCodec)

#endif
```

В строке каталога указываются имя, уникальный идентификатор `0x80..0xFF`,
тип C, имя поля `MbValue`, число регистров и две функции преобразования.
В примере получаются `MB_TYPE_PRESSURE_TRIPLE` и `MbValue.pressure_triple`.
Шесть регистров соответствуют 12 байтам.

Функция преобразования имеет сигнатуру:

```c
int8_t codec(void* storage, uint16_t word_count);
```

Она возвращает ноль при успехе. Для обратимой перестановки можно использовать
одну функцию в обоих направлениях. Для разных форматов упаковки и распаковки
нужны две функции. Каталог регистрирует функции, но не выводит преобразование
из полей структуры. Функции чтения и записи работают с представлением в памяти
и не должны повторно переставлять байты.

Компилятор проверяет идентификаторы, ширину и вместимость типа.
Ошибки сигнатур следует считать ошибками сборки. Пример предполагает 32-битный
`float` с представлением, согласованным с протоколом изделия; один `sizeof`
не доказывает формат числа. Выравнивание, заполнение между полями и резервные
байты проверяет приложение.

Передайте всем модулям `-Iapplication` и
`-DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h`. Увеличьте
`MB_LONGEST_TYPE_BYTES` в общей конфигурации; не смешивайте разные каталоги
в одной программе.

Задайте положительное число регистров `words`. Предел каталога равен
`MB_MAX_REGS_PER_REQ` в сборке только со Slave и 125 при включённом Master.
Нативная структура с учётом выравнивания должна помещаться и в
`MB_LONGEST_TYPE_BYTES`, и в `2 * words` байт. Макросы Slave для полей массива
структур дополнительно требуют `2 * words <= MB_LONGEST_TYPE_BYTES`.
Отдельно проверьте предел запроса для выбранной функции и устройства, так как
одно типизированное значение должно помещаться в один запрос. Резервные байты
представления Modbus задавайте явно в функции преобразования.

## Структуры и массивы структур

Для одноимённых скалярных или зарегистрированных составных полей массива структур используйте
`HREG_FIELD_A(...)` / `IREG_FIELD_A(...)`: они создают обычные описатели
с прямыми указателями. Пример и ограничения — в
[модели регистров](03-register-model.md#поля-массива-структур).

Ниже рассматривается передача целой структуры как одного прикладного типа.
Одиночный прикладной тип можно открыть прямым указателем. Для массива таких
значений функции, выбирающие элемент по `offset`, остаются вариантом описания
одного общего диапазона. Отдельные прямые описатели составных полей можно
создать через `HREG_FIELD_A` без этих функций.
Макросы `HREG_A*` / `IREG_A*` предназначены для скалярных массивов.

Пример структуры из семи регистров:

```c
#pragma pack(push, 1)
typedef struct {
    uint16_t sensor_id;
    float temperature_c;
    float humidity_percent;
    uint32_t pulse_count;
} SensorChannel;
#pragma pack(pop)

enum {
    SENSOR_WORDS = 7u
};

#if defined(__cplusplus)
static_assert(sizeof(SensorChannel) == 14u, "unexpected SensorChannel layout");
#else
_Static_assert(sizeof(SensorChannel) == 14u, "unexpected SensorChannel layout");
#endif
```

Для этого типа нужны `MB_LONGEST_TYPE_BYTES >= 14u`, строка каталога
`SENSOR_CHANNEL` и функции преобразования. Способ упаковки структуры зависит
от компилятора; `#pragma pack` здесь показывает только выбранное представление.

Одиночная структура:

```c
static SensorChannel g_sensor;

static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(300, SENSOR_WORDS, MB_TYPE_SENSOR_CHANNEL, &g_sensor),
};
```


```c
static MB_TABLE_PRE MbInputRegItem g_inputs[] MB_TABLE_POST = {
    IREG(300, SENSOR_WORDS, MB_TYPE_SENSOR_CHANNEL, &g_sensor),
};
```

Массив и его окно:

```c
static SensorChannel g_sensors[3];

enum {
    SENSOR_COUNT = sizeof(g_sensors) / sizeof(g_sensors[0])
};
```


```c
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(300,
         SENSOR_COUNT * SENSOR_WORDS,
         MB_TYPE_SENSOR_CHANNEL,
         NULL,
         read_sensor_channel,
         write_sensor_channel),
};
```

Каталог описывает один `SensorChannel`. Смещения трёх элементов — `0`, `7`,
`14`, адреса — `300..306`, `307..313`, `314..320`. Функции проверяют границы
и выбирают элемент по `offset / SENSOR_WORDS`:

```c
static int read_sensor_channel(uint16_t base_addr,
                               uint16_t offset,
                               MbValue* out,
                               uint16_t word_count,
                               void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index;

    (void)base_addr;

    if (!sensors || !out || word_count != SENSOR_WORDS ||
        (offset % SENSOR_WORDS) != 0u) {
        return -1;
    }

    index = (uint16_t)(offset / SENSOR_WORDS);
    if (index >= SENSOR_COUNT) {
        return -1;
    }

    out->sensor_channel = sensors[index];
    return 0;
}

static int write_sensor_channel(uint16_t base_addr,
                                uint16_t offset,
                                const MbValue* in,
                                uint16_t word_count,
                                uint8_t is_validation_pass,
                                void* ctx)
{
    SensorChannel* sensors = (SensorChannel*)ctx;
    uint16_t index;

    (void)base_addr;

    if (!sensors || !in || word_count != SENSOR_WORDS ||
        (offset % SENSOR_WORDS) != 0u) {
        return -1;
    }

    index = (uint16_t)(offset / SENSOR_WORDS);
    if (index >= SENSOR_COUNT) {
        return -1;
    }

    if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass) &&
        (in->sensor_channel.humidity_percent < 0.0f ||
         in->sensor_channel.humidity_percent > 100.0f)) {
        return -1;
    }

    if (MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        sensors[index] = in->sensor_channel;
    }
    return 0;
}
```

Чтение одного регистра всё равно получает целую структуру, преобразует её
и переносит в ответ только запрошенное слово.
Частичная запись сначала читает структуру, переводит её в байты протокола,
заменяет нужные слова и преобразует обратно. Функция записи получает весь
обновлённый элемент. Поэтому для частичной записи нужен доступный указатель
или функция чтения. `write_full` может запретить такую операцию.

Собираемые варианты: [одиночная структура](../../examples/02_datatypes/README.md),
[массив структур](../../examples/07_struct_array_callbacks/README.md).
Далее: [доступ и проверки](05-access-and-validation.md).
