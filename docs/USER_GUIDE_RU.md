# Маршруты чтения

[English](USER_GUIDE_EN.md)

## Первое подключение Slave

Прочитайте [введение](ru/00-overview.md) и выполните [первый обмен](ru/01-quick-start.md). После контрольного чтения 250 опишите [карту изделия](ru/03-register-model.md), выберите [прямой доступ или функции приложения](CONTEXT_GUIDE_RU.md) и [политику записи](ru/write-policies.md). Затем подключите [общие данные](ru/02-integration-model.md) и адаптер для [RTU](ru/09-rtu-stream-check.md) или [TCP](ru/tcp-integration.md).

## Первое подключение Master

После [введения](ru/00-overview.md) выполните [запрос FC03](ru/01-master-quick-start.md). Прочитав 15 регистров, разберите [цикл операции](MASTER_GUIDE_RU.md) и выберите [конфигурацию изделия](ru/master-configuration.md). Для переноса ответа в структуру приложения откройте [публикацию полей](MASTER_FIELDS_RU.md) и [пример 13](../examples/13_master_fields/README.md).

## Разбор отказа

Если второй порт получил `0x06` при записи, найдите код в [таблице исключений](error_codes.md). Проверьте владельца общего допуска по [модели интеграции](ru/02-integration-model.md), затем пройдите проверку по [наблюдаемому признаку](ru/practice/09-testing-and-diagnostics.md). Для других вопросов используйте [оглавление](README.md).
