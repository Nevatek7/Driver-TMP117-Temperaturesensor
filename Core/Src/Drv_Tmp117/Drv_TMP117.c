/**
 * @file Drv_TMP117.c
 * @brief Non-blocking, platform-independent TMP117 temperature sensor driver
 *        implementation.
 *
 * @details
 * This implementation contains no hardware- or vendor-specific code. All bus
 * I/O is delegated to the non-blocking primitives supplied through
 * `handle->platform_api` (a `Drv_TMP117_PlatformInterface_t`), which is bound
 * to a concrete implementation (e.g., STM32 HAL I2C, in Drv_TMP117Platform.c)
 * at `Drv_TMP117_Init()` time. The driver itself only manages register
 * semantics and a cooperative state machine. Internal helper functions
 * remain file-local to keep the public interface narrow and explicit. Public
 * behaviour is described in the corresponding header using Doxygen comments
 * intended for MISRA-aware code review and maintenance.
 */

#include "Drv_TMP117.h"

#include <string.h>

/* -------------------------------------------------------------------------- */
/* Module state                                                               */
/* -------------------------------------------------------------------------- */

/**
 * @brief Global pointer to the active TMP117 handle.
 * @note This global is used to provide context to the platform-invoked bus
 *       completion callbacks (see the bottom of this file). It is a known
 *       MISRA C:2012 Rule 8.9 deviation, since typical low-level interrupt
 *       APIs do not provide a user-data parameter in their callback
 *       signatures.
 */
Tmp117_Handle_t *gp_active_handle = NULL;

/* -------------------------------------------------------------------------- */
/* Internal helpers                                                           */
/* -------------------------------------------------------------------------- */

/**
 * @brief  Converts a raw 16-bit TMP117 register value to degrees Celsius.
 *
 * @param  raw  The 16-bit unsigned raw value read from the TMP117 register.
 *
 * @return The calculated temperature in degrees Celsius as a float.
 */
static float tmp117_raw_to_celsius(uint16_t raw)
{
    float temp_c;
    int16_t signed_raw;

    /* MISRA C:2012 Rule 10.3, 10.8: Explicit cast to signed 16-bit first
       to properly evaluate two's complement negative numbers */
    signed_raw = (int16_t)raw;

    /* MISRA C:2012 Rule 10.4: Explicit cast to float before operation */
    temp_c = (float)signed_raw * TMP117_RESOLUTION_C;

    return temp_c;
}

/**
 * @brief  Converts a degrees Celsius value to the clamped raw TMP117 register format.
 *
 * @param  temp_c  The temperature target in degrees Celsius.
 *
 * @return The 16-bit raw two's complement value ready for I2C transmission.
 */
static uint16_t tmp117_celsius_to_raw(float temp_c)
{
    /* MISRA C:2012 Rule 17.8: Do not modify function parameters.
       Using a local variable for the clamping logic. */
    float clamped_temp = temp_c;
    float raw_float;
    uint16_t raw_uint;

    if (clamped_temp > TMP117_MAX_TEMP_C)
    {
        clamped_temp = TMP117_MAX_TEMP_C;
    }
    else if (clamped_temp < TMP117_MIN_TEMP_C)
    {
        clamped_temp = TMP117_MIN_TEMP_C;
    }
    else
    {
        /* MISRA C:2012 Rule 15.7: All if...else if constructs shall be
           terminated with an else statement. */
    }

    /* Convert to raw ticks */
    raw_float = clamped_temp / TMP117_RESOLUTION_C;

    /* MISRA C:2012 Rule 10.3, 10.5, 10.8: Explicit compound casting.
       1. Float cast to signed 16-bit to establish negative memory representation.
       2. Signed 16-bit cast to unsigned 16-bit for standard I2C register storage. */
    raw_uint = (uint16_t)((int16_t)raw_float);

    return raw_uint;
}

/** @brief Check whether a register is writable, including EEPROM-backed registers. */
static bool tmp117_is_programmable_register(uint8_t reg)
{
    switch (reg)
    {
        case TMP117_REG_CONFIGURATION:
        case TMP117_REG_THIGH_LIMIT:
        case TMP117_REG_TLOW_LIMIT:
        case TMP117_REG_EEPROM_UL:
        case TMP117_REG_EEPROM1:
        case TMP117_REG_EEPROM2:
        case TMP117_REG_TEMP_OFFSET:
        case TMP117_REG_EEPROM3:
            return true;

        default:
            return false;
    }
}

/** @brief Check whether a register is one of the non-volatile EEPROM scratch registers. */
static bool tmp117_is_eeprom_register(uint8_t reg)
{
    return (bool)((TMP117_REG_EEPROM1 == reg) ||
                  (TMP117_REG_EEPROM2 == reg) ||
                  (TMP117_REG_EEPROM3 == reg));
}

/** @brief Check whether a register address is a supported TMP117 register (readable or writable). */
static bool tmp117_is_valid_register(uint8_t reg)
{
    switch (reg)
    {
        case TMP117_REG_TEMP_RESULT:
        case TMP117_REG_CONFIGURATION:
        case TMP117_REG_THIGH_LIMIT:
        case TMP117_REG_TLOW_LIMIT:
        case TMP117_REG_EEPROM_UL:
        case TMP117_REG_EEPROM1:
        case TMP117_REG_EEPROM2:
        case TMP117_REG_TEMP_OFFSET:
        case TMP117_REG_EEPROM3:
        case TMP117_REG_DEVICE_ID:
            return true;

        default:
            return false;
    }
}

/** @brief Check whether a 7-bit address falls within the TMP117's four ADD0-strapped addresses. */
static bool tmp117_is_valid_address(uint16_t i2c_addr)
{
    return (bool)((i2c_addr >= TMP117_I2C_ADDRESS_ADD0_GND) &&
                  (i2c_addr <= TMP117_I2C_ADDRESS_ADD0_SCL));
}

