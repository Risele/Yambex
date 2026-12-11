/*
 * Access and service-state runtime: public access-level API, timeout
 * accounting, and optional service-state control.
 */

#include "yambex.h"
#include "yambex/mb_internal.h"
#include "yambex/mb_log.h"

#if MB_LOG_COMPILE_INFO && defined(MB_FEATURE_ACCESS_CONTROL)
static uint8_t mb_access_is_tcp_mode(const MbBase* mb)
{
#if !defined(MB_ENABLE_TCP)
    (void)mb;
    return 0u;
#else
    return (mb && mb->protocol_mode == MB_MODE_TCP) ? 1u : 0u;
#endif
}

static uint8_t mb_access_current_slave_or_unit(const MbBase* mb)
{
    if (!mb) {
        return 0u;
    }
#if defined(MB_ENABLE_TCP)
    if (mb_access_is_tcp_mode(mb)) {
        return mb->tcp_unit_id;
    }
#endif
    return mb->slave_address;
}

static void mb_log_access_level_change(MbBase* mb,
                                       uint16_t access_kind,
                                       MbAccessLevel old_level,
                                       MbAccessLevel new_level)
{
    MB_LOG_EVT(MB_LOG_LVL_INFO,
               MB_EVT_ACCESS_LEVEL_CHANGED,
               mb_access_is_tcp_mode(mb) ? MB_MODE_TCP : MB_MODE_RTU,
               MB_LOG_DIR_INTERNAL,
               mb_access_current_slave_or_unit(mb),
               0u,
               access_kind,
               0u,
               NULL,
               0u,
               (uint32_t)old_level,
               (uint32_t)new_level);
}
#else
#define mb_log_access_level_change(...) MB_LOG_NOOP(__VA_ARGS__)
#endif

#if defined(MB_FEATURE_SERVICE_STATE)
static uint8_t mb_service_state_is_valid(MbServiceState state)
{
    return (uint8_t)((state == MB_SERVICE_STATE_NORMAL ||
                      state == MB_SERVICE_STATE_ACKNOWLEDGE ||
                      state == MB_SERVICE_STATE_BUSY) ? 1u : 0u);
}

int8_t mbSetServiceState(MbBase* mb, MbServiceState state)
{
    if (!mb || !mb_service_state_is_valid(state)) {
        return -1;
    }

    mb->service_state = state;
    return 0;
}

MbServiceState mbGetServiceState(const MbBase* mb)
{
    if (!mb) {
        return MB_SERVICE_STATE_NORMAL;
    }

    return mb->service_state;
}
#endif

/*
 * ============================================================================
 * ACCESS CONTROL STATE (optional)
 * ============================================================================
 */

#if defined(MB_FEATURE_ACCESS_CONTROL) || defined(MB_FEATURE_ACCESS_TIMEOUT)
/**
 * @brief Clamps requested access level to supported range.
 * @param level Access level value.
 * @return Access level clamped to supported range.
 */
static MbAccessLevel mb_clamp_access_level(MbAccessLevel level)
{
    if (level > (MbAccessLevel)MB_ACCESS_LEVEL_MAX) {
        return (MbAccessLevel)MB_ACCESS_LEVEL_MAX;
    }
    return level;
}
#endif

#if defined(MB_FEATURE_ACCESS_TIMEOUT)
/**
 * @brief Maps access level to timeout-counter index with clamping.
 * @param level Access level value.
 * @return Clamped timeout counter index for the requested access level.
 */
static uint8_t mb_timeout_counter_index(MbAccessLevel level)
{
    uint8_t last_index = (uint8_t)(MB_ACCESS_LEVEL_TIMEOUT_COUNTERS - 1u);
    return (level > last_index) ? last_index : level;
}
#endif

#if defined(MB_FEATURE_ACCESS_TIMEOUT)
/**
 * @brief Reloads remaining read-access timeout for current level.
 * @param mb Pointer to Modbus instance context.
 */
