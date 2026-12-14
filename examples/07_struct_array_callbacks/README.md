# 07. Массив структур

[English](README.en.md)

Если карте нужны отдельные одноимённые поля, используйте
`HREG_FIELD_A(...)` / `IREG_FIELD_A(...)` с прямыми указателями; функции
обратного вызова для этого не нужны. См. [пример карты](../../docs/ru/03-register-model.md#поля-массива-структур).
Ниже показана передача целой структуры как прикладного типа.

Пример открывает три `SensorChannel` как Holding Registers `300..320`.
Один элемент занимает семь регистров. Функции чтения и записи выбирают элемент
по `offset / SENSOR_CHANNEL_WORDS`; `HREG_A(...)` для этого не используется.

## Тип и преобразование

`yambex_user_types.h` содержит структуру, функцию `yambexSensorChannelCodec(...)`
и каталог типов. Библиотека создаёт идентификатор, поле `MbValue` и выбор
функции преобразования. Само преобразование реализует приложение.
Одна функция типа обслуживает все элементы массива.

Компьютер и вариант без Arduino подключают общий файл через короткие заголовки.
Каталоги скетчей содержат свою прикладную декларацию, поскольку сборка Arduino
изолирует их исходники. Это не копия заголовка библиотеки.

## Обход массива

| Элемент | `offset` | Адреса |
| --- | ---: | --- |
| `sensors[0]` | 0 | `300..306` |
| `sensors[1]` | 7 | `307..313` |
| `sensors[2]` | 14 | `314..320` |

Функция получает ширину одного элемента в `word_count`. Чтение возвращает
структуру в представлении памяти; ядро преобразует её и выбирает нужные слова.
При частичной записи сначала читается целый элемент, заменяются нужные слова
и преобразуется обратно весь объект. Функция записи получает целый обновлённый
`SensorChannel`. Для такой операции нужен источник прежнего значения.

## Платформы и сборка

Есть `PC`, `Arduino_AVR`, `Arduino_STM32`, [STM32_bare_metal](STM32_bare_metal/README.md).
Последний — заготовка для драйверов изделия. Пример на компьютере проверяет
чтение двух элементов, запись слова внутри второго и правильность смещений.
Ожидаемый итог — `OK`.

Все модули должны получать один `YAMBEX_USER_TYPES_HEADER` и каталог заголовка.
Определение только в скетче недостаточно. Диагностика `lto-type-mismatch`
означает несогласованную сборку, даже при нулевом коде завершения.

Команды ниже предназначены для Bash. Сборка не является аппаратным испытанием;
финальная серия текущего ядра отложена.

### Компьютер

```sh
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/yambex.c -o build/yambex_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_frame.c -o build/mb_frame_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_map.c -o build/mb_map_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_07_struct.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_07_struct.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_access.c -o build/mb_access_07_struct.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -c examples/07_struct_array_callbacks/PC/pc_example_transport.c \
  -o build/pc_example_transport_07.o

g++ -Wall -Wextra -std=c++11 \
  -Iexamples/07_struct_array_callbacks/PC -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  examples/07_struct_array_callbacks/PC/structure_array_callbacks_pc.cpp \
  build/yambex_07_struct.o build/mb_frame_07_struct.o build/mb_map_07_struct.o \
  build/mb_bit_pipeline_07_struct.o build/mb_register_pipeline_07_struct.o build/mb_access_07_struct.o \
  build/pc_example_transport_07.o \
  -o build/07_struct_array_callbacks_pc

./build/07_struct_array_callbacks_pc
```

### Arduino CLI

```sh
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328old \
  --library . --library /path/to/NeoSWSerial \
  --build-property 'compiler.c.extra_flags=-I/path/to/sketch -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h' \
  --build-property 'compiler.cpp.extra_flags=-I/path/to/sketch -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h' \
  examples/07_struct_array_callbacks/Arduino_AVR
```

Для STM32 используйте те же параметры C/C++ и FQBN выбранной платы.
Пины, UART и границы RTU-кадра проверяются в изделии отдельно.

### Проверка C-файла заготовки

```sh
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/yambex.c -o build/yambex_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_frame.c -o build/mb_frame_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_map.c -o build/mb_map_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_07_bare.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_07_bare.o
gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c src/mb_access.c -o build/mb_access_07_bare.o

gcc -Wall -Wextra -std=c11 \
  -Iexamples/07_struct_array_callbacks/STM32_bare_metal -Isrc \
  -DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h \
  -c examples/07_struct_array_callbacks/STM32_bare_metal/structure_array_callbacks_stm32.c \
  -o build/07_struct_array_callbacks_stm32.o
```

Подробное объяснение:
[структуры и массивы](../../docs/ru/04-data-types-and-callbacks.md).

Для сравнения см. [карту трёх каналов](../../README.md). Клиент читает три состояния подряд по FC04, хотя между соседними полями состояния в памяти находятся другие данные канала.
