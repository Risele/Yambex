/**
 * @file mb_register_tables.h
 * @brief Reference-only example register descriptor tables.
 *
 * This header is intentionally stored outside `src/` because it demonstrates
 * table definitions for tests/examples and is not part of the shipped library
 * API.
 */

#ifndef MB_REGISTER_TABLES_H
#define MB_REGISTER_TABLES_H

#include <stdint.h>

#include "yambex/mb_bit_item.h"
#include "yambex/mb_register_item.h"
#include "yambex/mb_register_map.h"
#include "yambex/mb_table_port.h"

/* ========================================================================
 * SECTION 1: Application Data Storage (in RAM)
 * ======================================================================== */

/**
 * Example register storage
 * All register data is stored in RAM; descriptor value_ptr pointers reference these.
 */

/* Example 1: Simple 16-bit unsigned integer */
static uint16_t example_counter = 0;

/* Example 2: Signed 32-bit integer (2 x 16-bit Modbus registers) */
static int32_t example_temperature = 2500;  /* 25.00 °C in units of 0.01 */

/* Example 3: IEEE 754 single-precision float (2 x 16-bit Modbus registers) */
static float example_voltage = 12.5f;

/* Example 4: Boolean/coil state */
static uint8_t example_enabled = 1;

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
static uint8_t example_should_save_settings = 0u;
static uint8_t example_should_refresh_outputs = 0u;

#define POST_SAVE_SETTINGS   MB_POST_MASK(0u)
#define POST_REFRESH_OUTPUTS MB_POST_MASK(1u)
#endif

/* ========================================================================
 * SECTION 2: Demonstration of Getter/Setter Callbacks
 * ======================================================================== */

static int example_temperature_getter(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;
    (void)words;
    out->i32 = example_temperature;
    return 0;  /* success */
}

static int example_voltage_getter(uint16_t base_addr, uint16_t offset, MbValue* out, uint16_t words, void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;
    (void)words;
    out->f32 = example_voltage;
    return 0;  /* success */
}

static int example_voltage_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words, uint8_t is_validation_pass, void* ctx)
{
    (void)base_addr;
    (void)offset;
    (void)ctx;
    (void)words;
    if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
        return 0;
    }
    example_voltage = in->f32;
    return 0;  /* success */
}

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
/* Single-owner example. Concurrent producers and the save worker must protect
 * BOTH flag set and take-and-clear (mutex/critical section/atomic exchange).
 * PREVALIDATE is two passes inside ONE request, not a multi-request commit.
 */
static void markSettingsDirty(bool success, void* ctx)
{
    uint8_t* flag = (uint8_t*)ctx;

    if (success && flag) {
        *flag = 1u;
    }
}

static void scheduleOutputRefresh(bool success, void* ctx)
{
    uint8_t* flag = (uint8_t*)ctx;

    if (success && flag) {
        *flag = 1u;
    }
}
#endif

/* ========================================================================
 * SECTION 3: Example Register Tables
 * ======================================================================== */

/**
 * g_example_regs - Example holding register table
 *
 * HREG()/HREG_F() describe holding-register storage/callback/write-full metadata:
 *   - HREG(addr, len, type, value_ptr)
 *   - HREG(addr, len, type, value_ptr, get, set)
 *   - HREG_F(addr, len, type, value_ptr, write_full)
 *   - HREG_F(addr, len, type, value_ptr, get, set, write_full)
 *
 * Register access and validation are described separately with
 * MbRegAccessRule[] / MbRegValidationRule[].
 *
 * NOTE: This table uses MB_TABLE_PRE/MB_TABLE_POST which expand to:
 *   - non-AVR ROM mode: "const ... (no post qualifier)"
 *   - AVR ROM mode: "const ... PROGMEM"
 *   - RAM mode: no const/progmem qualifiers
 */
