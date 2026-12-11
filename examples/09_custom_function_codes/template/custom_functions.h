#ifndef YAMBEX_EXAMPLE_CUSTOM_FUNCTIONS_H
#define YAMBEX_EXAMPLE_CUSTOM_FUNCTIONS_H

#include "yambex.h"

#if defined(MB_FEATURE_CUSTOM_FUNCTIONS)

/* Bind the example FC20 and FC65 handlers to one MbBase. */
int8_t exampleCustomFunctionsBind(MbBase* mb);

/* Application storage hook used by the FC20 example.
 * Return MB_STATUS_OK and fill value, or return a Modbus exception code.
 * Replace the example implementation in custom_functions.c with access to
 * your Flash, EEPROM, filesystem or other application storage. */
uint8_t exampleReadFileWord(uint16_t file_number,
                            uint16_t record_number,
                            uint16_t word_offset,
                            uint16_t* value);

#endif /* MB_FEATURE_CUSTOM_FUNCTIONS */

#endif /* YAMBEX_EXAMPLE_CUSTOM_FUNCTIONS_H */
