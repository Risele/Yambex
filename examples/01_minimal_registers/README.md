# 01. Минимальная карта

[English](README.en.md)

## Назначение

Первый пример показывает минимальную карту Holding Registers и
одинаковую идею интеграции на разных платформах.

## Карта Modbus

| Адрес | Длина | Тип | Смысл |
| --- | ---:| --- | --- |
| `0` | 1 | `MB_TYPE_UINT16` | Температура в десятых долях градуса |
| `1` | 2 | `MB_TYPE_FLOAT` | Та же температура как `float` |

Пример намеренно не использует уровни доступа, функции обратного вызова, строки, Coils,
Discrete Inputs и обработчики завершения записи. Они появляются в следующих
примерах.

## Папки

| Папка | Назначение |
| --- | --- |
| `PC` | Проверка карты без платы, прямой вызов `mbProcessFrame(...)` |
| `Arduino_AVR` | Arduino Nano/Uno-подобный вариант через программный UART |
| `Arduino_STM32` | Arduino STM32/BluePill-подобный вариант через аппаратный UART |
| [STM32_bare_metal](STM32_bare_metal/README.md) | C-каркас для проекта без Arduino |

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access.o
gcc -Wall -Wextra -std=c11 -Iexamples/01_minimal_registers/PC -Isrc \
  -c examples/01_minimal_registers/PC/pc_example_transport.c \
  -o build/pc_example_transport_01.o
g++ -Wall -Wextra -std=c++11 -Iexamples/01_minimal_registers/PC -Isrc \
  examples/01_minimal_registers/PC/minimal_registers_pc.cpp \
  build/yambex.o build/mb_frame.o build/mb_map.o build/mb_bit_pipeline.o build/mb_register_pipeline.o build/mb_access.o \
  build/pc_example_transport_01.o \
  -o build/01_minimal_registers_pc
build/01_minimal_registers_pc
```

## Ожидаемый Результат

Пример печатает RTU-запросы и ответы, затем возвращает код `0`, если запись
регистра `0` изменила температуру с 235 до 250 в десятых долях градуса. После записи FC03 возвращает `00 FA`.

## Что Читать До Примера

- [../../docs/ru/01-quick-start.md](../../docs/ru/01-quick-start.md)
- [../../docs/ru/02-integration-model.md](../../docs/ru/02-integration-model.md)
- [../../docs/ru/07-platforms.md](../../docs/ru/07-platforms.md)

## Ожидаемый RTU-Запрос

Чтение всех трех Holding Registers:

```text
01 03 00 00 00 03 CRC_LO CRC_HI
```

Запись регистра `0`:

```text
01 06 00 00 00 FA CRC_LO CRC_HI
```

После такой записи `temperature_tenths_c` станет `250`, то есть `25,0 °C`.

## Примечания

- На компьютере пример сам формирует несколько RTU-запросов и печатает ответы.
- В Arduino-вариантах транспорт нужен только для демонстрации места вызова
  `mbProcessFrame(...)`; конкретные пины и UART могут отличаться в реальном
  устройстве.
- Arduino AVR вариант использует библиотеку
  [SlashDevin/NeoSWSerial](https://github.com/SlashDevin/NeoSWSerial) для
  программного UART на пинах 8/9. Перед сборкой вне Arduino IDE
  установите `NeoSWSerial` через менеджер библиотек.
- В варианте без операционной системы функции UART оставлены как функции платформы: их нужно
  связать с кодом конкретной платы.
