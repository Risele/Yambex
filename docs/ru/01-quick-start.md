# Первый ответ Slave по RTU

[English](../en/01-quick-start.md)

Соберите пример 01 на компьютере. Программа сама передаст запрос в библиотеку, получит ответ в памяти и распечатает кадры. Для запуска нужны Bash, GCC и G++ с поддержкой C++11. Откройте оболочку в корне комплекта, рядом с `src` и `examples`. Пример использует штатный профиль библиотеки.

## Как устроен пример

Устройство с адресом 1 предоставляет температуру в Holding Registers. Первая строка карты связывает адрес 0 с переменной в десятых долях градуса. Вторая занимает адреса 1 и 2 и содержит значение типа `float`.

```c
static uint16_t g_temperature_tenths_c = 235u;
static float g_temperature_c = 23.5f;
static MB_TABLE_PRE MbHoldingRegItem g_holdings[] MB_TABLE_POST = {
    HREG(0u, 1u, MB_TYPE_UINT16, &g_temperature_tenths_c),
    HREG(1u, 2u, MB_TYPE_FLOAT, &g_temperature_c),
};
```

1. Создайте `MbBase`, карту `MbTableMap` и отдельный выходной массив. В примере ёмкость массива составляет 96 байт.
2. Передайте адрес 1, выходной массив и функцию отправки `capture_send` в `mbInit`. Для своего изделия проверьте, что функция вернула 0. В примере функция отправки копирует байты ответа в `g_response` и возвращает `MB_SEND_OK`.

```c
MbBase mb;
if (mbInit(&mb, 1u, g_tx, (uint16_t)sizeof(g_tx),
           capture_send, NULL, NULL) != 0) {
    return 1;
}
```

3. Подключите строки к экземпляру. Вызов `mbBuildAndBindMap` проверяет таблицу и строит карту. Обрабатывайте запросы после успешного возврата.

```c
MbTableRefs refs = mbTableRefsInit();
mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0u, NULL, 0u);
if (mbBuildAndBindMap(&mb, &g_map, &refs) != 0) {
    return 1;
}
```

4. Передайте полный входной кадр с контрольной суммой в `mbProcessFrame(&mb, frame, len)`. В примере это делает `pcExampleRunRequest`. Входной массив остаётся доступным до возврата. Карта, таблица, данные и выходной массив нужны всё время работы экземпляра.

## Соберите и запустите программу

В командах перечислены шесть модулей ядра Slave, файл транспорта примера и основной файл C++. Заголовки подкаталога `src/yambex` должны быть доступны вместе с `src/yambex.h`.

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

## Проверьте ответ

Для первого запроса проследите ветвь «прямая строка карты». В примере ядро читает температуру по указателю и передаёт ответ в `capture_send`.

[![От запроса FC03 до получения ответа RTU](../uml/svg/rtu_request_success_sequence.svg)](../uml/svg/rtu_request_success_sequence.svg)

| Шаг | Что передаёт программа | Что должно получиться |
| --- | --- | --- |
| 1 | FC03, адрес 0, количество 3 | В ответе после `01 03 06` первые два байта данных равны `00 EB` (235). Следующие четыре байта относятся к `float`. |
| 2 | FC06, адрес 0, значение `00 FA` | Устройство возвращает адрес и записанное значение. |
| 3 | FC03, адрес 0, количество 1 | Полный ответ `01 03 02 00 FA 38 07`. Программа печатает `temperature_tenths_c=250` и возвращает 0. |

Если программа сообщает об ошибке построения карты, проверьте ширину строк и порядок адресов. Если запрос обработан, но на линии изделия нет ответа, проверьте результат функции отправки и время жизни её буфера. В примере отправка заканчивается копированием в память. В прошивке за передачу отвечает адаптер линии.

[Исходник примера 01](../../examples/01_minimal_registers/PC/minimal_registers_pc.cpp) · [Карта данных изделия](03-register-model.md) · [Интеграция в прошивку](02-integration-model.md)

[Диаграмма «Успешное чтение RTU»](../UML_DIAGRAMS.md#успешное-чтение-rtu).