/** @brief Transition the driver to `TMP117_STATUS_COMPLETE` after a successful transfer. */
static void tmp117_mark_complete(Tmp117_Handle_t *handle)
{
    handle->active_op = TMP117_OP_NONE;
    handle->state     = TMP117_STATE_IDLE;
    handle->status    = TMP117_STATUS_COMPLETE;
}

/** @brief Capture the platform-reported error code and transition the driver to `TMP117_STATUS_ERROR`. */
static void tmp117_mark_error(Tmp117_Handle_t *handle)
{
    if ((NULL == handle) || (NULL == handle->hi2c))
    {
        return;
    }

    handle->last_error = handle->platform_api->GetError(&handle->platform_data);
    handle->active_op  = TMP117_OP_NONE;
    handle->state      = TMP117_STATE_ERROR;
    handle->status     = TMP117_STATUS_ERROR;
}

/** @brief Decode the alert/data-ready/EEPROM-busy flags from the cached configuration register. */
static void tmp117_update_flags_from_config(Tmp117_Handle_t *handle)
{
    uint16_t config = handle->cache.config;

    handle->cache.high_alert  = (config & TMP117_CONFIG_HIGH_ALERT) != 0U;
    handle->cache.low_alert   = (config & TMP117_CONFIG_LOW_ALERT) != 0U;
    handle->cache.data_ready  = (config & TMP117_CONFIG_DATA_READY) != 0U;
    handle->cache.eeprom_busy = (config & TMP117_CONFIG_EEPROM_BUSY) != 0U;
}

/** @brief Store a completed register read's value into the register cache. */
static void tmp117_cache_register_read(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value)
{
    switch (reg)
    {
        case TMP117_REG_TEMP_RESULT:
            handle->cache.temperature_raw = value;
            handle->cache.temperature_c   = tmp117_raw_to_celsius(value);
            handle->cache.data_ready      = false;
            break;

        case TMP117_REG_CONFIGURATION:
            handle->cache.config = value;
            tmp117_update_flags_from_config(handle);
            break;

        case TMP117_REG_THIGH_LIMIT:
            handle->cache.high_limit_raw = value;
            break;

        case TMP117_REG_TLOW_LIMIT:
            handle->cache.low_limit_raw = value;
            break;

        case TMP117_REG_EEPROM_UL:
            handle->cache.eeprom_unlock = value;
            handle->cache.eeprom_busy   = (value & TMP117_EEPROM_UNLOCK_BUSY_BIT) != 0U;
            break;

        case TMP117_REG_EEPROM1:
            handle->cache.eeprom1 = value;
            break;

        case TMP117_REG_EEPROM2:
            handle->cache.eeprom2 = value;
            break;

        case TMP117_REG_TEMP_OFFSET:
            handle->cache.temp_offset_raw = value;
            break;

        case TMP117_REG_EEPROM3:
            handle->cache.eeprom3 = value;
            break;

        case TMP117_REG_DEVICE_ID:
            handle->cache.device_id = value;
            break;

        default:
            break;
    }
}

/** @brief Store a completed register write's value into the register cache. */
static void tmp117_cache_register_write(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value)
{
    switch (reg)
    {
        case TMP117_REG_CONFIGURATION:
            handle->cache.config = (uint16_t)(value & (uint16_t)~TMP117_CONFIG_SOFT_RESET);
            tmp117_update_flags_from_config(handle);
            break;

        case TMP117_REG_THIGH_LIMIT:
            handle->cache.high_limit_raw = value;
            break;

        case TMP117_REG_TLOW_LIMIT:
            handle->cache.low_limit_raw = value;
            break;

        case TMP117_REG_EEPROM_UL:
            handle->cache.eeprom_unlock = value;
            handle->cache.eeprom_busy   = (value & TMP117_EEPROM_UNLOCK_BUSY_BIT) != 0U;
            break;

        case TMP117_REG_EEPROM1:
            handle->cache.eeprom1 = value;
            break;

        case TMP117_REG_EEPROM2:
            handle->cache.eeprom2 = value;
            break;

        case TMP117_REG_TEMP_OFFSET:
            handle->cache.temp_offset_raw = value;
            break;

        case TMP117_REG_EEPROM3:
            handle->cache.eeprom3 = value;
            break;

        default:
            break;
    }
}

/** @brief Arm the state machine to start an interrupt-driven register read. */
static Drv_TMP117_ApiStatus_t tmp117_schedule_mem_read(Tmp117_Handle_t *handle, uint8_t reg)
{
    if ((NULL == handle) || (NULL == handle->hi2c))
    {
        return DRV_TMP117_API_ERROR;
    }

    handle->pending_reg = reg;
    handle->active_op   = TMP117_OP_READ_REG;
    handle->state       = TMP117_STATE_START_MEM_READ;
    handle->status      = TMP117_STATUS_BUSY;
    return DRV_TMP117_API_OK;
}

/** @brief Arm the state machine to start an interrupt-driven register write. */
static Drv_TMP117_ApiStatus_t tmp117_schedule_mem_write(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value)
{
    if ((NULL == handle) || (NULL == handle->hi2c))
    {
        return DRV_TMP117_API_ERROR;
    }

    handle->pending_reg   = reg;
    handle->pending_value = value;
    handle->io_buffer[0]  = (uint8_t)(value >> 8);
    handle->io_buffer[1]  = (uint8_t)(value & 0xFFU);
    handle->active_op     = TMP117_OP_WRITE_REG;
    handle->state         = TMP117_STATE_START_MEM_WRITE;
    handle->status        = TMP117_STATUS_BUSY;
    return DRV_TMP117_API_OK;
}

/** @brief Merge a masked field into the cached configuration value and queue the write. */
static Drv_TMP117_ApiStatus_t tmp117_queue_config_write(Tmp117_Handle_t *handle, uint16_t mask, uint16_t value)
{
    uint16_t merged;

    if ((NULL == handle) || (NULL == handle->hi2c))
    {
        return DRV_TMP117_API_ERROR;
    }

    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    merged = (uint16_t)((handle->cache.config & (uint16_t)~mask) | (value & mask));
    return tmp117_schedule_mem_write(handle, TMP117_REG_CONFIGURATION, merged);
}

