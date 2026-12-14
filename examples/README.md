# Примеры Yambex

[English](README.en.md)

**Начните с задачи.** Для первого ответа Slave выберите 01, для массива структур без функций — 15, для произвольного формата данных — 07 или `types`, для опроса двух приборов — 11. Пример 13 показывает обратную задачу — как Master публикует результат в поля приложения.

## Запуск на ПК

Из корня комплекта с Python 3.10+ и GCC/G++ в PATH выполните

```sh
python examples/run.py --list
python examples/run.py 15 fields bits types
python examples/run.py 11 11-async poll coexist
python examples/run.py
```

Последняя команда собирает и запускает все 30 сценариев. [Скрипт](run.py) использует временный каталог, раздельные настройки сборки и код возврата программы. Команды не открывают COM-порты и сетевые соединения. ID в таблицах — аргументы скрипта. В колонке «Код» открывается исходник. Файлы в `tests/core` содержат исполняемые проверки с ожидаемыми значениями. Перед переносом на плату замените имитацию транспорта и синхронизации драйверами приложения.

## Карта устройства и обмен Slave

| ID | Что изучить | Код | Что проверить |
| --- | --- | --- | --- |
| `01` | [Два регистра температуры](01_minimal_registers/README.md) | [minimal_registers_pc.cpp](01_minimal_registers/PC/minimal_registers_pc.cpp) | FC06 → FC03, результат 250 |
| `02` | [Числа, строки и структура](02_datatypes/README.md) | [datatypes_pc.cpp](02_datatypes/PC/datatypes_pc.cpp) | После записи давление равно 1200 |
| `03` | [Уровни доступа](03_access_control/README.md) | [access_control_pc.cpp](03_access_control/PC/access_control_pc.cpp) | Запись до и после разрешения, сброс уровня по таймеру |
| `04` | [Функции приложения](04_callbacks/README.md) | [callbacks_pc.cpp](04_callbacks/PC/callbacks_pc.cpp) | Разрешённая уставка и отказ при недопустимой |
| `05` | [Строковые поля](05_strings/README.md) | [strings_pc.cpp](05_strings/PC/strings_pc.cpp) | Прямая запись имени, метка через функцию |
| `06` | [Биты и маски](06_coils_bits/README.md) | [coils_bits_pc.cpp](06_coils_bits/PC/coils_bits_pc.cpp) | FC01, FC02, защита записи, маска 0x35 |
| `08` | [Сборка RTU](08_rx_buffer_pipeline/README.md) | [rx_buffer_pipeline_pc.cpp](08_rx_buffer_pipeline/PC/rx_buffer_pipeline_pc.cpp) | Неполный кадр, CRC, чужой адрес и переход через край кольцевого буфера |
| `09` | [Пользовательские команды](09_custom_function_codes/README.md) | [custom_functions.c](09_custom_function_codes/template/custom_functions.c) | Исполняемый тест шаблона FC65 и подмножества FC20 |
| `12` | [Постоянная карта](12_static_map/README.md) | [main.c](12_static_map/main.c) | Сборка ядра C и таблиц C++11 |
| `14` | [X-macro](14_xmacro/README.md) | [main.c](14_xmacro/main.c) | Поля и правила из одного списка, адрес 65535 |

## Структуры, массивы и генерация

| ID | Что изучить | Код | Что проверить |
| --- | --- | --- | --- |
| `15` | [Карта из README](15_channel_map/README.md) | [main.c](15_channel_map/main.c) | Три канала, два порога, окно массива, четыре адресных пространства |
| `07` | [Структуры через функции](07_struct_array_callbacks/README.md) | [structure_array_callbacks_pc.cpp](07_struct_array_callbacks/PC/structure_array_callbacks_pc.cpp) | Частичная запись влажности, базовый адрес 300 и смещение 7 |
| `fields` | [Поля массива](../tests/core/test_field_arrays.c) | [test_field_arrays.c](../tests/core/test_field_arrays.c) | Сравнение с ручной таблицей, окна и адрес 65535 |
| `bits` | [Повторяющиеся правила](../tests/core/test_bit_fields_and_repeated_rules.c) | [test_bit_fields_and_repeated_rules.c](../tests/core/test_bit_fields_and_repeated_rules.c) | Битовые поля, доступ, проверка, постобработка и рассылка |
| `types` | [Собственный тип](../tests/core/test_user_field_arrays.c) | [test_user_field_arrays.c](../tests/core/test_user_field_arrays.c) | Одна структура, форматы из 4 и 5 регистров |
| `10-minimal` | [Готовая карта C](10_project_generator/README.md) | [main.c](10_project_generator/minimal/main.c) | Инициализация и обмен для простой карты |
| `10-structured` | [Готовая карта C++](10_project_generator/README.md) | [main.cpp](10_project_generator/structured/main.cpp) | Идентификатор, температура, влажность и счётчик |

## Master, планирование и совместная работа

