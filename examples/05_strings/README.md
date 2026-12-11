# 05. Строки

[English](README.en.md)

## Назначение

Пример показывает `MB_TYPE_STRING` как фиксированное окно байтов в Holding Registers.

## Карта Modbus

| Адрес | Длина | Тип | Смысл |
| --- | ---:| --- | --- |
| `0` | 4 | `MB_TYPE_STRING` | Имя устройства, 8 байт |
| `10` | 4 | `MB_TYPE_STRING` | Метка партии, 8 байт |
| `20` | 4 | `MB_TYPE_STRING` | Вариант на компьютере: изменяемая метка через функции чтения и записи |

Клиент читает и пишет ровно `len * 2` байт. Это не строка произвольной длины.
Если строка в хранилище, на которое указывает таблица, короче окна,
при чтении Yambex заполняет остаток
`MB_STRING_PAD_CHAR`. Строка с функцией чтения может менять содержимое между чтениями,
но размер Modbus-окна остается фиксированным.

## Платформы

| Папка | Назначение |
| --- | --- |
| `PC` | Самопроверяемый сценарий чтения и записи строки |
| `Arduino_AVR` | Та же карта для Arduino AVR |
| `Arduino_STM32` | Та же карта для Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.md) | C-каркас для проекта без Arduino |

## Что Читать До Примера

- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/ru/04-data-types-and-callbacks.md)
- [../../docs/ru/06-configuration.md](../../docs/ru/06-configuration.md)

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_05_strings.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access_05_strings.o
gcc -Wall -Wextra -std=c11 -Iexamples/05_strings/PC -Isrc \
  -c examples/05_strings/PC/pc_example_transport.c \
  -o build/pc_example_transport_05.o
g++ -Wall -Wextra -std=c++11 -Iexamples/05_strings/PC -Isrc \
  examples/05_strings/PC/strings_pc.cpp \
  build/yambex_05_strings.o build/mb_frame_05_strings.o build/mb_map_05_strings.o \
  build/mb_bit_pipeline_05_strings.o build/mb_register_pipeline_05_strings.o build/mb_access_05_strings.o \
  build/pc_example_transport_05.o \
  -o build/05_strings_pc
build/05_strings_pc
```

## Ожидаемый Результат

Пример на компьютере должен завершиться строкой `OK`. После записи имя устройства должно
стать `YAMBEX`, изменяемая метка через функции приложения должна стать `CALLBK`, а чтение
возвращает ровно 8 байт окна строки.

## Примечания По Транспорту

В Arduino и STM32 вариантах UART-код демонстрирует место приема байтов,
границу кадра и вызов `mbProcessFrame(...)`. Пины, UART и время паузы между
байтами нужно подбирать под конкретную плату и скорость линии.
