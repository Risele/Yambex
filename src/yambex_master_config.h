#ifndef YAMBEX_MASTER_DEFAULT_CONFIG_H
#define YAMBEX_MASTER_DEFAULT_CONFIG_H
#define YAMBEX_MASTER_DEFAULT_CONFIG_INCLUDED
/* Master-only defaults. Presence switches: define empty to enable.
 * All master features are disabled by default. Common types/CRC and the
 * independent executor remain in yambex_config.h.
 */
/* Optional master role: independent of slave categories/transports. */
/* #define MB_FEATURE_MASTER */
/* #define MB_FEATURE_MASTER_RTU */
/* #define MB_FEATURE_MASTER_TCP */
/* #define MB_FEATURE_MASTER_GROUPS */
/* #define MB_FEATURE_MASTER_CUSTOM_FUNCTIONS */
/* #define MB_FEATURE_MASTER_STATS */
/* #define MB_FEATURE_MASTER_POLL */
/* #define MB_FEATURE_MASTER_DISCOVERY */
/* #define MB_MASTER_DISABLE_FC01 */
/* #define MB_MASTER_DISABLE_FC02 */
/* #define MB_MASTER_DISABLE_FC03 */
/* #define MB_MASTER_DISABLE_FC04 */
/* #define MB_MASTER_DISABLE_FC05 */
/* #define MB_MASTER_DISABLE_FC06 */
/* #define MB_MASTER_DISABLE_FC15 */
/* #define MB_MASTER_DISABLE_FC16 */

/* Default: const descriptions, on AVR PROGMEM in the lower 64 KiB of Flash.
 * Define to place master tables in RAM instead (no const/PROGMEM qualifiers).
 * Independent of MB_TABLE_IN_RAM (slave). Never modify active descriptions.
 */
/* #define MB_MASTER_TABLE_IN_RAM */
/* Independent response processing; groups include it automatically. */
/* #define MB_FEATURE_MASTER_FIELDS */
/* #define MB_FEATURE_MASTER_ACCESS_BINDING */
/* #define MB_FEATURE_MASTER_PUBLISH_HOOK */
/* #define MB_FEATURE_MASTER_STATIC_PLANS */
/* #define MB_MASTER_DISABLE_PLAN_BUILDER */
/* Optional numeric type allowlist; bits and raw bytes remain independent.
 * #define YAMBEX_MASTER_TYPES(X) X(MB_TYPE_INT16)
 */
#endif