MB_TABLE(MbHoldingRegItem, g_example_regs) = {
    /*
     * Register 40001: Counter (uint16)
     *   - Address: 40001
     *   - Type: 16-bit unsigned
     *   - Data: &example_counter
     *   - No callbacks (direct read/write)
     *   - Access is supplied by g_example_reg_access
     *   - Write full only: off
     */
    HREG(40001, 1, MB_TYPE_UINT16, &example_counter),

    /*
     * Register 40002: Temperature (int32)
     *   - Address: 40002
     *   - Type: 32-bit signed (occupies 2 x 16-bit Modbus registers)
     *   - Data: &example_temperature
     *   - Getter callback for read
     *   - No setter
     *   - Access is supplied by g_example_reg_access
     *   - Write full only: off
     */
    HREG(40003, 2, MB_TYPE_INT32, &example_temperature, example_temperature_getter, NULL),

    /*
     * Register 40005: Voltage (float)
     *   - Address: 40005
     *   - Type: IEEE 754 float (occupies 2 x 16-bit Modbus registers)
     *   - Data: &example_voltage
     *   - Both getter and setter callbacks
     *   - Access is supplied by g_example_reg_access
     *   - Write full only: on
     */
    HREG_F(40007, 2, MB_TYPE_FLOAT, &example_voltage, example_voltage_getter, example_voltage_setter, 1),

    /*
     * Register 40009: Enabled flag (boolean)
     *   - Address: 40009
     *   - Type: 8-bit boolean
     *   - Data: &example_enabled
     *   - No callbacks
     *   - Access is supplied by g_example_reg_access
     *   - Write full only: off
     */
    HREG(40010, 1, MB_TYPE_UINT8, &example_enabled),
};

MB_TABLE(MbRegAccessRule, g_example_reg_access) = {
    AREG(40001, 1, 2, RO),
    AREG(40003, 2, 1, 0),
    AREG(40007, 2, 2, 2),
    AREG(40010, 1, 1, 2),
};

MB_TABLE(MbRegValidationRule, g_example_reg_validations) = {
    VREG_RANGE_U(40001, 1, 0u, 1000u),
    VREG_RANGE_F(40007, 2, 0.0f, 24.0f),
};

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_TABLE(MbPostWriteHandlerItem, g_example_post_handlers) = {
    MB_POST_HANDLER(markSettingsDirty, &example_should_save_settings),       /* POST_SAVE_SETTINGS */
    MB_POST_HANDLER(scheduleOutputRefresh, &example_should_refresh_outputs), /* POST_REFRESH_OUTPUTS */
};

MB_TABLE(MbRegPostWriteRule, g_example_reg_post_writes) = {
    MB_REG_POST_WRITE(40007, 2, POST_SAVE_SETTINGS | POST_REFRESH_OUTPUTS),
};
#endif

#if defined(MB_FEATURE_BIT_CALLBACKS)
MB_TABLE(MbCoilItem, g_example_coils) = {
    COIL(0u, 1u, MB_BIT_TYPE_BOOL, &example_enabled),
};

#if defined(MB_FEATURE_POST_WRITE_HOOKS)
MB_TABLE(MbCoilPostWriteRule, g_example_coil_post_writes) = {
    MB_COIL_POST_WRITE(0u, 1u, POST_REFRESH_OUTPUTS),
};
#endif
#endif

/**
 * Number of entries in g_example_regs table
 */
#define EXAMPLE_REGS_COUNT \
    ((sizeof(g_example_regs) / sizeof(g_example_regs[0])) - 1u)

/* ========================================================================
 * SECTION 4: Table Metadata
 * ======================================================================== */

/**
 * g_table_info - Metadata for g_example_regs
 *
 * Note: min_addr and max_addr are hard-coded for this example.
 *       In production, these should be computed automatically.
 */
static const MbTableInfo g_table_info = {
    .items = g_example_regs,
    .count = (uint16_t)EXAMPLE_REGS_COUNT,
    .min_addr = 40001,
    .max_addr = 40010,
};

#endif  /* MB_REGISTER_TABLES_H */