/** @brief Restore the register cache to TMP117 power-on-reset default values. */
static void tmp117_reset_cache_defaults(Tmp117_Handle_t *handle)
{
    handle->cache = (Tmp117_RegisterCache_t){0};
    handle->cache.temperature_raw = 0x8000U;
    handle->cache.high_limit_raw  = 0x6000U;
    handle->cache.low_limit_raw   = 0x8000U;
    handle->cache.config          = 0x0220U;
    handle->cache.device_id       = TMP117_DEVICE_ID_VALUE;
    handle->cache.temperature_c   = tmp117_raw_to_celsius(handle->cache.temperature_raw);
    tmp117_update_flags_from_config(handle);
}

/* -------------------------------------------------------------------------- */
/* Public API                                                                 */
/* -------------------------------------------------------------------------- */

/**
 * @brief   Initialize the TMP117 driver instance.
 * @details Clears the handle, stores the opaque bus handle, device address,
 *          and platform interface, seeds the register-cache power-on
 *          defaults, and starts the driver's internal power-up delay.
 *          `Drv_TMP117_Process()` must be called afterwards to advance past
 *          the delay.
 * @param[out] handle       Driver instance to initialize.
 * @param[in]  bus_handle   Opaque platform-specific bus handle; stored
 *                           verbatim and never dereferenced here. Passed to
 *                           `platform_api` on every subsequent transfer.
 * @param[in]  i2c_addr     7-bit TMP117 address.
 * @param[in]  platform_api Platform interface providing the non-blocking bus
 *                           primitives this driver requires. Must remain
 *                           valid for the lifetime of `handle`.
 * @retval  DRV_TMP117_API_OK    Request accepted; driver is starting its power-up delay.
 * @retval  DRV_TMP117_API_ERROR `handle`/`bus_handle`/`platform_api` is `NULL`,
 *                                 or `i2c_addr` is out of range.
 * @note    Not reentrant; call once during system/module init, not from an ISR.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_Init(Tmp117_Handle_t *handle, void *bus_handle, uint16_t i2c_addr, const Drv_TMP117_PlatformInterface_t *platform_api)
{
    if ((NULL == handle) || (NULL == bus_handle) || (NULL == platform_api) || !tmp117_is_valid_address(i2c_addr))
    {
        return DRV_TMP117_API_ERROR;
    }

    memset(handle, 0, sizeof(*handle));
    handle->hi2c          = bus_handle;
    handle->i2c_addr      = i2c_addr;
    handle->platform_api  = platform_api;
    handle->platform_data.i2c_handle = bus_handle;
    handle->status        = TMP117_STATUS_BUSY;
    handle->state         = TMP117_STATE_STARTUP_DELAY;
    tmp117_reset_cache_defaults(handle);
    gp_active_handle = handle;

    return DRV_TMP117_API_OK;
}

/**
 * @brief   Start a non-blocking temperature register read.
 * @details Queues an interrupt-driven read of the temperature result
 *          register. Completion is reported via the platform-invoked receive-complete
 *          callback, which caches and converts the raw value.
 * @param[in,out] handle  Driver instance.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @note    Non-blocking; poll GetStatus()/GetWaitState() for completion.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_ReadTemperatureAsync(Tmp117_Handle_t *handle)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    return tmp117_schedule_mem_read(handle, TMP117_REG_TEMP_RESULT);
}

/**
 * @brief   Start a non-blocking register read.
 * @details Validates the register address, then queues an interrupt-driven
 *          two-byte read. Completion is reported via the platform-invoked
 *          receive-complete callback, which updates the register cache.
 * @param[in,out] handle  Driver instance.
 * @param[in]     reg     Register address; must be one of the `TMP117_REG_*` values.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR `reg` is not a supported register address.
 * @note    Non-blocking; poll GetStatus()/GetWaitState() for completion.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_ReadRegisterAsync(Tmp117_Handle_t *handle, uint8_t reg)
{
    if (!tmp117_is_valid_register(reg))
    {
        return DRV_TMP117_API_ERROR;
    }

    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    return tmp117_schedule_mem_read(handle, reg);
}

/**
 * @brief   Start a non-blocking register write.
 * @details Validates that `reg` is writable and, for EEPROM-backed
 *          registers, that EEPROM programming is unlocked, then queues an
 *          interrupt-driven two-byte write.
 * @param[in,out] handle  Driver instance.
 * @param[in]     reg     Register address; must be a writable `TMP117_REG_*` value.
 * @param[in]     value   Register value to write.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR `reg` is not writable, or is EEPROM-backed while locked.
 * @warning If EEPROM programming is unlocked, writes to EEPROM-backed registers can become non-volatile.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_WriteRegisterAsync(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    if (!tmp117_is_programmable_register(reg))
    {
        return DRV_TMP117_API_ERROR;
    }

    if (((TMP117_REG_EEPROM1 == reg) || (TMP117_REG_EEPROM2 == reg) ||
         (TMP117_REG_EEPROM3 == reg)) &&
        ((handle->cache.eeprom_unlock & TMP117_EEPROM_UNLOCK_BIT) == 0U))
    {
        return DRV_TMP117_API_ERROR;
    }

    return tmp117_schedule_mem_write(handle, reg, value);
}

/**
 * @brief   Set the conversion mode field in the configuration register.
 * @details Validates `mode`, then merges it into the cached configuration
 *          value and queues a read-modify-write of the configuration register.
 * @param[in,out] handle  Driver instance.
 * @param[in]     mode    Requested conversion mode.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR `mode` is not a valid `Tmp117_ConversionMode_t` value.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetMode(Tmp117_Handle_t *handle, Tmp117_ConversionMode_t mode)
{
    if ((uint32_t)mode > (uint32_t)TMP117_MODE_ONE_SHOT)
    {
        return DRV_TMP117_API_ERROR;
    }

    return tmp117_queue_config_write(handle, TMP117_CONFIG_MODE_MASK, (uint16_t)((uint16_t)mode << 10));
}

/**
 * @brief   Set the averaging field in the configuration register.
 * @details Validates `avg`, then merges it into the cached configuration
 *          value and queues a read-modify-write of the configuration register.
 * @param[in,out] handle  Driver instance.
 * @param[in]     avg     Requested averaging selection.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR `avg` is not a valid `Tmp117_Averaging_t` value.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetAveraging(Tmp117_Handle_t *handle, Tmp117_Averaging_t avg)
{
    if ((uint32_t)avg > (uint32_t)TMP117_AVG_64)
    {
        return DRV_TMP117_API_ERROR;
    }

    return tmp117_queue_config_write(handle, TMP117_CONFIG_AVG_MASK, (uint16_t)((uint16_t)avg << 5));
}

/**
 * @brief   Set the conversion cycle field in the configuration register.
 * @details Validates `cycle`, then merges it into the cached configuration
 *          value and queues a read-modify-write of the configuration register.
 * @param[in,out] handle  Driver instance.
 * @param[in]     cycle   Requested conversion cycle selection.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR `cycle` is not a valid `Tmp117_ConversionCycle_t` value.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetConversionCycle(Tmp117_Handle_t *handle, Tmp117_ConversionCycle_t cycle)
{
    if ((uint32_t)cycle > (uint32_t)TMP117_CONV_16S)
    {
        return DRV_TMP117_API_ERROR;
    }

    return tmp117_queue_config_write(handle, TMP117_CONFIG_CONV_MASK, (uint16_t)((uint16_t)cycle << 7));
}

/**
 * @brief   Configure ALERT or THERM behaviour.
 * @details Validates the enum arguments, encodes them into the
 *          configuration register's therm-mode, polarity, and ALERT-select
 *          bits, and queues a read-modify-write of the configuration register.
 * @param[in,out] handle    Driver instance.
 * @param[in]     mode      Alert operating mode.
 * @param[in]     polarity  Output polarity.
 * @param[in]     pin_mode  ALERT output source selection.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR One of the enum arguments is out of range.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetAlertConfig(Tmp117_Handle_t *handle, Tmp117_AlertMode_t mode, Tmp117_AlertPolarity_t polarity, Tmp117_AlertPinMode_t pin_mode)
{
    uint16_t mask = TMP117_CONFIG_THERM_MODE | TMP117_CONFIG_ALERT_POLARITY | TMP117_CONFIG_ALERT_SELECT;
    uint16_t value = 0U;

    if (((uint32_t)mode > (uint32_t)TMP117_THERM_MODE) ||
        ((uint32_t)polarity > (uint32_t)TMP117_ALERT_ACTIVE_HIGH) ||
        ((uint32_t)pin_mode > (uint32_t)TMP117_ALERT_PIN_DATA_READY))
    {
        return DRV_TMP117_API_ERROR;
    }

    if (TMP117_THERM_MODE == mode)
    {
        value |= TMP117_CONFIG_THERM_MODE;
    }

    if (TMP117_ALERT_ACTIVE_HIGH == polarity)
    {
        value |= TMP117_CONFIG_ALERT_POLARITY;
    }

    if (TMP117_ALERT_PIN_DATA_READY == pin_mode)
    {
        value |= TMP117_CONFIG_ALERT_SELECT;
    }

    return tmp117_queue_config_write(handle, mask, value);
}

/**
 * @brief   Set the high temperature limit register.
 * @details Converts `temp_c` to the clamped TMP117 raw register format and
 *          queues a write to the high-limit register.
 * @param[in,out] handle  Driver instance.
 * @param[in]     temp_c  High limit in degrees Celsius.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetHighLimit(Tmp117_Handle_t *handle, float temp_c)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    return tmp117_schedule_mem_write(handle, TMP117_REG_THIGH_LIMIT, tmp117_celsius_to_raw(temp_c));
}

/**
 * @brief   Set the low temperature limit register.
 * @details Converts `temp_c` to the clamped TMP117 raw register format and
 *          queues a write to the low-limit register.
 * @param[in,out] handle  Driver instance.
 * @param[in]     temp_c  Low limit in degrees Celsius.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetLowLimit(Tmp117_Handle_t *handle, float temp_c)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    return tmp117_schedule_mem_write(handle, TMP117_REG_TLOW_LIMIT, tmp117_celsius_to_raw(temp_c));
}

/**
 * @brief   Set the temperature offset register.
 * @details Converts `temp_c` to the clamped TMP117 raw register format and
 *          queues a write to the offset register.
 * @param[in,out] handle  Driver instance.
 * @param[in]     temp_c  Offset in degrees Celsius.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @note    This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetTemperatureOffset(Tmp117_Handle_t *handle, float temp_c)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    return tmp117_schedule_mem_write(handle, TMP117_REG_TEMP_OFFSET, tmp117_celsius_to_raw(temp_c));
}

/**
 * @brief   Lock or unlock EEPROM programming.
 * @details Queues a write to the EEPROM unlock register. Must be unlocked
 *          before Drv_TMP117_WriteEepromAsync() or an EEPROM-backed register
 *          write will take non-volatile effect.
 * @param[in,out] handle    Driver instance.
 * @param[in]     unlocked  `true` to unlock EEPROM programming, `false` to lock it.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @warning When EEPROM programming is unlocked, subsequent writes to EEPROM-backed registers can permanently modify device defaults.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetEepromUnlock(Tmp117_Handle_t *handle, bool unlocked)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    return tmp117_schedule_mem_write(handle, TMP117_REG_EEPROM_UL, unlocked ? TMP117_EEPROM_UNLOCK_BIT : 0U);
}

/**
 * @brief   Program one of the scratch EEPROM registers.
 * @details Requires EEPROM programming to already be unlocked. Queues the
 *          bus write; the platform-invoked transmit-complete callback then
 *          transitions the driver to `TMP117_STATUS_WRITE_CYCLE` for the
 *          datasheet-specified internal programming time before reporting
 *          completion.
 * @param[in,out] handle        Driver instance.
 * @param[in]     eeprom_index  EEPROM slot index. Valid values are `1U`, `2U`, and `3U`.
 * @param[in]     value         Value to program.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @retval  DRV_TMP117_API_ERROR `eeprom_index` is out of range, or EEPROM programming is locked.
 * @warning This operation can permanently change non-volatile device contents.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_WriteEepromAsync(Tmp117_Handle_t *handle, uint8_t eeprom_index, uint16_t value)
{
    uint8_t reg;

    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    if ((handle->cache.eeprom_unlock & TMP117_EEPROM_UNLOCK_BIT) == 0U)
    {
        return DRV_TMP117_API_ERROR;
    }

    switch (eeprom_index)
    {
        case 1U:
            reg = TMP117_REG_EEPROM1;
            break;

        case 2U:
            reg = TMP117_REG_EEPROM2;
            break;

        case 3U:
            reg = TMP117_REG_EEPROM3;
            break;

        default:
            return DRV_TMP117_API_ERROR;
    }

    return tmp117_schedule_mem_write(handle, reg, value);
}

/**
 * @brief   Issue a TMP117 software reset using the configuration register.
 * @details Queues a configuration-register write with the soft-reset bit
 *          set. The platform-invoked transmit-complete callback then restores the
 *          cached register defaults and waits out the datasheet reset delay
 *          before reporting completion.
 * @param[in,out] handle  Driver instance.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SoftResetAsync(Tmp117_Handle_t *handle)
{
    return tmp117_queue_config_write(handle, TMP117_CONFIG_SOFT_RESET, TMP117_CONFIG_SOFT_RESET);
}

/**
 * @brief   Issue an I2C general-call reset command.
 * @details Transmits the general-call reset command byte to the I2C
 *          general-call address. The platform-invoked transmit-complete callback
 *          then restores the cached register defaults and waits out the
 *          power-up delay before reporting completion.
 * @param[in,out] handle  Driver instance.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @warning This command can affect other devices on the same bus that support general-call reset.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_GeneralCallResetAsync(Tmp117_Handle_t *handle)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    handle->master_buffer[0] = TMP117_GENERAL_CALL_RESET_CMD;
    handle->active_op        = TMP117_OP_GENERAL_CALL_RESET;
    handle->state            = TMP117_STATE_START_MASTER_TX;
    handle->status           = TMP117_STATUS_BUSY;
    return DRV_TMP117_API_OK;
}

/**
 * @brief   Issue an SMBus alert-response transaction.
 * @details Reads one byte from the SMBus alert-response address. Retrieve
 *          the received byte with Drv_TMP117_GetAlertResponseByte() once
 *          the platform-invoked receive-complete callback reports completion.
 * @param[in,out] handle  Driver instance.
 * @retval  DRV_TMP117_API_OK    Request queued.
 * @retval  DRV_TMP117_API_BUSY  Driver is not ready for a new request.
 * @warning This command can clear or service the alert state of the responding device on the shared bus.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_AlertResponseAsync(Tmp117_Handle_t *handle)
{
    if (!Drv_TMP117_IsReady(handle))
    {
        return DRV_TMP117_API_BUSY;
    }

    handle->active_op = TMP117_OP_ALERT_RESPONSE;
    handle->state     = TMP117_STATE_START_MASTER_RX;
    handle->status    = TMP117_STATUS_BUSY;
    return DRV_TMP117_API_OK;
}

/**
 * @brief   Get the current driver status.
 * @details Safe to call from any context; reads a single volatile enum.
 *          Intended to be polled directly from an application state machine.
 * @param[in] handle  Driver instance.
 * @return  Current public driver status, or `TMP117_STATUS_UNINIT` for a null handle.
 */
