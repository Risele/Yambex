# Привязка Таблиц И Их Размеров

[English](../../en/technical/table-ref-macros.md)

`MbTableRefs` хранит типизированный указатель и точное число активных строк для
каждой таблицы описаний или правил. Служебных строк конца нет.

## Массивы

Для каждой Modbus-категории есть одна функция с фиксированной
сигнатурой. Она сразу привязывает таблицу описаний и её
необязательные таблицы правил:

```c
MbTableRefs refs = mbTableRefsInit();

mbTableRefsSetHoldingRegs(&refs,
                         MB_TABLE_ARRAY(hregs),
                         MB_TABLE_ARRAY(haccess),
                         MB_TABLE_ARRAY(hvalid));
```

`mbTableRefsSetHoldingRegs` — обычная `static inline`-функция, а не
перегружаемый макрос. `MB_TABLE_ARRAY(array)` — только короткая
запись двух аргументов:

Например, первый вызов выше раскрывается препроцессором по
смыслу в:

```c
hregs, (uint16_t)(sizeof(hregs) / sizeof(hregs[0]))
```

Поэтому вызов выше передаёт функции семь обычных аргументов:
`refs`, а затем три пары `pointer, count`.

## Указатели

После преобразования массива в указатель его размер уже неизвестен.
В этом случае передайте указатель и число активных строк напрямую:

```c
mbTableRefsSetHoldingRegs(&refs,
                         hreg_ptr, hreg_count,
                         NULL, 0u,
                         validation_ptr, validation_count);
```

`NULL, 0` означает отсутствующую таблицу. `mbBuildMap(...)` отклоняет
остальные несогласованные пары указатель/число строк.

## Функции Для Четырёх Категорий

Полный набор выглядит так:

```c
mbTableRefsSetHoldingRegs(&refs,
                         MB_TABLE_ARRAY(hregs),
                         MB_TABLE_ARRAY(haccess),
                         MB_TABLE_ARRAY(hvalid));
mbTableRefsSetInputRegs(&refs, MB_TABLE_ARRAY(iregs), MB_TABLE_ARRAY(iaccess));
mbTableRefsSetCoils(&refs,
                   MB_TABLE_ARRAY(coils),
                   MB_TABLE_ARRAY(caccess),
                   MB_TABLE_ARRAY(cvalid));
mbTableRefsSetDiscreteInputs(&refs, MB_TABLE_ARRAY(di), MB_TABLE_ARRAY(diaccess));
```

Если необязательной таблицы правил нет, на её месте укажите `NULL, 0u`.
`mbBuildMap(...)` остаётся основной проверкой при выполнении содержимого
и взаимной согласованности таблиц.

Вспомогательные макросы для отдельных таблиц правил, например
`mbTableRefsSetPostWriteHandlers(&refs, handlers)`, принимают массив.
Для указателя используйте форму `mbTableRefsSetPostWriteHandlersCount(...)`.
Не путайте эти макросы с функциями подключения четырёх категорий.
