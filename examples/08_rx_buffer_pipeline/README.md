# 08. Приёмный буфер

[English](README.en.md)

## Назначение

Пример показывает приемный слой перед Yambex:

- кадр лежит внутри большого линейного буфера;
- кадр лежит внутри кольцевого буфера и может разрываться концом массива;
- приложение само знает указатель на первый байт Modbus-кадра и длину кадра;
- по мере приема байтов приложение ведет `MbRtuStreamCheck`;
- после границы кадра приложение передает найденный участок в
  `mbProcessFrame(...)`.

## Карта Modbus

| Область | Адреса | Назначение |
| --- | --- | --- |
| Holding Registers | `0` | Температура в десятых долях градуса |

## Платформы

| Папка | Назначение |
| --- | --- |
| `PC` | Самопроверяемый сценарий приемного буфера |

## Что Уже Показано

Вариант на компьютере проверяет:

- полный корректный кадр;
- 4-байтный префикс поддержанной команды, который еще не является полным RTU-запросом;
- кадр для чужого адреса;
- кадр с поврежденным CRC;
- корректный кадр в кольцевом буфере, разорванный концом массива.

## Что Читать До Примера

- [../../docs/ru/02-integration-model.md](../../docs/ru/02-integration-model.md)
- [../../docs/ru/09-rtu-stream-check.md](../../docs/ru/09-rtu-stream-check.md)
- [../../docs/ru/practice/09-testing-and-diagnostics.md](../../docs/ru/practice/09-testing-and-diagnostics.md)

## Кольцевой Буфер

В примере используется одна универсальная функция. Если кадр лежит в кольце
непрерывно, она возвращает прямой указатель внутрь кольцевого буфера. Если кадр
разорван концом массива, поведение зависит от конфигурации.

Без `MB_FEATURE_FRAME_READER` транспортный код собирает временную линейную копию
и вызывает `mbProcessFrame(...)`. С `MB_FEATURE_FRAME_READER` транспортный код
передаёт функцию чтения в `mbProcessFrameFromReader(...)`, и разорванный кадр
обрабатывается без копии.

## Сборка на компьютере

Команды предназначены для Bash и выполняются из корня комплекта.

```sh
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/yambex.c -o build/yambex_08.o

gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_frame.c -o build/mb_frame_08.o

gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_map.c -o build/mb_map_08.o

gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_bit_pipeline.c -o build/mb_bit_pipeline_08.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_register_pipeline.c -o build/mb_register_pipeline_08.o
gcc -Wall -Wextra -std=c11 -Isrc \
  -c src/mb_access.c -o build/mb_access_08.o

gcc -Wall -Wextra -std=c11 -Iexamples/08_rx_buffer_pipeline/PC -Isrc \
  -c examples/08_rx_buffer_pipeline/PC/pc_example_transport.c \
  -o build/pc_example_transport_08.o

gcc -Wall -Wextra -std=c11 -Iexamples/08_rx_buffer_pipeline/PC -Isrc \
  -c examples/08_rx_buffer_pipeline/PC/rx_buffer_transport.c \
  -o build/rx_buffer_transport_08.o

g++ -Wall -Wextra -std=c++11 -Iexamples/08_rx_buffer_pipeline/PC -Isrc \
  examples/08_rx_buffer_pipeline/PC/rx_buffer_pipeline_pc.cpp \
  build/yambex_08.o build/mb_frame_08.o build/mb_map_08.o \
  build/mb_bit_pipeline_08.o build/mb_register_pipeline_08.o build/mb_access_08.o build/pc_example_transport_08.o \
  build/rx_buffer_transport_08.o -o build/08_rx_buffer_pipeline_pc

./build/08_rx_buffer_pipeline_pc
```

Ожидаемый итог: последняя строка `OK`.

## Ожидаемый Результат

Пример на компьютере должен обработать только корректные кадры для своего адреса. Для
4-байтного префикса поддержанной команды в выводе должна быть строка `stream=NOT_READY`.
Для разорванного кольцевого буфера в обычной сборке должна быть строка
`copied=1`; в сборке с `MB_FEATURE_FRAME_READER` - `copied=0`.
