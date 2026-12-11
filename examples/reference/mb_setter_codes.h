/**
 * @file mb_setter_codes.h (Examples and Documentation)
 * @brief Comprehensive examples for MbSetter and MbBitSetter callbacks.
 *
 * This file demonstrates how to use the standard setter return codes defined in the core library.
 * All setter implementations should adhere to the conventions shown here.
 *
 * **Core Definitions** (from src/yambex/mb_register_item.h):
 * - `MB_SETTER_OK` (0) - Setter completed successfully
 * - `MB_SETTER_ERROR` - Generic error (maps through MB_SETTER_VALIDATION_ERROR_CODE)
 * - `MB_SETTER_EXC_ILLEGAL_DATA_VALUE` - Explicitly request Modbus exception 0x03
 * - `MB_SETTER_EXC_SLAVE_DEVICE_FAILURE` - Explicitly request Modbus exception 0x04
 */

#ifndef MB_SETTER_CODES_EXAMPLES_H
#define MB_SETTER_CODES_EXAMPLES_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup SetterUsageExamples Setter Implementation Examples
 * @{
 *
 * All setters (MbSetter, MbBitSetter) must return standard codes.
 * The core framework uses these return values to:
 *  1. Determine if validation/execution succeeded
 *  2. Build appropriate Modbus error responses
 *  3. Log callback events
 *  4. Maintain error statistics
 *
 * Return conventions:
 * - 0 (MB_SETTER_OK) = success, value is valid and applied
 * - MB_SETTER_ERROR (or other nonzero) = failure, value was rejected or cannot be applied
 * - MB_SETTER_EXC_ILLEGAL_DATA_VALUE = failure with explicit 0x03
 * - MB_SETTER_EXC_SLAVE_DEVICE_FAILURE = failure with explicit 0x04
 *
 * Two-phase behavior (with MB_WRITE_POLICY_PREVALIDATE):
 * - Phase 1 (is_validation_pass=1): Validate WITHOUT side effects, return error if invalid
 * - Phase 2 (is_validation_pass=0): Apply value to storage/hardware only, return error if write fails
 * - If Phase 1 returns error, Phase 2 is NOT called
 *
 * Use MB_SETTER_SHOULD_VALIDATE(is_validation_pass) for value checks and
 * MB_SETTER_SHOULD_APPLY(is_validation_pass) for side effects. When
 * MB_WRITE_POLICY_DIRECT is selected, both macros are true during the single
 * setter call, so the setter validates and applies in one pass.
 */

/*
 * **Example 1: Simple validation setter for a register**
 *
 * Validates that a register value is within acceptable range.
 * Demonstrates proper phase handling and error reporting.
 *
 * @code
 * #include "yambex/mb_register_item.h"
 *
 * int my_register_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words,
 *                        uint8_t is_validation_pass, void* ctx) {
 *     HardwareManager* hw = (HardwareManager*)ctx;
 *
 *     if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
 *         // Value must be in range [100, 1000]
 *         if (in->u16 < 100u || in->u16 > 1000u) {
 *             return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;  // Out of range
 *         }
 *     }
 *
 *     if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
 *         return MB_SETTER_OK;
 *     }
 *
 *     // Execution: apply only
 *     if (hardware_write(hw, base_addr, in->u16) < 0) {
 *         return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;  // I/O error
 *     }
 *
 *     return MB_SETTER_OK;
 * }
 * @endcode
 */

/*
 * **Example 2: BOOL bit setter**
 *
 * Demonstrates BOOL type handling. BOOL callbacks are called per Modbus bit,
 * with bit_count == 1 and the value in MbBitValue.bit.
 *
 * @code
 * #include "yambex/mb_register_item.h"
 *
 * int my_bit_setter(uint16_t base_addr, uint16_t offset, const MbBitValue* in, uint16_t bit_count,
 *                   uint8_t is_validation_pass, void* ctx) {
 *     SystemState* state = (SystemState*)ctx;
 *
 *     if (!state || !in || bit_count != 1) {
 *         return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
 *     }
 *
 *     if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
 *         if ((uint16_t)(base_addr + offset) == FLAG_LOCKED_ADDR && in->bit) {
 *             return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
 *         }
 *     }
 *
 *     if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
 *         return MB_SETTER_OK;
 *     }
 *
 *     // Execution: apply only
 *     if (in->bit) {
 *         if (hardware_set_flag(state, (uint16_t)(base_addr + offset)) < 0) {
 *             return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
 *         }
 *     } else {
 *         if (hardware_clear_flag(state, (uint16_t)(base_addr + offset)) < 0) {
 *             return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
 *         }
 *     }
 *
 *     return MB_SETTER_OK;
 * }
 * @endcode
 */

/*
 * **Example 3: Setter framework template (copy and customize)**
 *
 * Complete template showing validation and application logic.
 * Use this as a starting point for your own setter implementations.
 *
 * @code
 * #include "yambex/mb_register_item.h"
 *
 * int my_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t len,
 *               uint8_t is_validation_pass, void* ctx) {
 *     UserContext* user_ctx = (UserContext*)ctx;
 *
 *     // ===== VALIDATION LOGIC =====
 *     // Runs on the validation pass. With MB_WRITE_POLICY_DIRECT,
 *     // it also runs before apply in the single setter call.
 *
 *     if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
 *         // Example: Validate length
 *         if (len != 2u) {
 *             return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;  // Unexpected length
 *         }
 *
 *         // Example: Validate range
 *         if (in->u16 > 10000u) {
 *             return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;  // Out of range
 *         }
 *     }
 *
 *     if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
 *         return MB_SETTER_OK;
 *     }
 *
 *     // ===== APPLICATION LOGIC =====
 *     // Apply only; do not repeat validation checks here.
 *     if (apply_value_to_hardware(user_ctx, (uint16_t)(base_addr + offset), in->u16) < 0) {
 *         return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
 *     }
 *
 *     return MB_SETTER_OK;
 * }
 * @endcode
 */

/*
 * **Example 4: Multi-word register setter**
 *
 * Handles setters for registers that span multiple Modbus words.
 * Shows how to extract and validate multi-word values.
 *
 * @code
 * #include "yambex/mb_register_item.h"
 *
 * int my_uint32_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words,
 *                       uint8_t is_validation_pass, void* ctx) {
 *     AppState* app = (AppState*)ctx;
 *     (void)words;  // We expect 2 words for uint32
 *
 *     if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
 *         if (in->u32 > MAXIMUM_ALLOWED_VALUE) {
 *             return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
 *         }
 *     }
 *
 *     if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
 *         return MB_SETTER_OK;
 *     }
 *
 *     // Execution: apply only
 *     app->my_32bit_register = in->u32;
 *     return MB_SETTER_OK;
 * }
 * @endcode
 */

/*
 * **Example 5: Error-reporting setter with logging**
 *
 * Demonstrates how to log errors and provide detailed feedback.
 * Shows integration with optional logging subsystem.
 *
 * @code
 * #include "yambex/mb_register_item.h"
 * #include "yambex/mb_log.h"  // Optional, if MB_LOG_ENABLE is defined
 *
 * int my_logged_setter(uint16_t base_addr, uint16_t offset, const MbValue* in, uint16_t words,
 *                       uint8_t is_validation_pass, void* ctx) {
 *     DeviceState* device = (DeviceState*)ctx;
 *     (void)words;
 *
 *     if (MB_SETTER_SHOULD_VALIDATE(is_validation_pass)) {
 *         if (in->u16 < MIN_VALUE || in->u16 > MAX_VALUE) {
 *             #ifdef MB_LOG_ENABLE
 *                 MB_LOG("Registry %u: value %u out of range [%u, %u]",
 *                        base_addr, in->u16, MIN_VALUE, MAX_VALUE);
 *             #endif
 *             return MB_SETTER_EXC_ILLEGAL_DATA_VALUE;
 *         }
 *     }
 *
 *     if (!MB_SETTER_SHOULD_APPLY(is_validation_pass)) {
 *         return MB_SETTER_OK;
 *     }
 *
 *     // Execution: apply only
 *     if (configure_device_parameter(device, base_addr, in->u16) != 0) {
 *         #ifdef MB_LOG_ENABLE
 *             MB_LOG("Registry %u: failed to configure device", base_addr);
 *         #endif
 *         return MB_SETTER_EXC_SLAVE_DEVICE_FAILURE;
 *     }
 *
 *     #ifdef MB_LOG_ENABLE
 *         MB_LOG("Registry %u: set to %u", base_addr, in->u16);
 *     #endif
 *     return MB_SETTER_OK;
 * }
 * @endcode
 */

/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif /* MB_SETTER_CODES_EXAMPLES_H */