Tmp117_Status_t Drv_TMP117_GetStatus(const Tmp117_Handle_t *handle)
{
    if (NULL == handle)
    {
        return TMP117_STATUS_UNINIT;
    }

    return handle->status;
}

/**
 * @brief   Get the application-visible driver wait state.
 * @details Maps the driver's internal status and state-machine state onto
 *          the reduced, implementation-independent `Tmp117_WaitState_t` set
 *          so applications can branch without depending on internal states.
 * @param[in] handle  Driver instance.
 * @return  Public wait state, or `TMP117_WAIT_UNINITIALIZED` for a null handle.
 */
Tmp117_WaitState_t Drv_TMP117_GetWaitState(const Tmp117_Handle_t *handle)
{
    if ((NULL == handle) || (NULL == handle->hi2c))
    {
        return TMP117_WAIT_UNINITIALIZED;
    }

    switch (handle->status)
    {
        case TMP117_STATUS_UNINIT:
            return TMP117_WAIT_UNINITIALIZED;

        case TMP117_STATUS_IDLE:
            return TMP117_WAIT_READY;

        case TMP117_STATUS_BUSY:
            switch (handle->state)
            {
                case TMP117_STATE_WAIT_MEM_READ:
                case TMP117_STATE_WAIT_MEM_WRITE:
                case TMP117_STATE_WAIT_MASTER_TX:
                case TMP117_STATE_WAIT_MASTER_RX:
                    return TMP117_WAITING_FOR_TRANSFER;

                default:
                    return TMP117_WAIT_BUSY;
            }

        case TMP117_STATUS_WRITE_CYCLE:
            return TMP117_WAITING_FOR_DEVICE;

        case TMP117_STATUS_COMPLETE:
            return TMP117_WAIT_COMPLETE;

        case TMP117_STATUS_ERROR:
        default:
            return TMP117_WAIT_ERROR;
    }
}

