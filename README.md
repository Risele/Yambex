# Yambex

**Yet Another ModBus (Extended)**

Embedded Modbus library for C and C++ firmware projects.

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![Language: C99](https://img.shields.io/badge/Language-C99-informational)
![Compatible with C++](https://img.shields.io/badge/Compatible%20with-C%2B%2B-informational)
![Modbus](https://img.shields.io/badge/Modbus-RTU%20%7C%20TCP-informational)
![Memory](https://img.shields.io/badge/Memory-No%20dynamic%20allocation-informational)

**[English](#english) · [Русский](#русский)**

## English

Yambex is an embedded C library for Modbus. A Slave maps registers and bits to application fields. A Master builds requests, validates replies, and reports the result to the application. Both roles can be used independently or together.

### Features

- **Roles:** Modbus Master and Slave.
- **Transports:** Modbus RTU and Modbus TCP.
- **Compatibility:** C99 and C++ public headers; Arduino integration files included.
- **Memory:** application-owned memory, without dynamic allocation in the core.
- **Integration:** UART, sockets, clock, and synchronization are provided by the firmware.
- **Built-in function codes:** `FC01`, `FC02`, `FC03`, `FC04`, `FC05`, `FC06`, `FC15`, `FC16`.

### Getting started

| Task | Where to start |
| --- | --- |
| Choose a role and understand addressing | [How the exchange works](docs/en/00-overview.md) |
| Expose a device variable for reading and writing | [First Slave reply](docs/en/01-quick-start.md) |
| Read registers from another device | [First Master request](docs/en/01-master-quick-start.md) |
| Find a chapter, setting, or exception code | [Documentation contents](docs/README.en.md) |
| Find an example for a specific task | [Examples by task](examples/README.en.md) |
| Check ranges, configuration limits, and custom functions | [Specification](docs/SPECIFICATION.en.md) |

### Repository structure

| Path | Description |
| --- | --- |
| [`src/`](src/) | Library sources and public headers |
| [`src/yambex.h`](src/yambex.h) | Slave public header |
| [`src/yambex_master.h`](src/yambex_master.h) | Master public header |
| [`docs/`](docs/) | Guides and references |
| [`examples/`](examples/) | Desktop examples and firmware templates |
| `library.properties`, `keywords.txt` | Arduino integration files |

### Offline documentation

Extract the entire library archive before opening the documentation.

| Format | File in the package root |
| --- | --- |
| HTML guide (browser) | `index.en.html` |
| Complete English guide (plain text) | `Yambex-1.0.0-en.txt` |
| Reference for language models | `llms.txt` |

### AI-assisted development

The full library archive includes a reference for language models. Open `llms.txt` and attach the relevant topic to your question in ChatGPT or a local Qwen chat. For Codex or Claude Code, open the extracted directory as a project.

### License

Distributed under the [MIT License](LICENSE).

---

## Русский

[English](#english) · **Русский**

Yambex — библиотека Modbus для встраиваемых систем на C. В роли Slave она связывает регистры и биты с полями приложения. В роли Master формирует запросы, проверяет ответы и сообщает приложению результат. Роли можно использовать отдельно или вместе.

### Возможности

- **Роли:** Modbus Master и Slave.
- **Протоколы:** Modbus RTU и Modbus TCP.
- **Совместимость:** публичные заголовки для C99 и C++; предусмотрены файлы интеграции с Arduino.
- **Память:** ядро использует память приложения без динамического выделения.
- **Интеграция:** UART, сокеты, часы и синхронизацию предоставляет прошивка.
- **Встроенные коды функций:** `FC01`, `FC02`, `FC03`, `FC04`, `FC05`, `FC06`, `FC15`, `FC16`.

### Начало работы

| Что вы хотите сделать | Куда перейти |
| --- | --- |
| Выбрать роль и понять адресацию | [Как устроен обмен](docs/ru/00-overview.md) |
| Открыть переменную устройства для чтения и записи | [Первый ответ Slave](docs/ru/01-quick-start.md) |
| Прочитать регистры другого прибора | [Первый запрос Master](docs/ru/01-master-quick-start.md) |
| Найти главу, параметр или код исключения | [Оглавление документации](docs/README.md) |
| Найти пример для конкретной задачи | [Примеры по задачам](examples/README.md) |
| Уточнить диапазоны, ограничения конфигурации и правила добавления команд | [Спецификация](docs/SPECIFICATION.md) |

### Структура репозитория

| Путь | Назначение |
| --- | --- |
| [`src/`](src/) | Исходники и публичные заголовки библиотеки |
| [`src/yambex.h`](src/yambex.h) | Публичный заголовок Slave |
| [`src/yambex_master.h`](src/yambex_master.h) | Публичный заголовок Master |
| [`docs/`](docs/) | Руководства и справочники |
| [`examples/`](examples/) | Программы для компьютера и заготовки для прошивки |
| `library.properties`, `keywords.txt` | Файлы интеграции с Arduino |

### Офлайн-документация

Перед открытием документации распакуйте архив библиотеки целиком.

| Формат | Файл в корне комплекта |
| --- | --- |
| HTML-руководство (для браузера) | `index.html` |
| Полное русское руководство (текстовый файл) | `Yambex-1.0.0-ru.txt` |
| Справочник для языковых моделей | `llms.txt` |

### Использование языковых моделей

В полном архиве библиотеки есть справочник для языковых моделей. Откройте `llms.txt`, выберите нужную тему и приложите её к вопросу в ChatGPT или локальном Qwen. Для Codex и Claude Code откройте распакованный каталог как проект.

### Лицензия

Библиотека распространяется под [лицензией MIT](LICENSE).

[К началу страницы](#yambex)
