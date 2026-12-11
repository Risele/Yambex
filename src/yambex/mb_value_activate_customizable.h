#pragma once

/* This helper is included by application-provided yambex_data_types.h files
 * after MbDataType and MbValue have been declared. Define
 * MB_DATA_TYPE_ACTIVATE_CUSTOM_CASES to add custom union members. */
static inline int mbDataTypeActivateValue(MbDataType type, MbValue* value, uint16_t word_count)
{
    if (!value) {
        return -1;
    }

    switch (type) {
        case MB_TYPE_UINT8: {
            uint8_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u8 = native;
            return 0;
        }
        case MB_TYPE_INT8: {
            int8_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i8 = native;
            return 0;
        }
#if (MB_LONGEST_TYPE_BYTES >= 2u)
        case MB_TYPE_UINT16: {
            uint16_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u16 = native;
            return 0;
        }
        case MB_TYPE_INT16: {
            int16_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i16 = native;
            return 0;
        }
#endif
#if (MB_LONGEST_TYPE_BYTES >= 4u)
        case MB_TYPE_UINT32: {
            uint32_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u32 = native;
            return 0;
        }
        case MB_TYPE_INT32: {
            int32_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i32 = native;
            return 0;
        }
        case MB_TYPE_FLOAT: {
            float native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->f32 = native;
            return 0;
        }
#endif
#if (MB_LONGEST_TYPE_BYTES >= 8u)
        case MB_TYPE_UINT64: {
            uint64_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->u64 = native;
            return 0;
        }
        case MB_TYPE_INT64: {
            int64_t native;
            memcpy(&native, (const uint8_t*)value, sizeof(native));
            value->i64 = native;
            return 0;
        }
#endif
        case MB_TYPE_STRING: {
            uint16_t byte_count = (uint16_t)(word_count * 2u);
            uint16_t i;
            if (word_count == 0u || byte_count > MB_LONGEST_TYPE_BYTES) {
                return -1;
            }
            for (i = 0u; i < byte_count; i++) {
                char native = ((const char*)(const void*)value)[i];
                value->str[i] = native;
            }
            return 0;
        }
#if defined(MB_DATA_TYPE_ACTIVATE_CUSTOM_CASES)
        MB_DATA_TYPE_ACTIVATE_CUSTOM_CASES
#endif
        default:
            return -1;
    }
}
