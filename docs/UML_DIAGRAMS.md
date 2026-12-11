# UML-диаграммы обмена

[English](UML_DIAGRAMS.en.md)

Выберите схему по роли и операции. На диаграммах показан порядок вызовов. Необязательные функции приложения участвуют в обработке, если они включены и привязаны к экземпляру. Щёлкните изображение, чтобы открыть его в полном размере.

## Компоненты Slave

От полного кадра через карту к данным приложения и функции отправки.

[![Компоненты Slave](uml/svg/modbus_component_overview.svg)](uml/svg/modbus_component_overview.svg)

[Описание операции](ru/00-overview.md) · [Исходник PlantUML](uml/modbus_component_overview.puml)

## Успешное чтение RTU

Slave принимает FC03, читает значение и передаёт ответ транспорту. Признак MB_SEND_OK означает, что транспорт принял байты. Физическая передача может закончиться позднее.

[![Успешное чтение RTU](uml/svg/rtu_request_success_sequence.svg)](uml/svg/rtu_request_success_sequence.svg)

[Описание операции](ru/01-quick-start.md) · [Исходник PlantUML](uml/rtu_request_success_sequence.puml)

## Причины отказа RTU

Для адресного запроса различайте отсутствие ответа, исключение протокола и отказ общего допуска к записи. При широковещательном запросе Slave не отправляет ответ.

[![Причины отказа RTU](uml/svg/rtu_exception_sequence.svg)](uml/svg/rtu_exception_sequence.svg)

[Описание операции](error_codes.md) · [Исходник PlantUML](uml/rtu_exception_sequence.puml)

## Чтение регистров

После допуска ядро проверяет диапазон, получает значение по указателю или через функцию и формирует ответ.

[![Чтение регистров](uml/svg/register_read_activity.svg)](uml/svg/register_read_activity.svg)

[Описание операции](ru/03-register-model.md) · [Исходник PlantUML](uml/register_read_activity.puml)

## Выбор политики записи

DIRECT применяет значения по порядку. PREVALIDATE разделяет проверку и применение. BUFFERED переносит подготовленные значения в прямые поля после успешной подготовки.

[![Выбор политики записи](uml/svg/register_write_activity.svg)](uml/svg/register_write_activity.svg)

[Описание операции](ru/write-policies.md) · [Исходник PlantUML](uml/register_write_activity.puml)

## Завершение записи

После попытки отправки ядро вызывает обработчики затронутых диапазонов. Параметр success описывает результат записи.

[![Завершение записи](uml/svg/post_write_handlers_activity.svg)](uml/svg/post_write_handlers_activity.svg)

[Описание операции](ru/08-post-write-handlers.md) · [Исходник PlantUML](uml/post_write_handlers_activity.puml)

## Одновременная запись через два интерфейса

Первый порт удерживает MbWriteGuard до завершения обработки. Если второму порту не удалось получить допуск, адресный запрос получает исключение 0x06.

[![Одновременная запись через два интерфейса](uml/svg/WRITE_CALL_FLOW.svg)](uml/svg/WRITE_CALL_FLOW.svg)

[Описание операции](ru/02-integration-model.md) · [Исходник PlantUML](WRITE_CALL_FLOW.puml)

## Один запрос Master по RTU

Владелец линии сообщает об отправке и приёме, получает результат и освобождает его. Если ответ отсутствует, вызов mbMasterPoll позволяет ядру завершить запрос по истечении срока.

[![Один запрос Master по RTU](uml/svg/master_rtu_sequence.svg)](uml/svg/master_rtu_sequence.svg)

[Описание операции](MASTER_GUIDE_RU.md) · [Исходник PlantUML](uml/master_rtu_sequence.puml)

## Два кадра в потоке TCP

Один вызов чтения сокета может вернуть несколько кадров. Адаптер сохраняет остаток порции, передаёт первый запрос Slave и освобождает буфер сборщика перед обработкой второго запроса.

[![Два запроса FC03 за одно чтение сокета](uml/svg/tcp_receive_sequence.svg)](uml/svg/tcp_receive_sequence.svg)

[Описание операции](ru/tcp-integration.md) · [Исходник PlantUML](uml/tcp_receive_sequence.puml)