/**
 * @brief   Get the last platform-reported error captured by the driver.
 * @details Valid after `GetStatus()`/`GetWaitState()` reports an error;
 *          holds the value returned by `platform_api->GetError()` captured
 *          at fault time. The meaning of the code is platform-specific.
 * @param[in] handle  Driver instance.
 * @return  Platform-specific error code, or `0U` when no handle is supplied.
 */
uint32_t Drv_TMP117_GetLastError(const Tmp117_Handle_t *handle)
{
    if (NULL == handle)
    {
        return 0U;
    }

    return handle->last_error;
}

/**
 * @brief   Check whether the driver can accept a new request.
 * @details True when status is `TMP117_STATUS_IDLE` or `TMP117_STATUS_COMPLETE`;
 *          false while uninitialized, busy, in an EEPROM write cycle, or in error.
 * @param[in] handle  Driver instance.
 * @retval  true   Driver is ready.
 * @retval  false  Driver is not ready.
 */
bool Drv_TMP117_IsReady(const Tmp117_Handle_t *handle)
{
    if ((NULL == handle) || (NULL == handle->hi2c))
    {
        return false;
    }

    return (bool)((TMP117_STATUS_IDLE == handle->status) || (TMP117_STATUS_COMPLETE == handle->status));
}

/**
 * @brief   Advance the internal TMP117 state machine.
 * @details Starts queued bus transfers through the platform interface
 *          (`Mem_Read_IT`, `Mem_Write_IT`, `Master_Transmit_IT`,
 *          `Master_Receive_IT`), and services time-based states (startup
 *          delay, reset delay, EEPROM write cycle) by comparing
 *          TimeOut_IsTimeout against the stored deadline. Transfer completion
 *          itself is handled by the platform-invoked completion callbacks
 *          below, not by this function.
 * @param[in,out] handle  Driver instance.
 * @note    Call periodically from the application main loop or task
 *          context; non-blocking on every call.
 */

