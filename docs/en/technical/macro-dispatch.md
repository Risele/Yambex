# Table macro dispatch

[Русский](../../ru/technical/macro-dispatch.md)

## Purpose

This chapter explains how the public table macros `HREG(...)`, `IREG(...)`, `COIL(...)`, `DI(...)` and
their variants expand. Use it when reading the library headers or diagnosing a preprocessor error.

Before starting, see:

- [../03-register-model.md](../03-register-model.md)
- [../04-data-types-and-callbacks.md](../04-data-types-and-callbacks.md)

Relevant source files:

- [../../technical/MACRO_DISPATCH.md](../../technical/MACRO_DISPATCH.en.md)
- [../../../src/yambex/mb_register_item.h](../../../src/yambex/mb_register_item.h)
- [../../../src/yambex/mb_register_field.h](../../../src/yambex/mb_register_field.h)
- [../../../src/yambex/mb_field_types.h](../../../src/yambex/mb_field_types.h)
- [../../../src/yambex/mb_bit_field.h](../../../src/yambex/mb_bit_field.h)
- [../../../src/yambex/mb_table_repeat.h](../../../src/yambex/mb_table_repeat.h)
- [../../../src/yambex/mb_pp_repeat.h](../../../src/yambex/mb_pp_repeat.h)
- [../../../src/yambex/mb_bit_item.h](../../../src/yambex/mb_bit_item.h)

## What belongs to the API

In application code, use the short public macros:

- `HREG(...)`, `HREG_F(...)`, `IREG(...)`;
- `HREG_A(...)`, `HREG_A_FROM(...)`, `HREG_A_F(...)`, `HREG_A_F_FROM(...)`;
- `IREG_A(...)`, `IREG_A_FROM(...)`;
- `HREG_FIELD_A(...)`, `HREG_FIELD_A_FROM(...)`, `HREG_FIELD_A_F(...)`, `HREG_FIELD_A_F_FROM(...)`,
  `IREG_FIELD_A(...)`, `IREG_FIELD_A_FROM(...)`;
- `COIL(...)`, `COIL_F(...)`, `DI(...)`;
- `COIL_A(...)`, `COIL_A_FROM(...)`, `COIL_A_F(...)`, `COIL_A_F_FROM(...)`;
- `DI_A(...)`, `DI_A_FROM(...)`;
- `COIL_FIELD_A(...)`, `COIL_FIELD_A_FROM(...)`, `COIL_FIELD_A_F(...)`, `COIL_FIELD_A_F_FROM(...)`,
  `DI_FIELD_A(...)`, `DI_FIELD_A_FROM(...)`;
- `MB_TABLE_REPEAT(...)`, `MB_RULE_REPEAT(...)`, `MB_RANGE_REPEAT(...)`;
- `AREG(...)`, `ABIT(...)`, `VREG_*`, `VCOIL(...)`.

Internal names such as `MB_HREG_4`, `MB_HREG_6`, `MB_COIL_4`, `MB_COIL_INIT` and `MB_REG_PP_NARG` are
outside the public API. The C preprocessor uses them to select the correct table entry initializer.

## Why the macros use dispatch

One public macro can accept several argument lists.

For example, `HREG(...)`:

```c
HREG(addr, len, type, pointer)
HREG(addr, len, type, pointer, getter, setter)
```

For `HREG_F(...)`:

```c
HREG_F(addr, len, type, pointer, write_full)
HREG_F(addr, len, type, pointer, getter, setter, write_full)
```

C has no function overloading. The headers use the preprocessor to:

1. count the arguments
2. construct an internal macro name
3. invoke that macro
4. route every form to a common initializer.

## Counting arguments

The preprocessor does not calculate the count at run time. The macros append a sequence of numbers to
the supplied arguments and select one by position.

Simplified form:

```c
#define NARG_(a, b, c, d, n, ...) n
#define NARG(...) NARG_(__VA_ARGS__, 4, 3, 2, 1, 0)
```

For the call:

```c
NARG(x, y)
```

substitution yields:

```c
NARG_(x, y, 4, 3, 2, 1, 0)
```

Parameter `n` receives `2`. The selected argument gives the count without arithmetic.

## `COIL(...)` example

`COIL(...)` has two forms:

```c
COIL(addr, bit_count, bit_type, pointer)
COIL(addr, bit_count, bit_type, pointer, getter, setter)
```

The expansion works as follows:

```c
#define COIL(...) \
    MB_BIT_PP_CAT(MB_COIL_, MB_BIT_PP_NARG(__VA_ARGS__))(__VA_ARGS__)
```

For four arguments:

```c
COIL(0, 1, MB_BIT_TYPE_BOOL, &g_flag)
```

the preprocessor selects:

```c
MB_COIL_4(0, 1, MB_BIT_TYPE_BOOL, &g_flag)
```

It expands to the common initializer:

```c
MB_COIL_INIT(0, 1, MB_BIT_TYPE_BOOL, &g_flag, NULL, NULL, 0u)
```

With six arguments:

```c
COIL(0, 1, MB_BIT_TYPE_BOOL, &g_flag, read_flag, write_flag)
```

the preprocessor selects `MB_COIL_6(...)`, passing both the getter and setter to the same initializer.

## Incorrect argument count

For example:

```c
COIL(0, 1, MB_BIT_TYPE_BOOL, &g_flag, read_flag)
```

this call has five arguments. The preprocessor attempts to construct `MB_COIL_5(...)`. No five-argument
form exists. Specify either no callbacks or both callback arguments. Either callback can be `NULL`. The
compiler reports the error at the table declaration.

No runtime Yambex error is involved. Correct the macro invocation before building.

## Register macros

For Holding Registers:

| Public macro | Internal forms | Selected form |
| --- | --- | --- |
| `HREG(...)` | `MB_HREG_4`, `MB_HREG_6` | Pointer alone or pointer with getter and setter |
| `HREG_F(...)` | `MB_HREG_F_5`, `MB_HREG_F_7` | Same choices with `write_full` |

For Input Registers:

| Public macro | Internal forms | Selected form |
| --- | --- | --- |
| `IREG(...)` | `MB_IREG_4`, `MB_IREG_5` | Pointer alone or pointer with getter |

All these forms expand to `MB_HREG_INIT(...)` or `MB_IREG_INIT(...)`.

## Bit-area macros

For Coils:

| Public macro | Internal forms | Selected form |
| --- | --- | --- |
| `COIL(...)` | `MB_COIL_4`, `MB_COIL_6` | Pointer alone or pointer with getter and setter |
| `COIL_F(...)` | `MB_COIL_F_5`, `MB_COIL_F_7` | Same choices with `write_full` |

For Discrete Inputs:

| Public macro | Internal forms | Selected form |
| --- | --- | --- |
| `DI(...)` | `MB_DI_4`, `MB_DI_5` | Pointer alone or pointer with getter |

All these forms expand to `MB_COIL_INIT(...)` or `MB_DI_INIT(...)`.

## Array macros

Array macros take a fixed number of arguments:

```c
HREG_A(addr, type, array, count)
HREG_A_FROM(addr, type, array, first, count)
HREG_A_F(addr, type, array, count, write_full)
HREG_A_F_FROM(addr, type, array, first, count, write_full)
```

They use no argument-count dispatch. Instead, these macros:

- calculate the range in Modbus registers or bits
- check the array window at compile time where possible
- pass a pointer to the first element in the selected window
- call the common initializer.

`HREG_A(...)` and similar forms describe scalar arrays. Use `HREG_FIELD_A` / `IREG_FIELD_A` for
individual fields in an array of structures. For an array of complete application structures, use
callbacks.

The `_F` suffix in `HREG_F(...)`, `HREG_A_F(...)`, `COIL_F(...)` and `COIL_A_F(...)` passes the final
`write_full` argument into the descriptor. Storage and form selection stay the same. See the register
model guide for runtime behavior of this flag. For fixed-width register arrays, `HREG_A_F(..., 1)`
requires each affected element to be written in full. Other elements in the entry need not be written.

## Expanding fields of an array

The `HREG_FIELD_A` / `IREG_FIELD_A` family takes a fixed argument list and generates a variable number
of descriptors. `count` determines the repetition count. The number of arguments is fixed.

`MB_PP_REPEAT(count, macro, ...)` first expands `count`, then concatenates it with `MB_PP_REPEAT_`.
Header `mb_pp_repeat.h` contains forms for `1` through `256`. Each form splits the range roughly in half
and passes an offset to the next form. `MB_PP_REPEAT_1` emits one descriptor. `256` elements require
eight split levels. Expansion depth does not grow linearly with the entry count. Commas separate the
branches. For example, a six-element expansion passes indices `0` through `5` to the builder.