void mb_refresh_read_access_timeout(MbBase* mb)
{
    uint8_t level_index;

    if (!mb) {
        return;
    }
    if (mb->read_access_level > 0u) {
        level_index = mb_timeout_counter_index(mb->read_access_level);
        mb->read_access_timeout_remaining = mb->read_access_timeout_by_level[level_index];
    } else {
        mb->read_access_timeout_remaining = 0u;
    }
}
#endif

#if defined(MB_FEATURE_ACCESS_TIMEOUT)
/**
 * @brief Reloads remaining write-access timeout for current level.
 * @param mb Pointer to Modbus instance context.
 */
void mb_refresh_write_access_timeout(MbBase* mb)
{
    uint8_t level_index;

    if (!mb) {
        return;
    }
    if (mb->write_access_level > 0u) {
        level_index = mb_timeout_counter_index(mb->write_access_level);
        mb->write_access_timeout_remaining = mb->write_access_timeout_by_level[level_index];
    } else {
        mb->write_access_timeout_remaining = 0u;
    }
}
#endif

#if defined(MB_FEATURE_ACCESS_TIMEOUT)
static MbAccessLevel mb_timeout_expired_level(MbAccessLevel level)
{
#if defined(MB_ACCESS_TIMEOUT_EXPIRE_STEP_DOWN)
    if (level > 0u) {
        return (MbAccessLevel)(level - 1u);
    }
#else
    (void)level;
#endif
    return 0u;
}
#endif

/**
 * @brief Sets current global read access level with clamping.
 * @param mb Pointer to Modbus instance context.
 * @param level Access level value.
 */
void mbSetReadAccessLevel(MbBase* mb, MbAccessLevel level)
{
#if defined(MB_FEATURE_ACCESS_CONTROL)
    MbAccessLevel old_level;
    MbAccessLevel new_level;

    if (!mb) {
        return;
    }
    old_level = mb->read_access_level;
    new_level = mb_clamp_access_level(level);
    mb->read_access_level = new_level;
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    mb_refresh_read_access_timeout(mb);
#endif
    if (old_level != new_level) {
        mb_log_access_level_change(mb, 0u, old_level, new_level);
    }
#else
    (void)mb;
    (void)level;
#endif
}

/**
 * @brief Returns current global read access level.
 * @param mb Pointer to Modbus instance context.
 * @return current global read access level.
 */
MbAccessLevel mbGetReadAccessLevel(MbBase* mb)
{
#if defined(MB_FEATURE_ACCESS_CONTROL)
    if (!mb) {
        return 0u;
    }
    return mb->read_access_level;
#else
    (void)mb;
    return 0u;
#endif
}

/**
 * @brief Sets current global write access level with clamping.
 * @param mb Pointer to Modbus instance context.
 * @param level Access level value.
 */
void mbSetWriteAccessLevel(MbBase* mb, MbAccessLevel level)
{
#if defined(MB_FEATURE_ACCESS_CONTROL)
    MbAccessLevel old_level;
    MbAccessLevel new_level;

    if (!mb) {
        return;
    }
    old_level = mb->write_access_level;
    new_level = mb_clamp_access_level(level);
    mb->write_access_level = new_level;
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    mb_refresh_write_access_timeout(mb);
#endif
    if (old_level != new_level) {
        mb_log_access_level_change(mb, 1u, old_level, new_level);
    }
#else
    (void)mb;
    (void)level;
#endif
}

/**
 * @brief Returns current global write access level.
 * @param mb Pointer to Modbus instance context.
 * @return current global write access level.
 */
MbAccessLevel mbGetWriteAccessLevel(MbBase* mb)
{
#if defined(MB_FEATURE_ACCESS_CONTROL)
    if (!mb) {
        return 0u;
    }
    return mb->write_access_level;
#else
    (void)mb;
    return 0u;
#endif
}

/**
 * @brief Configures read-access timeout duration for a level.
 * @param mb Pointer to Modbus instance context.
 * @param level Access level value.
 * @param ticks Timeout value in scheduler ticks.
 */
void mbSetReadAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks)
{
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    uint8_t level_index;

    if (!mb) {
        return;
    }
    level_index = mb_timeout_counter_index(mb_clamp_access_level(level));
    mb->read_access_timeout_by_level[level_index] = ticks;
    if (mb_timeout_counter_index(mb->read_access_level) == level_index) {
        mb_refresh_read_access_timeout(mb);
    }
#else
    (void)mb;
    (void)level;
    (void)ticks;
#endif
}

/**
 * @brief Configures write-access timeout duration for a level.
 * @param mb Pointer to Modbus instance context.
 * @param level Access level value.
 * @param ticks Timeout value in scheduler ticks.
 */
void mbSetWriteAccessTimeoutForLevel(MbBase* mb, MbAccessLevel level, uint16_t ticks)
{
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    uint8_t level_index;

    if (!mb) {
        return;
    }
    level_index = mb_timeout_counter_index(mb_clamp_access_level(level));
    mb->write_access_timeout_by_level[level_index] = ticks;
    if (mb_timeout_counter_index(mb->write_access_level) == level_index) {
        mb_refresh_write_access_timeout(mb);
    }
#else
    (void)mb;
    (void)level;
    (void)ticks;
#endif
}

/**
 * @brief Returns remaining read-access timeout ticks.
 * @param mb Pointer to Modbus instance context.
 * @return remaining read-access timeout ticks.
 */
uint16_t mbGetReadAccessTimeoutRemaining(MbBase* mb)
{
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    if (!mb) {
        return 0u;
    }
    return mb->read_access_timeout_remaining;
#else
    (void)mb;
    return 0u;
#endif
}

/**
 * @brief Returns remaining write-access timeout ticks.
 * @param mb Pointer to Modbus instance context.
 * @return remaining write-access timeout ticks.
 */
uint16_t mbGetWriteAccessTimeoutRemaining(MbBase* mb)
{
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    if (!mb) {
        return 0u;
    }
    return mb->write_access_timeout_remaining;
#else
    (void)mb;
    return 0u;
#endif
}

/**
 * @brief Decrements the active read/write timeout counters and expires each side independently.
 *
 * The timeout runtime state is intentionally flat, not stacked:
 * - only the current read access level contributes to `read_access_timeout_remaining`
 * - only the current write access level contributes to `write_access_timeout_remaining`
 * - `*_timeout_by_level[]` stores configured durations, not simultaneous per-level countdowns
 * - changing a runtime access level reloads that side from the configured duration table
 * - levels above the configured counter array clamp to the last slot via `mb_timeout_counter_index(...)`
 * - `MB_ACCESS_TIMEOUT_INFINITE == 0u` means the active side never expires
 *
 * When a side-specific counter reaches zero, only that side changes.
 * The expiry action is selected at compile time:
 * - DROP_TO_ZERO: active side resets directly to level `0`
 * - STEP_DOWN: active side degrades one hierarchical level (`N -> N-1`)
 *
 * @param mb Pointer to Modbus instance context.
 */
void mbAccessTimeoutTick(MbBase* mb)
{
#if defined(MB_FEATURE_ACCESS_TIMEOUT)
    if (!mb) {
        return;
    }
    if (mb->read_access_timeout_remaining > 0u) {
        mb->read_access_timeout_remaining--;
        if (mb->read_access_timeout_remaining == 0u) {
            mb->read_access_level = mb_timeout_expired_level(mb->read_access_level);
            mb_refresh_read_access_timeout(mb);
        }
    }
    if (mb->write_access_timeout_remaining > 0u) {
        mb->write_access_timeout_remaining--;
        if (mb->write_access_timeout_remaining == 0u) {
            mb->write_access_level = mb_timeout_expired_level(mb->write_access_level);
            mb_refresh_write_access_timeout(mb);
        }
    }
#else
    (void)mb;
#endif
}
