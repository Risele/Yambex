#ifndef MB_PROTOCOL_H
#define MB_PROTOCOL_H
#include <stdint.h>
/* Built-in Modbus function codes supported by Yambex. */
#define MB_FC_READ_COILS                    0x01 //1
#define MB_FC_READ_DISCRETE_INPUTS          0x02 //2
#define MB_FC_READ_HOLDING_REGISTERS        0x03 //3
#define MB_FC_READ_INPUT_REGISTERS          0x04 //4
#define MB_FC_WRITE_SINGLE_COIL             0x05 //5
#define MB_FC_WRITE_SINGLE_REGISTER         0x06 //6
#define MB_FC_WRITE_MULTIPLE_COILS          0x0F //15
#define MB_FC_WRITE_MULTIPLE_REGISTERS      0x10 //16

/* Standard public function codes that are not handled by the built-in Yambex
 * table pipeline. They may be implemented through the optional generic custom
 * function API; defining their numeric names here does not enable support. */
#define MB_FC_READ_EXCEPTION_STATUS              0x07u /* 7 */
#define MB_FC_DIAGNOSTICS                        0x08u /* 8 */
#define MB_FC_GET_COMM_EVENT_COUNTER             0x0Bu /* 11 */
#define MB_FC_GET_COMM_EVENT_LOG                 0x0Cu /* 12 */
#define MB_FC_REPORT_SERVER_ID                   0x11u /* 17 */
#define MB_FC_READ_FILE_RECORD                   0x14u /* 20 */
#define MB_FC_WRITE_FILE_RECORD                  0x15u /* 21 */
#define MB_FC_MASK_WRITE_REGISTER                0x16u /* 22 */
#define MB_FC_READ_WRITE_MULTIPLE_REGISTERS      0x17u /* 23 */
#define MB_FC_READ_FIFO_QUEUE                    0x18u /* 24 */
#define MB_FC_ENCAPSULATED_INTERFACE_TRANSPORT   0x2Bu /* 43 */

/* Request function codes occupy the seven-bit range. Bit 7 is reserved for
 * exception responses. Pass a side-effect-free value to the predicate. */
#define MB_FC_REQUEST_MIN                    0x01u
#define MB_FC_REQUEST_MAX                    0x7Fu
#define MB_FC_IS_REQUEST(function_code_) \
    ((function_code_) >= MB_FC_REQUEST_MIN && \
     (function_code_) <= MB_FC_REQUEST_MAX)

/* User-defined function-code ranges from Modbus Application Protocol
 * Specification V1.1b3, section 5. Values are inclusive. Function codes
 * outside these ranges may still be standard public functions and may be
 * handled by the optional generic custom-function API. This predicate classifies
 * user-defined codes; it does not decide whether a handler may be registered.
 *
 * MB_FC_IS_USER_DEFINED() is an integer constant expression when its argument
 * is one. As with other function-like macros, pass a side-effect-free value.
 */
#define MB_FC_USER_DEFINED_RANGE_1_MIN       0x41u /* 65 */
#define MB_FC_USER_DEFINED_RANGE_1_MAX       0x48u /* 72 */
#define MB_FC_USER_DEFINED_RANGE_2_MIN       0x64u /* 100 */
#define MB_FC_USER_DEFINED_RANGE_2_MAX       0x6Eu /* 110 */

#define MB_FC_IS_USER_DEFINED(function_code_) \
    (((function_code_) >= MB_FC_USER_DEFINED_RANGE_1_MIN && \
      (function_code_) <= MB_FC_USER_DEFINED_RANGE_1_MAX) || \
     ((function_code_) >= MB_FC_USER_DEFINED_RANGE_2_MIN && \
      (function_code_) <= MB_FC_USER_DEFINED_RANGE_2_MAX))

#if (MB_FC_USER_DEFINED_RANGE_1_MIN != 65u) || \
    (MB_FC_USER_DEFINED_RANGE_1_MAX != 72u) || \
    (MB_FC_USER_DEFINED_RANGE_2_MIN != 100u) || \
    (MB_FC_USER_DEFINED_RANGE_2_MAX != 110u) || \
    (MB_FC_USER_DEFINED_RANGE_1_MIN > MB_FC_USER_DEFINED_RANGE_1_MAX) || \
    (MB_FC_USER_DEFINED_RANGE_1_MAX >= MB_FC_USER_DEFINED_RANGE_2_MIN) || \
    (MB_FC_USER_DEFINED_RANGE_2_MAX > MB_FC_REQUEST_MAX) || \
    (MB_FC_REQUEST_MIN != 1u) || (MB_FC_REQUEST_MAX != 127u)
#error "Invalid Modbus user-defined function-code ranges"
#endif

/* Modbus Exception Status Codes */
#define MB_STATUS_OK                            0x00 //0
#define MB_STATUS_ILLEGAL_FUNCTION              0x01 //1
#define MB_STATUS_ILLEGAL_DATA_ADDRESS          0x02 //2
#define MB_STATUS_ILLEGAL_DATA_VALUE            0x03 //3
#define MB_STATUS_SLAVE_DEVICE_FAILURE          0x04 //4
#define MB_STATUS_ACKNOWLEDGE                   0x05 //5
#define MB_STATUS_SLAVE_DEVICE_BUSY             0x06 //6

#define MB_STATUS_NEGATIVE_ACKNOWLEDGE           0x07 //7
#define MB_STATUS_MEMORY_PARITY_ERROR            0x08 //8
#define MB_STATUS_GATEWAY_PATH_UNAVAILABLE       0x0A //10
#define MB_STATUS_GATEWAY_TARGET_DEVICE_FAILED  0x0B //11


/* RTU Frame Constants */
#define MB_MIN_RTU_FRAME_SIZE           4   /* addr + fc + crc_lo + crc_hi */
#define MB_MAX_RTU_FRAME_SIZE           256 /* Modbus RTU maximum */
/* TCP Frame Constants */
#define MB_MIN_TCP_FRAME_SIZE           8   /* Minimum: MBAP(7) + function code(1) = 8 bytes */
#define MB_MAX_TCP_FRAME_SIZE           260 /* Maximum TCP ADU: MBAP(7) + max PDU(253) = 260 bytes */

/* Broadcast Slave Address */
#define MB_BROADCAST_ADDRESS            0
#define MB_SLAVE_ADDRESS_MIN            1
#define MB_SLAVE_ADDRESS_MAX            247

/* CRC Constants */
#define MB_CRC_SEED                     0xFFFF
#define MB_CRC_POLY                     0xA001

/* Protocol Modes */
#define MB_MODE_RTU                     0
#define MB_MODE_TCP                     1


#ifdef __cplusplus
extern "C" {
#endif
uint16_t mbCrcInit(void);
uint16_t mbCrcUpdate(uint16_t crc, uint8_t byte);
uint8_t mbRtuCrcIsComplete(uint16_t crc);
uint16_t mbCalculateCrc(const uint8_t* data, uint16_t length);
#ifdef __cplusplus
}
#endif
#endif
