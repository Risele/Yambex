# Binding tables and their sizes

[Русский](../../ru/technical/table-ref-macros.md)

`MbTableRefs` stores a typed pointer and the exact active entry count for each descriptor or rule table.
No sentinel entries are used.

## Arrays

Each Modbus category has one fixed-signature function. It binds the descriptor table and any optional
rule tables together:

```c
MbTableRefs refs = mbTableRefsInit();

mbTableRefsSetHoldingRegs(&refs,
                         MB_TABLE_ARRAY(hregs),
                         MB_TABLE_ARRAY(haccess),
                         MB_TABLE_ARRAY(hvalid));
```

`mbTableRefsSetHoldingRegs` is an ordinary `static inline` function with a fixed argument list.
`MB_TABLE_ARRAY(array)` supplies two arguments:

For example, the first call above expands to the equivalent of:

```c
hregs, (uint16_t)(sizeof(hregs) / sizeof(hregs[0]))
```

It passes seven arguments, `refs` followed by three `pointer, count` pairs.

## Pointers

Once an array has decayed to a pointer, its size is unavailable. Pass the pointer and the active entry
count explicitly:

```c
mbTableRefsSetHoldingRegs(&refs,
                         hreg_ptr, hreg_count,
                         NULL, 0u,
                         validation_ptr, validation_count);
```

`NULL, 0` indicates an absent table. `mbBuildMap(...)` rejects other inconsistent pointer/count pairs.

## Functions for the four table categories

The four functions are:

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

For an absent optional rule table, pass `NULL, 0u`. At run time, `mbBuildMap(...)` performs the main
checks of table contents and consistency between tables.

Helpers for individual rule tables, such as `mbTableRefsSetPostWriteHandlers(&refs, handlers)`, take an
array. For a pointer, use the `mbTableRefsSetPostWriteHandlersCount(...)` form. The functions that bind
the four categories have a different interface.