| ID | Что изучить | Код | Что проверить |
| --- | --- | --- | --- |
| `11` | [Две линии](11_master_integration/README.md) | [main.c](11_master_integration/main.c) | Общий профиль, два устройства, публикация по частям и целиком |
| `11-async` | [Асинхронная очередь](11_master_integration/README.md) | [async_line.c](11_master_integration/async_line.c) | Заполненная очередь, отмена, срок и восстановление |
| `13` | [Публикация 15 полей](13_master_fields/README.md) | [main.c](13_master_fields/main.c) | FC03 с адреса 999, одна публикация после снятия блокировки |
| `master` | [Одиночный запрос](../tests/core/test_master.c) | [test_master.c](../tests/core/test_master.c) | RTU, TCP, тайм-аут, отмена и исключения |
| `groups` | [Группы полей](../tests/core/test_master_groups.c) | [test_master_groups.c](../tests/core/test_master_groups.c) | Прямые указатели, мьютекс и преобразование типов |
| `poll` | [Планировщик](../tests/core/test_master_services.c) | [test_master_services.c](../tests/core/test_master_services.c) | Повторное подключение, планирование и поиск устройств |
| `coexist` | [Master и Slave](../tests/core/test_master_coexist.c) | [test_master_coexist.c](../tests/core/test_master_coexist.c) | Совместная работа RTU/TCP и ответ Busy |

## Транспорт, синхронизация и дополнительные программы

| ID | Что изучить | Код | Что проверить |
| --- | --- | --- | --- |
| `framer` | [Разбор MBAP](../tests/core/test_tcp_framer.c) | [test_tcp_framer.c](../tests/core/test_tcp_framer.c) | Проверка границ TCP-кадра |
| `tcp` | [Сборка TCP](reference/README.md) | [test_reference_integration.c](../tests/core/test_reference_integration.c) | Фрагменты, неверная длина и полный запрос |
| `sync` | [Блокировка данных](reference/README.md) | [test_sync_patterns.c](../tests/core/test_sync_patterns.c) | Защита общей памяти и снимок значений |
| `pc-multi_instance` | [Два экземпляра](pc/README.md) | [multi_instance_pc.cpp](pc/multi_instance_pc.cpp) | Один общий регистр и независимые контексты |
| `pc-minimal_datatypes` | [Смешанная карта](pc/README.md) | [minimal_datatypes_pc.cpp](pc/minimal_datatypes_pc.cpp) | Типы, доступ, строки и функции |
| `pc-structure_array_callbacks` | [Массив каналов](pc/README.md) | [structure_array_callbacks_pc.cpp](pc/structure_array_callbacks_pc.cpp) | Чтение двух записей, частичное обновление одной |

## Платы и заготовки интеграции

Для 01–07 доступны три варианта помимо ПК. Ссылки открывают конкретный скетч или исходник. Для сборки сохраните соседние файлы и проверьте настройки проекта. На этой ревизии испытания на платах отложены.

| Пример | Arduino AVR | Arduino STM32 | STM32 без ОС |
| --- | --- | --- | --- |
| 01 | [Arduino_AVR.ino](01_minimal_registers/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](01_minimal_registers/Arduino_STM32/Arduino_STM32.ino) | [minimal_registers_stm32.c](01_minimal_registers/STM32_bare_metal/minimal_registers_stm32.c) |
| 02 | [Arduino_AVR.ino](02_datatypes/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](02_datatypes/Arduino_STM32/Arduino_STM32.ino) | [datatypes_stm32.c](02_datatypes/STM32_bare_metal/datatypes_stm32.c) |
| 03 | [Arduino_AVR.ino](03_access_control/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](03_access_control/Arduino_STM32/Arduino_STM32.ino) | [access_control_stm32.c](03_access_control/STM32_bare_metal/access_control_stm32.c) |
| 04 | [Arduino_AVR.ino](04_callbacks/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](04_callbacks/Arduino_STM32/Arduino_STM32.ino) | [callbacks_stm32.c](04_callbacks/STM32_bare_metal/callbacks_stm32.c) |
| 05 | [Arduino_AVR.ino](05_strings/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](05_strings/Arduino_STM32/Arduino_STM32.ino) | [strings_stm32.c](05_strings/STM32_bare_metal/strings_stm32.c) |
| 06 | [Arduino_AVR.ino](06_coils_bits/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](06_coils_bits/Arduino_STM32/Arduino_STM32.ino) | [coils_bits_stm32.c](06_coils_bits/STM32_bare_metal/coils_bits_stm32.c) |
| 07 | [Arduino_AVR.ino](07_struct_array_callbacks/Arduino_AVR/Arduino_AVR.ino) | [Arduino_STM32.ino](07_struct_array_callbacks/Arduino_STM32/Arduino_STM32.ino) | [structure_array_callbacks_stm32.c](07_struct_array_callbacks/STM32_bare_metal/structure_array_callbacks_stm32.c) |

- [Arduino](arduino/README.md) — два отдельных скетча и [проверка сборки STM32](arduino/stm32_compile_smoke/stm32_compile_smoke.ino). Для AVR проверьте зависимость NeoSWSerial.
- [Каркас микроконтроллера](mcu/mcu_example.c) · [Профили сборки](profiles/README.md) · [Мьютекс FreeRTOS](reference/mb_freertos_mutex.c) · [Блокировка диапазона](reference/mb_range_mutex.c).
- [Исполнитель FreeRTOS](11_master_integration/freertos_line.c) · [Master и Slave на разных линиях](11_master_integration/coexist.c) · [FC03 прибора](11_master_integration/rid_single.c) · [Приём TCP](11_master_integration/tcp_receive.c).
- [FC65 на C](09_custom_function_codes/custom_function_codes.c) · [FC65 на C++](09_custom_function_codes/custom_function_codes.cpp) · [Шаблон FC20 и FC65](09_custom_function_codes/template/custom_functions.h).
- [Границы проведённых проверок](../docs/ru/technical/measurements.md) · [Полный перечень файлов](inventory.csv) · [Основное описание](../README.md#русский).