The builder calculates address `addr + index * MB_FIELD_TYPE_WORDS(type)` and pointer
`&array[first + index].field`, then calls the ordinary `MB_HREG_INIT` or `MB_IREG_INIT`. Each descriptor
spans one field. The C/C++ compiler handles structure layout. You do not need to calculate a byte
stride. The resulting descriptors use the ordinary table format, lookup and request processing.

`mb_field_types.h` declares Modbus width constants and C/C++ type aliases for built-in scalars and each
`YAMBEX_USER_TYPES` entry. Token concatenation uses the `MB_TYPE_*` name to select metadata. A numeric
ID or an expression cannot replace the name. For a compound field, `words` gives its Modbus width and
`sizeof(native_type)` gives its size in memory. The compatibility check compares the actual field type
with the registered type. Several catalog entries can use the same C/C++ type with different conversions
and widths. `MB_REG_TYPE_WORDS` continues to describe scalar arrays. The `HREG_A` / `IREG_A` forms are
unchanged.

The `256` limit applies explicitly. Expansion is finite. `count` must expand to an unsuffixed decimal
token without parentheses or arithmetic. For `0`, the diagnostic marker is
`MB_ERROR_TABLE_REPEAT_COUNT_MUST_BE_1_TO_256`. Other unsupported forms produce a preprocessing or
compilation error. The diagnostic text depends on the compiler. Expansion uses C99/C++11 facilities
without requiring `__VA_OPT__`. Internal names `MB_PP_*` and `MB_FIELD_*` are outside the public API.

See the [register model guide](../03-register-model.md#fields-in-an-array-of-structures) for type, range
and lifetime requirements and examples.

The bit forms `COIL_FIELD_A*` / `DI_FIELD_A*` use the same expansion. The builder in `mb_bit_field.h`
calculates the stride with `MB_BIT_TYPE_SCALAR_BITS` and passes the direct pointer to `MB_COIL_INIT` /
`MB_DI_INIT`. A `BOOL` field occupies one address. A mask occupies `8`, `16`, `32` or `64`. Field
checking uses the type detection facilities in `mb_register_field.h`.

## Repeating entries in other tables

`MB_TABLE_REPEAT` provides the same mechanism for an application macro whose first argument is `index`.
It does not inspect the generated entry type or validate its contents. For example, repeat
`MB_POST_HANDLER` with different context pointers or generate several adjacent data entries per device.

`MB_RULE_REPEAT` and `MB_RANGE_REPEAT` calculate each range start as `addr + index * step` and check the
end before narrowing. The first form calls the existing rule macro with the start, length and additional
arguments. The second passes only the start and length. Further `VREG_RANGE_*` forms, including boundary
modes and failure codes, use the same repetition implementation. The generated tables and rule
processing use their ordinary formats.

A call can emit up to `256` entries. Nested repetition is unsupported. An application macro supplied to
`MB_TABLE_REPEAT` must emit ordinary entries. It must not call `*_FIELD_A` or another repetition macro.
The C preprocessor restricts expansion of a macro that is already active. Enclose a comma inside an
argument in parentheses as for ordinary C macros. The public `VCHECK_*` macros already produce a
suitable expression.

[Requirements and examples for all tables](../05-access-and-validation.md#repeating-rule-entries).

## Callback fields and entry sizes

The following options add callback pointers to table entries:

- `MB_FEATURE_REG_CALLBACKS`;
- `MB_FEATURE_BIT_CALLBACKS`.

When an option is disabled, its members and initializer elements are omitted. The sizes of
`MbHoldingRegItem`, `MbInputRegItem`, `MbCoilItem` and `MbDiscreteInputItem` therefore depend on the
configuration.

Direct pointer forms remain available. Callback forms fail to compile when their feature is disabled. A
callback pointer must never be silently discarded.

## C and C++

Some value validation macros must work in both C and C++. C supports compound literals and designated
initializers. For some of these forms, C++ uses small inline functions.

The headers handle these language differences behind the same short public forms.

## Practical rule

Use the public macros when defining an application map. If a diagnostic names `MB_HREG_5`, `MB_COIL_5`
or a similar internal macro, check the number of arguments in the public call.

## Further reading

- [table-ref-macros.md](table-ref-macros.md) explains how to bind tables to `MbTableRefs`.
- [../03-register-model.md](../03-register-model.md) describes the table model for application code.
