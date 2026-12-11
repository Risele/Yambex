# 04. Функции чтения и записи

[English](README.en.md)

## Назначение

Пример показывает функции регистров:

- функция чтения получает значение из пользовательского `ctx`;
- функция записи проверяет значение и применяет его только на этапе применения;
- при ошибке функция записи возвращает исключение Modbus.

## Карта Modbus

| Адрес | Длина | Тип | Смысл |
| --- | ---:| --- | --- |
| `0` | 1 | `MB_TYPE_UINT16` | Измерение, читается через функцию чтения |
| `1` | 1 | `MB_TYPE_UINT16` | Уставка, пишется через функцию записи |

Функция записи принимает значения `0..1000`. Значение больше `1000` отклоняется.

## Платформы

| Папка | Назначение |
| --- | --- |
| `PC` | Самопроверяемый сценарий функций чтения и записи |
| `Arduino_AVR` | Та же карта для Arduino AVR |
| `Arduino_STM32` | Та же карта для Arduino STM32 |
| [STM32_bare_metal](STM32_bare_metal/README.md) | C-каркас для проекта без Arduino |

## Что Читать До Примера

- [../../docs/ru/04-data-types-and-callbacks.md](../../docs/ru/04-data-types-and-callbacks.md)
- [../../docs/ru/05-access-and-validation.md](../../docs/ru/05-access-and-validation.md)

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```bash
mkdir -p build
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c \
  -o build/yambex_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c \
  -o build/mb_frame_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c \
  -o build/mb_map_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c \
  -o build/mb_bit_pipeline_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c \
  -o build/mb_register_pipeline_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c \
  -o build/mb_access_04_callbacks.o
gcc -Wall -Wextra -std=c11 -Iexamples/04_callbacks/PC -Isrc \
  -c examples/04_callbacks/PC/pc_example_transport.c \
  -o build/pc_example_transport_04.o
g++ -Wall -Wextra -std=c++11 -Iexamples/04_callbacks/PC -Isrc \
  examples/04_callbacks/PC/callbacks_pc.cpp \
  build/yambex_04_callbacks.o build/mb_frame_04_callbacks.o build/mb_map_04_callbacks.o \
  build/mb_bit_pipeline_04_callbacks.o build/mb_register_pipeline_04_callbacks.o build/mb_access_04_callbacks.o \
  build/pc_example_transport_04.o \
  -o build/04_callbacks_pc
build/04_callbacks_pc
```

## Ожидаемый Результат

Пример на компьютере должен завершиться строкой `OK`. В выводе видно, что функция чтения была
вызвана при чтении, функция записи прошла проверку и применение для допустимой записи,
а недопустимое значение было отклонено.

## Примечания По Транспорту

В Arduino и STM32 вариантах UART-код демонстрирует место приема байтов,
границу кадра и вызов `mbProcessFrame(...)`. Пины, UART и время паузы между
байтами нужно подбирать под конкретную плату и скорость линии.
