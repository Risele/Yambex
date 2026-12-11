# 02. Типы данных

[English](README.en.md)

## Назначение

Этот пример показывает, как одна карта Holding Registers открывает разные типы
данных:

- `MB_TYPE_UINT8`;
- `MB_TYPE_UINT16`;
- `MB_TYPE_UINT32`;
- `MB_TYPE_FLOAT`;
- `MB_TYPE_STRING`;
- пользовательскую структуру на примере `PressureTriple`.

Пользовательская структура показана в Вариант на компьютерее как настоящий пользовательский
тип Yambex. Файл `PC/yambex_user_types.h` содержит структуру, функции преобразования и
строку `YAMBEX_USER_TYPES`; перечисление типов, `MbValue` и выбор
преобразования формирует библиотека.

## Карта Modbus

| Адрес | Длина | Тип | Смысл |
| --- | ---:| --- | --- |
| `0` | 1 | `MB_TYPE_UINT8` | Режим устройства |
| `1` | 1 | `MB_TYPE_UINT16` | Давление в кПа |
| `2` | 2 | `MB_TYPE_UINT32` | Счетчик импульсов |
| `4` | 2 | `MB_TYPE_FLOAT` | Температура |
| `6` | 4 | `MB_TYPE_STRING` | Имя устройства, 8 байт |
| `20` | 6 | `MB_TYPE_EXAMPLE_PRESSURE_TRIPLE` | Три значения давления `float` |

Arduino-варианты используют встроенные типы из первых пяти строк. Для своего
типа сборка Arduino должна передать один `YAMBEX_USER_TYPES_HEADER` скетчу
и ядру библиотеки.

## Папки

| Папка | Назначение |
| --- | --- |
| `PC` | Полный вариант, включая пользовательскую структуру |
| `Arduino_AVR` | Встроенные типы на Arduino AVR |
| `Arduino_STM32` | Встроенные типы на Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.md) | C-каркас со встроенными типами |

## Что Читать До Примера

- [../../docs/ru/03-register-model.md](../../docs/ru/03-register-model.md)
- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/ru/04-data-types-and-callbacks.md)
- [../../docs/ru/06-configuration.md](../../docs/ru/06-configuration.md)

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/yambex.c \
  -o build/yambex_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_frame.c \
  -o build/mb_frame_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_map.c \
  -o build/mb_map_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_access.c \
  -o build/mb_access_02_datatypes.o
gcc -Wall -Wextra -std=c11 -Iexamples/02_datatypes/PC -Isrc \
  -c examples/02_datatypes/PC/pc_example_transport.c \
  -o build/pc_example_transport_02.o
g++ -Wall -Wextra -std=c++11 -Iexamples/02_datatypes/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  examples/02_datatypes/PC/datatypes_pc.cpp \
  build/yambex_02_datatypes.o build/mb_frame_02_datatypes.o build/mb_map_02_datatypes.o \
  build/mb_bit_pipeline_02_datatypes.o build/mb_register_pipeline_02_datatypes.o build/mb_access_02_datatypes.o \
  build/pc_example_transport_02.o \
  -o build/02_datatypes_pc
build/02_datatypes_pc
```

`YAMBEX_USER_TYPES_HEADER` нужен при сборке и ядра, и примера: все единицы компиляции
должны видеть один каталог типов.

`yambexPressureTripleCodec(...)` в `yambex_user_types.h` — это не
прототип для будущего расширения, а обязательная прикладная
реализация. Каталог только связывает её с `PressureTriple`; сама
библиотека не может определить по структуре C нужный порядок байтов
каждого поля. Поскольку перестановка в этом примере обратима,
одна функция указана в каталоге для обоих направлений.

## Ожидаемый Результат

Пример на компьютере печатает ответы на чтение встроенных типов и пользовательской
структуры `PressureTriple`, затем записывает новое значение всей структуры
через прямой `value_ptr` и отдельно меняет обычный скалярный регистр давления.
Итоговые строки должны показать:

- `pressure after write=1200`;
- `pressure triple after write: 2.50 2.00 0.50`.

## Примечания По Транспорту

В Arduino и STM32 вариантах UART-код демонстрирует место приема байтов,
границу кадра и вызов `mbProcessFrame(...)`. Пины, UART и время паузы между
байтами нужно подбирать под конкретную плату и скорость линии.

## Ограничения

Этот пример показывает одиночную пользовательскую структуру через прямой
указатель. Скалярные массивы показываются через `HREG_A(...)` и родственные
макросы в документации по модели регистров. Массивы структур в этой серии
показываются отдельно через функции обратного вызова, смещения и пользовательский тип:
[../07_struct_array_callbacks/README.md](../07_struct_array_callbacks/README.md).
Не переносите массив структур в `HREG_A(...)`: эти макросы рассчитаны на
скалярные массивы.