void Drv_TMP117_Process(Tmp117_Handle_t *handle)
{
    Drv_TMP117_PlatformStatus_t platform_status;

    if ((NULL == handle) || (NULL == handle->hi2c) || (NULL == handle->platform_api))
    {
        return;
    }

    switch (handle->state)
    {
        case TMP117_STATE_UNINITIALIZED:
            break;

        case TMP117_STATE_STARTUP_DELAY:
                handle->state  = TMP117_STATE_IDLE;
                handle->status = TMP117_STATUS_IDLE;
            break;

        case TMP117_STATE_START_MEM_READ:
            /* Set the wait state before starting the transfer: a fast ISR
             * completion must not be clobbered by this assignment. */
            handle->state = TMP117_STATE_WAIT_MEM_READ;
            platform_status = handle->platform_api->Mem_Read_IT(&handle->platform_data,
                                                                 (uint16_t)(handle->i2c_addr << 1),
                                                                 handle->pending_reg,
                                                                 (uint8_t *)(void *)handle->io_buffer,
                                                                 2U);
            if (DRV_TMP117_PLATFORM_OK != platform_status)
            {
                tmp117_mark_error(handle);
            }
            break;

        case TMP117_STATE_START_MEM_WRITE:
            /* Set the wait state before starting the transfer: a fast ISR
             * completion must not be clobbered by this assignment. */
            handle->state = TMP117_STATE_WAIT_MEM_WRITE;
            platform_status = handle->platform_api->Mem_Write_IT(&handle->platform_data,
                                                                  (uint16_t)(handle->i2c_addr << 1),
                                                                  handle->pending_reg,
                                                                  (uint8_t *)(void *)handle->io_buffer,
                                                                  2U);
            if (DRV_TMP117_PLATFORM_OK != platform_status)
            {
                tmp117_mark_error(handle);
            }
            break;

        case TMP117_STATE_START_MASTER_TX:
            /* Set the wait state before starting the transfer: a fast ISR
             * completion must not be clobbered by this assignment. */
            handle->state = TMP117_STATE_WAIT_MASTER_TX;
            platform_status = handle->platform_api->Master_Transmit_IT(&handle->platform_data,
                                                                        (uint16_t)(TMP117_GENERAL_CALL_ADDRESS << 1),
                                                                        (uint8_t *)(void *)handle->master_buffer,
                                                                        1U);

            if (DRV_TMP117_PLATFORM_OK != platform_status)
            {
                tmp117_mark_error(handle);
            }
            break;

        case TMP117_STATE_START_MASTER_RX:
            /* Set the wait state before starting the transfer: a fast ISR
             * completion must not be clobbered by this assignment. */
            handle->state = TMP117_STATE_WAIT_MASTER_RX;
            platform_status = handle->platform_api->Master_Receive_IT(&handle->platform_data,
                                                                       (uint16_t)(TMP117_ALERT_RESPONSE_ADDRESS << 1),
                                                                       (uint8_t *)(void *)handle->master_buffer,
                                                                       1U);
            if (DRV_TMP117_PLATFORM_OK != platform_status)
            {
                tmp117_mark_error(handle);
            }
            break;

        case TMP117_STATE_POST_RESET_DELAY:
            if (TRUE == TimeOut_IsTimeout(&sTmp117WaiteTimer))
            {
                handle->state  = TMP117_STATE_IDLE;
                handle->status = TMP117_STATUS_COMPLETE;
            }
            break;

        case TMP117_STATE_EEPROM_WRITE_CYCLE:
            if (TRUE == TimeOut_IsTimeout(&sTmp117WaiteTimer))
            {
                handle->cache.eeprom_busy = false;
                handle->state  = TMP117_STATE_IDLE;
                handle->status = TMP117_STATUS_COMPLETE;
            }
            break;

        case TMP117_STATE_IDLE:
            if (TMP117_STATUS_COMPLETE == handle->status)
            {
                handle->status = TMP117_STATUS_IDLE;
            }
            break;

        case TMP117_STATE_WAIT_MEM_READ:
        case TMP117_STATE_WAIT_MEM_WRITE:
        case TMP117_STATE_WAIT_MASTER_TX:
        case TMP117_STATE_WAIT_MASTER_RX:
        case TMP117_STATE_ERROR:
//			if	(bTimeoutCheck==false){
//				TimeOut_Init(&sTmp117TimeoutTimer);
//				TimeOut_Start(&sTmp117TimeoutTimer, TMP117_ERROR_TIME_OUT);
//				bTimeoutCheck=true;
//			}
//			if (TRUE == TimeOut_IsTimeout(&sTmp117TimeoutTimer)&&bTimeoutCheck==true)
//			{
//				bTimeoutCheck=false;
//				handle->state  = TMP117_STATE_IDLE;
//				handle->status = TMP117_STATUS_IDLE;
//			}
            break;
        default:
            break;
    }
}

