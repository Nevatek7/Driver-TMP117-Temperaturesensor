/**
 * @file Drv_TMP117Platform.c
 * @brief Platform-dependent implementation for the Drv_TMP117 driver (STM32 HAL).
 *
 * @details
 * This file is the *only* place in the driver that may reference a vendor
 * HAL. It provides:
 *   - The concrete implementations of the `Drv_TMP117_PlatformInterface_t`
 *     function-pointer table declared (hardware-independently) in
 *     Drv_TMP117.h, tailored for STM32 microcontrollers using the HAL
 *     library.
 *   - `Drv_TMP117Platform_Init()`, a thin convenience wrapper around
 *     `Drv_TMP117_Init()` that binds `gDrv_TMP117_PlatformInterface`
 *     automatically. Its prototype is declared in Drv_TMP117.h using a
 *     generic `void *` bus-handle parameter, so callers only need to
 *     include Drv_TMP117.h — no separate platform header is required. The
 *     `I2C_HandleTypeDef *` -> `void *` cast happens implicitly at the call
 *     site (any pointer converts to `void *`), and is cast back here.
 *   - The STM32 HAL I2C interrupt callbacks (`HAL_I2C_*Callback`), which
 *     translate a HAL-reported `I2C_HandleTypeDef *` into the matching
 *     `Tmp117_Handle_t *` and forward to the generic driver's completion
 *     callbacks.
 *
 * The generic driver (Drv_TMP117.c/.h) contains no knowledge of STM32, HAL,
 * or any other vendor-specific type; porting to a different MCU/bus means
 * writing a new file like this one (plus adding its `Drv_TMP117Platform_Init`
 * prototype to Drv_TMP117.h if not already generic enough), without touching
 * the generic driver itself.
 */

#include "Drv_TMP117.h"
#include "stm32f4xx_hal.h" /* Vendor HAL: confined to this platform layer. */
#include <stddef.h>        /* NULL */

/** @brief Global handle pointer, defined in Drv_TMP117.c, used by the HAL I2C callbacks below. */
extern Tmp117_Handle_t *gp_active_handle;

/* --- Private functions for the platform interface implementation --- */

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Mem_Read_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t MemAddress, uint8_t *pData, uint16_t Size)
{
    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    HAL_StatusTypeDef hal_status = HAL_I2C_Mem_Read_IT(hi2c, DevAddress, MemAddress, I2C_MEMADD_SIZE_8BIT, pData, Size);
    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Mem_Write_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t MemAddress, uint8_t *pData, uint16_t Size)
{
    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    HAL_StatusTypeDef hal_status = HAL_I2C_Mem_Write_IT(hi2c, DevAddress, MemAddress, I2C_MEMADD_SIZE_8BIT, pData, Size);
    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Master_Transmit_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t *pData, uint16_t Size)
{
    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    HAL_StatusTypeDef hal_status = HAL_I2C_Master_Transmit_IT(hi2c, DevAddress, pData, Size);
    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Master_Receive_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t *pData, uint16_t Size)
{
    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    HAL_StatusTypeDef hal_status = HAL_I2C_Master_Receive_IT(hi2c, DevAddress, pData, Size);
    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static uint32_t Drv_TMP117Platform_GetError_Impl(Drv_TMP117_PlatformData_t *platform_data)
{
    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return 0;
    }
    I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    return HAL_I2C_GetError(hi2c);
}

/* --- Private platform interface instance ---
 * Only Drv_TMP117Platform_Init() (below) needs this; nothing outside this
 * file references it, so it stays internal instead of being exposed via a
 * dedicated platform header. */
static const Drv_TMP117_PlatformInterface_t gDrv_TMP117_PlatformInterface = {
    .Mem_Read_IT = Drv_TMP117Platform_Mem_Read_IT_Impl,
    .Mem_Write_IT = Drv_TMP117Platform_Mem_Write_IT_Impl,
    .Master_Transmit_IT = Drv_TMP117Platform_Master_Transmit_IT_Impl,
    .Master_Receive_IT = Drv_TMP117Platform_Master_Receive_IT_Impl,
    .GetError = Drv_TMP117Platform_GetError_Impl
};

/* --- Public platform init wrapper --- */
/* Prototype declared in Drv_TMP117.h with a generic `void *bus_handle`
 * parameter, so callers only need Drv_TMP117.h — no platform header. */
Drv_TMP117_ApiStatus_t Drv_TMP117Platform_Init(Tmp117_Handle_t *handle, void *bus_handle, uint16_t i2c_addr)
{
    return Drv_TMP117_Init(handle, bus_handle, i2c_addr, &gDrv_TMP117_PlatformInterface);
}

/* --- STM32 HAL I2C Callbacks --- */
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c; /* MISRA C:2012 Rule 2.7 - Parameter not used after initial check */
    Tmp117_Handle_t *handle = gp_active_handle;

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MemRxCpltCallback(handle);
}

void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c; /* MISRA C:2012 Rule 2.7 - Parameter not used after initial check */
    Tmp117_Handle_t *handle = gp_active_handle;

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MemTxCpltCallback(handle);
}

void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c; /* MISRA C:2012 Rule 2.7 - Parameter not used after initial check */
    Tmp117_Handle_t *handle = gp_active_handle;

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MasterTxCpltCallback(handle);
}

void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c; /* MISRA C:2012 Rule 2.7 - Parameter not used after initial check */
    Tmp117_Handle_t *handle = gp_active_handle;

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MasterRxCpltCallback(handle);
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c; /* MISRA C:2012 Rule 2.7 - Parameter not used after initial check */
    Tmp117_Handle_t *handle = gp_active_handle;

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }

    Drv_TMP117_ErrorCallback(handle);
}
