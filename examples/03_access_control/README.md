# 03. Контроль доступа

[English](README.en.md)

## Назначение

Пример показывает уровни доступа и проверку допустимых значений для Holding Registers.

## Карта Modbus

| Адрес | Длина | Тип | Доступ | Смысл |
| --- | ---:| --- | --- | --- |
| `0` | 1 | `MB_TYPE_UINT16` | публичный | Код доступа |
| `1` | 1 | `MB_TYPE_UINT16` | уровень чтения и записи `1` | Защищенная настройка |

Код доступа `1234` поднимает уровень чтения и записи до `1`. Для защищенной
настройки дополнительно задан диапазон `0..1000`.

## Платформы

| Папка | Назначение |
| --- | --- |
| `PC` | Самопроверяемый сценарий с отказом доступа, записью кода и истечением уровня |
| `Arduino_AVR` | Та же карта для Arduino AVR |
| `Arduino_STM32` | Та же карта для Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.md) | C-каркас для проекта без Arduino |

## Что Читать До Примера

- [../../docs/ru/05-access-and-validation.md](../../docs/ru/05-access-and-validation.md)
- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/ru/04-data-types-and-callbacks.md)

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_03_access.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access_03_access.o
gcc -Wall -Wextra -std=c11 -Iexamples/03_access_control/PC -Isrc \
  -c examples/03_access_control/PC/pc_example_transport.c \
  -o build/pc_example_transport_03.o
g++ -Wall -Wextra -std=c++11 -Iexamples/03_access_control/PC -Isrc \
  examples/03_access_control/PC/access_control_pc.cpp \
  build/yambex_03_access.o build/mb_frame_03_access.o build/mb_map_03_access.o \
  build/mb_bit_pipeline_03_access.o build/mb_register_pipeline_03_access.o build/mb_access_03_access.o \
  build/pc_example_transport_03.o \
  -o build/03_access_control_pc
build/03_access_control_pc
```

## Ожидаемый Результат

Пример на компьютере должен завершиться строкой `OK`. До записи кода доступа защищенный
регистр не должен изменяться. После записи `1234` запись допустимого значения
проходит, а значение вне диапазона отклоняется.

## Примечания По Транспорту

В Arduino и STM32 вариантах UART-код демонстрирует место приема байтов,
границу кадра и вызов `mbProcessFrame(...)`. Пины, UART и время паузы между
байтами нужно подбирать под конкретную плату и скорость линии.

Код `1234` демонстрирует назначение уровня. Это не готовая аутентификация
изделия; её способ и правила задаёт приложение.