/**
 * @brief   Get the cached temperature in degrees Celsius.
 * @details Returns the value decoded from the most recent successful
 *          temperature-register read; does not trigger a new read.
 * @param[in] handle  Driver instance.
 * @return  Cached temperature value, or `0.0F` for a null handle.
 */
float Drv_TMP117_GetTemperatureC(const Tmp117_Handle_t *handle)
{
    if (NULL == handle)
    {
        return 0.0f;
    }

    return handle->cache.temperature_c;
}

/**
 * @brief   Get the cached value of a supported register.
 * @details Returns the value captured by the most recent successful read of
 *          `reg` (or write, for registers that mirror their write value);
 *          does not trigger a new bus transaction.
 * @param[in] handle  Driver instance.
 * @param[in] reg     Register address.
 * @return  Cached register value, or `0U` if the register is unsupported.
 */
uint16_t Drv_TMP117_GetRegisterShadow(const Tmp117_Handle_t *handle, uint8_t reg)
{
    if (NULL == handle)
    {
        return 0U;
    }

    switch (reg)
    {
        case TMP117_REG_TEMP_RESULT:
            return handle->cache.temperature_raw;

        case TMP117_REG_CONFIGURATION:
            return handle->cache.config;

        case TMP117_REG_THIGH_LIMIT:
            return handle->cache.high_limit_raw;

        case TMP117_REG_TLOW_LIMIT:
            return handle->cache.low_limit_raw;

        case TMP117_REG_EEPROM_UL:
            return handle->cache.eeprom_unlock;

        case TMP117_REG_EEPROM1:
            return handle->cache.eeprom1;

        case TMP117_REG_EEPROM2:
            return handle->cache.eeprom2;

        case TMP117_REG_TEMP_OFFSET:
            return handle->cache.temp_offset_raw;

        case TMP117_REG_EEPROM3:
            return handle->cache.eeprom3;

        case TMP117_REG_DEVICE_ID:
            return handle->cache.device_id;

        default:
            return 0U;
    }
}

/**
 * @brief   Get the cached data-ready flag state.
 * @details Reflects the configuration register's data-ready bit as of the
 *          last register read; cleared locally after a temperature or
 *          configuration read consumes it.
 * @param[in] handle  Driver instance.
 * @retval  true   Data-ready flag is set in the cache.
 * @retval  false  Data-ready flag is clear in the cache.
 */
bool Drv_TMP117_IsDataReady(const Tmp117_Handle_t *handle)
{
    if (NULL == handle)
    {
        return false;
    }

    return handle->cache.data_ready;
}

/**
 * @brief   Get the cached EEPROM-busy flag state.
 * @details Set when an EEPROM-backed write is queued or its internal
 *          programming cycle is in progress; cleared once
 *          `TMP117_STATUS_WRITE_CYCLE` completes.
 * @param[in] handle  Driver instance.
 * @retval  true   EEPROM is reported busy in the cache.
 * @retval  false  EEPROM is reported ready in the cache.
 */
bool Drv_TMP117_IsEepromBusy(const Tmp117_Handle_t *handle)
{
    if (NULL == handle)
    {
        return false;
    }

    return handle->cache.eeprom_busy;
}

/**
 * @brief   Get the last received SMBus alert-response byte.
 * @details Valid after Drv_TMP117_AlertResponseAsync() reports completion.
 * @param[in] handle  Driver instance.
 * @return  Cached alert-response byte, or `0U` for a null handle.
 */
uint8_t Drv_TMP117_GetAlertResponseByte(const Tmp117_Handle_t *handle)
{
    if (NULL == handle)
    {
        return 0U;
    }

    return handle->alert_response;
}

/* -------------------------------------------------------------------------- */
/* Interface singleton                                                        */
/* -------------------------------------------------------------------------- */

const Tmp117_Interface_t gDrv_TMP117_Interface =
{
    .Init                = Drv_TMP117_Init,
    .ReadTemperatureAsync = Drv_TMP117_ReadTemperatureAsync,
    .ReadRegisterAsync   = Drv_TMP117_ReadRegisterAsync,
    .WriteRegisterAsync  = Drv_TMP117_WriteRegisterAsync,
    .SetMode             = Drv_TMP117_SetMode,
    .SetAveraging        = Drv_TMP117_SetAveraging,
    .SetConversionCycle  = Drv_TMP117_SetConversionCycle,
    .SetAlertConfig      = Drv_TMP117_SetAlertConfig,
    .SetHighLimit        = Drv_TMP117_SetHighLimit,
    .SetLowLimit         = Drv_TMP117_SetLowLimit,
    .SetTemperatureOffset = Drv_TMP117_SetTemperatureOffset,
    .SetEepromUnlock     = Drv_TMP117_SetEepromUnlock,
    .WriteEepromAsync    = Drv_TMP117_WriteEepromAsync,
    .SoftResetAsync      = Drv_TMP117_SoftResetAsync,
    .GeneralCallResetAsync = Drv_TMP117_GeneralCallResetAsync,
    .AlertResponseAsync  = Drv_TMP117_AlertResponseAsync,
    .GetStatus           = Drv_TMP117_GetStatus,
    .GetWaitState        = Drv_TMP117_GetWaitState,
    .GetLastError        = Drv_TMP117_GetLastError,
    .IsReady             = Drv_TMP117_IsReady,
    .Process             = Drv_TMP117_Process,
    .GetTemperatureC     = Drv_TMP117_GetTemperatureC,
    .GetRegisterShadow   = Drv_TMP117_GetRegisterShadow,
    .IsDataReady         = Drv_TMP117_IsDataReady,
    .IsEepromBusy        = Drv_TMP117_IsEepromBusy,
    .GetAlertResponseByte = Drv_TMP117_GetAlertResponseByte,
};

