# 10. Готовые проекты генератора

[English](README.en.md)

Из корня комплекта

```sh
python examples/run.py 10-minimal 10-structured
```

В комплект входят два сохранённых проекта. Запускаются готовые исходники. Повторная генерация и работа GUI в эту проверку не входят.

| Проект | Описание | Исходники | Манифест |
| --- | --- | --- | --- |
| `10-minimal` | C, прямой доступ к регистрам | [main.c](minimal/main.c) · [карта](minimal/generated/generated_minimal_maps.c) | [JSON](minimal/project.json) |
| `10-structured` | C++, составная запись канала | [main.cpp](structured/main.cpp) · [тип](structured/native_types.h) · [карта](structured/generated/generated_structured_maps.cpp) | [JSON](structured/project.json) |

Сохранённые файлы в `generated` относятся к формату вывода 2. Манифесты ссылаются на схему полного дерева разработки. Генератор и схема не нужны для запуска готовых программ и не входят в этот архив. Проверка готовых программ не подтверждает воспроизводимость повторной генерации.

[Все примеры](../README.md)
