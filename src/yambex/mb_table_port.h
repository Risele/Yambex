/**
 * @file mb_table_port.h
 * @brief Portability layer for register table storage and access.
 *
 * Abstracts platform-specific differences:
 * - AVR (PROGMEM/Flash) vs Cortex-M3 (flat address space)
 * - RAM vs Flash/ROM storage selection
 * - Compiler-specific flash memory access (GCC, IAR)
 *
 * USAGE:
 *   Define switch before including this header:
 *   - MB_TABLE_IN_RAM: Store tables in RAM (undefined = Flash/ROM)
 *
 * Provides:
 *   - MB_TABLE_PRE / MB_TABLE_POST: Declaration qualifiers for table placement
 *   - MB_CONST_TABLE: Convenience table declaration shorthand
 *   - MB_TABLE_READ(dst, table, idx): Safe macro to read single table element
 */

#ifndef MB_TABLE_PORT_H
#define MB_TABLE_PORT_H

#include <stdint.h>
#include <string.h>

/* ========================================================================
 * SECTION 1: Platform Detection
 * ======================================================================== */

#if defined(__AVR__)
#define MB_ON_AVR 1
#else
#define MB_ON_AVR 0
#endif

/* ========================================================================
 * SECTION 2: Table Storage Qualifier & Read Abstraction
 * ======================================================================== */

/**
 * Case A: Tables stored in RAM
 * ==============================
 * Direct access via normal pointers. Simple initialization from Flash
 * or compile-time constants is handled by the build system.
 *
 * This mode is useful for:
 * - Cortex-M3 with abundant RAM
 * - Small register maps
 * - Simplified debugging
 * - Changing map at runtime
 */
#ifdef MB_TABLE_IN_RAM

#define MB_TABLE_PRE
#define MB_TABLE_POST
#define MB_TABLE_READ(dst, table, idx) \
    do { (dst) = (table)[(idx)]; } while (0)

#else  /* Tables in Flash/ROM (default) */

/**
 * Case B: Tables stored in Flash/ROM
 * ===================================
 */

#if MB_ON_AVR

/**
 * AVR GCC / Clang with PROGMEM
 * =============================
 * ATmega328, ATmega2560, etc.
 * Program memory accessed via avr/pgmspace.h helpers.
 */

#include <avr/pgmspace.h>

#define MB_TABLE_PRE const
#define MB_TABLE_POST PROGMEM

/**
 * MB_TABLE_READ(dst, table, idx)
 *
 * Safely reads one element from a PROGMEM table.
 * Uses memcpy_P() to copy sizeof(dst) bytes from program memory.
 *
 * IMPORTANT: (dst) must be an lvalue with defined size!
 * Correct:   MbHoldingRegItem item; MB_TABLE_READ(item, g_regs, 0);
 * Wrong:     MbHoldingRegItem* ptr; MB_TABLE_READ(*ptr, ...);  (unsafe)
 */
#define MB_TABLE_READ(dst, table, idx) \
    do { memcpy_P(&(dst), &((table)[(idx)]), sizeof(dst)); } while (0)

#else  /* Non-AVR: Cortex-M3, x86, etc. */

/**
 * Non-AVR Platforms (Cortex-M3, x86, etc.)
 * =========================================
 * Flash memory has flat address space (mapped to CPU address space).
 * No special access penalties; direct pointer dereference works.
 */

#define MB_TABLE_PRE const
#define MB_TABLE_POST

/**
 * Simplified read for non-AVR (direct dereference).
 * Added memcpy for consistency with AVR implementation and to
 * prevent compiler optimizations that assume no side effects.
 */
#define MB_TABLE_READ(dst, table, idx) \
    do { (dst) = (table)[(idx)]; } while (0)

#endif  /* #if MB_ON_AVR */

#endif  /* #ifdef MB_TABLE_IN_RAM */

/* ========================================================================
 * SECTION 3: Consistency Checks
 * ======================================================================== */

/**
 * Verify MB_TABLE_PRE/MB_TABLE_POST are defined.
 */
#ifndef MB_TABLE_PRE
#error "MB_TABLE_PRE must be defined by platform detection above"
#endif

#ifndef MB_TABLE_POST
#error "MB_TABLE_POST must be defined by platform detection above"
#endif

/* Convenience shorthand for table declarations. */
#define MB_CONST_TABLE MB_TABLE_PRE MB_TABLE_POST


/* Counted descriptor array; use static MB_TABLE(Type, name) = { ... }; */
#if defined(__cplusplus) && __cplusplus >= 201103L && !MB_ON_AVR && !defined(MB_TABLE_IN_RAM)
#define MB_MAP_USE_CONSTEXPR 1
#define MB_TABLE(type, name) constexpr type name[] MB_TABLE_POST
#else
#define MB_MAP_USE_CONSTEXPR 0
#define MB_TABLE(type, name) MB_TABLE_PRE type name[] MB_TABLE_POST
#endif

#endif  /* MB_TABLE_PORT_H */