/**
 * @brief Shared timeout instance used by the driver's time-based states
 *        (power-up delay, soft-reset delay, EEPROM write cycle).
 * @note  Single-instance, consistent with the "one handle instance" design
 *        note on Tmp117_Handle_t; declared `extern` in Drv_TMP117.h so it is
 *        visible only to this driver's own state-machine code.
 */
TimerTimeOut sTmp117WaiteTimer;

/* -------------------------------------------------------------------------- */
/* Bus transfer completion callbacks                                         */
/* -------------------------------------------------------------------------- */
/*
 * The functions below are invoked by the platform layer (e.g., the STM32
 * HAL I2C interrupt callbacks in Drv_TMP117Platform.c) once it has already
 * matched the low-level interrupt to this driver's active handle. Nothing
 * here depends on any hardware or vendor HAL type.
 */

/**
 * @brief   Register-read completion callback.
 * @details Invoked by the platform layer once a two-byte register read
 *          transfer completes. Decodes the two-byte big-endian register
 *          value from `io_buffer`, updates the register cache, and marks the
 *          driver `TMP117_STATUS_COMPLETE`.
 * @param[in,out] handle  Driver instance whose transfer completed.
 * @note    Keep this handler short — it may execute at interrupt priority.
 */
void Drv_TMP117_MemRxCpltCallback(Tmp117_Handle_t *handle)
{
    uint16_t value;
    value = (uint16_t)(((uint16_t)handle->io_buffer[0] << 8) | handle->io_buffer[1]);
    tmp117_cache_register_read(handle, handle->pending_reg, value);
    tmp117_mark_complete(handle);
}

/**
 * @brief   Register-write completion callback.
 * @details Invoked by the platform layer once a two-byte register write
 *          transfer completes. Updates the register cache, then routes to
 *          the correct follow-up: a soft-reset delay if the configuration
 *          soft-reset bit was written, an EEPROM write-cycle delay if an
 *          unlocked EEPROM register was written, or immediate completion
 *          otherwise.
 * @param[in,out] handle  Driver instance whose transfer completed.
 * @note    Keep this handler short — it may execute at interrupt priority.
 */
void Drv_TMP117_MemTxCpltCallback(Tmp117_Handle_t *handle)
{
    tmp117_cache_register_write(handle, handle->pending_reg, handle->pending_value);

    if ((TMP117_REG_CONFIGURATION == handle->pending_reg) &&
        ((handle->pending_value & TMP117_CONFIG_SOFT_RESET) != 0U))
    {
        tmp117_reset_cache_defaults(handle);
        handle->state         = TMP117_STATE_POST_RESET_DELAY;
        handle->status        = TMP117_STATUS_BUSY;
        handle->active_op     = TMP117_OP_NONE;
        TimeOut_Init(&sTmp117WaiteTimer);
        TimeOut_Start(&sTmp117WaiteTimer, TMP117_SOFT_RESET_TIME_MS);
        return;
    }

    if (((handle->cache.eeprom_unlock & TMP117_EEPROM_UNLOCK_BIT) != 0U) &&
        tmp117_is_eeprom_register(handle->pending_reg))
    {
        handle->cache.eeprom_busy = true;
        handle->state = TMP117_STATE_EEPROM_WRITE_CYCLE;
        handle->status = TMP117_STATUS_WRITE_CYCLE;
        TimeOut_Init(&sTmp117WaiteTimer);
        TimeOut_Start(&sTmp117WaiteTimer, TMP117_EEPROM_PROGRAM_TIME_MS);
        return;
    }

    tmp117_mark_complete(handle);
}

/**
 * @brief   Master-transmit completion callback.
 * @details Invoked by the platform layer once a master-transmit transfer
 *          completes. If a general-call reset was in progress, restores
 *          cached defaults and starts the post-reset delay; otherwise marks
 *          the driver `TMP117_STATUS_COMPLETE`.
 * @param[in,out] handle  Driver instance whose transfer completed.
 * @note    Keep this handler short — it may execute at interrupt priority.
 */
void Drv_TMP117_MasterTxCpltCallback(Tmp117_Handle_t *handle)
{
    if (TMP117_OP_GENERAL_CALL_RESET == handle->active_op)
    {
        tmp117_reset_cache_defaults(handle);
        handle->state         = TMP117_STATE_POST_RESET_DELAY;
        handle->status        = TMP117_STATUS_BUSY;
        handle->active_op     = TMP117_OP_NONE;
        TimeOut_Init(&sTmp117WaiteTimer);
        TimeOut_Start(&sTmp117WaiteTimer, TMP117_POWER_UP_TIME_MS);
        return;
    }

    tmp117_mark_complete(handle);
}

/**
 * @brief   Master-receive completion callback.
 * @details Invoked by the platform layer once a master-receive transfer
 *          completes. Captures the received SMBus alert-response byte and
 *          marks the driver `TMP117_STATUS_COMPLETE`.
 * @param[in,out] handle  Driver instance whose transfer completed.
 * @note    Keep this handler short — it may execute at interrupt priority.
 */
void Drv_TMP117_MasterRxCpltCallback(Tmp117_Handle_t *handle)
{
    handle->alert_response = handle->master_buffer[0];
    tmp117_mark_complete(handle);
}

/**
 * @brief   Bus transfer-error callback.
 * @details Invoked by the platform layer when a transfer fails. Captures the
 *          platform-specific error code via `platform_api->GetError()` and
 *          marks the driver `TMP117_STATUS_ERROR`.
 * @param[in,out] handle  Driver instance whose transfer failed.
 * @note    Keep this handler short — it may execute at interrupt priority.
 */
void Drv_TMP117_ErrorCallback(Tmp117_Handle_t *handle)
{
    tmp117_mark_error(handle);
}
