# 06. Битовые области

[English](README.en.md)

## Назначение

Пример показывает две модели Coils и Discrete Inputs:

- массив boolean-значений, где один байт хранит один Modbus-бит;
- битовую маску, где один `uint8_t` хранит восемь Modbus-битов.

Дополнительно пример показывает правила доступа для Coils и проверку
допустимого значения перед записью.

## Карта Modbus

| Область | Адреса | Назначение |
| --- | --- | --- |
| Coils | `0..3` | Массив `uint8_t`, один элемент на один Modbus-бит |
| Coils | `8..15` | Одна битовая маска `uint8_t` |
| Coils | `20` | Защищенная запись, нужен уровень записи `1` |
| Discrete Inputs | `0..3` | Массив `uint8_t`, один элемент на один Modbus-бит |
| Discrete Inputs | `8..15` | Одна битовая маска `uint8_t` |

## Платформы

| Папка | Назначение |
| --- | --- |
| `PC` | Самопроверяемый сценарий чтения и записи битов |
| `Arduino_AVR` | Пример для Arduino Uno/Nano и `NeoSWSerial` |
| `Arduino_STM32` | Пример для Blue Pill на STM32F103C8T6 через `Serial1` |
| [STM32_bare_metal](STM32_bare_metal/README.md) | Чистый C-каркас для встраивания в прошивку |

## Что Читать До Примера

- [../../docs/ru/03-register-model.md](../../docs/ru/03-register-model.md)
- [../../docs/ru/05-access-and-validation.md](../../docs/ru/05-access-and-validation.md)
- [../../docs/ru/07-platforms.md](../../docs/ru/07-platforms.md)

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```sh
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c -o build/yambex_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c -o build/mb_frame_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c -o build/mb_map_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_06.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c -o build/mb_access_06.o
gcc -Wall -Wextra -std=c11 -Iexamples/06_coils_bits/PC -Isrc \
  -c examples/06_coils_bits/PC/pc_example_transport.c \
  -o build/pc_example_transport_06.o
g++ -Wall -Wextra -std=c++11 -Iexamples/06_coils_bits/PC -Isrc \
  examples/06_coils_bits/PC/coils_bits_pc.cpp \
  build/yambex_06.o build/mb_frame_06.o build/mb_map_06.o \
  build/mb_bit_pipeline_06.o build/mb_register_pipeline_06.o build/mb_access_06.o build/pc_example_transport_06.o \
  -o build/06_coils_bits_pc
./build/06_coils_bits_pc
```

Ожидаемый итог: последняя строка `OK`.

## Ожидаемый Результат

Пример на компьютере читает массив логических значений, битовую маску и Discrete Inputs. Запись
защищенного Coil сначала отклоняется из-за доступа, затем из-за проверки
допустимости, а после разрешения проходит.

## Примечания По Транспорту

В Arduino и STM32 вариантах UART-код демонстрирует место приема байтов,
границу кадра и вызов `mbProcessFrame(...)`. Пины, UART и время паузы между
байтами нужно подбирать под конкретную плату и скорость линии.
