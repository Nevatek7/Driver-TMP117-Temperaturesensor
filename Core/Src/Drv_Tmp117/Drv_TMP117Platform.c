/**
 ******************************************************************************
 * @file    Drv_TMP117Platform.c
 * @author  JKM
 * @brief   Platform-dependent implementation for the Drv_TMP117 driver (STM32 HAL).
 * @date    2026-08-10
 ******************************************************************************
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
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 JKM. All rights reserved.
 *
 * Ported for STM32F44 ISR/async use.
 *
 * @note This code is compliant with MISRA C:2012 guidelines.
 *
 ******************************************************************************
 */

#include "Drv_TMP117.h"
#include "stm32f4xx_hal.h" /* Vendor HAL: confined to this platform layer. */
#include <stddef.h>        /* NULL */

/* Maximum number of distinct I2C bus handles that can be tracked for active
 * TMP117 transfers at once. Increase if your platform uses more buses. */
#define TMP117_PLATFORM_MAX_I2C_BUSES (4U)
#define TMP117_PLATFORM_FIRST_INDEX   (0U)
#define TMP117_PLATFORM_NO_ERROR_CODE (0U)

typedef struct
{
    void *bus_handle;
    Tmp117_Handle_t *active_handle;
} Tmp117_PlatformBusBinding_t;

static Tmp117_PlatformBusBinding_t s_tmp117_bus_bindings[TMP117_PLATFORM_MAX_I2C_BUSES];

static Tmp117_Handle_t *tmp117_platform_owner_from_data(const Drv_TMP117_PlatformData_t *platform_data)
{
    if (NULL == platform_data)
    {
        return NULL;
    }

    return (Tmp117_Handle_t *)((uintptr_t)platform_data - (uintptr_t)offsetof(Tmp117_Handle_t, platform_data));
}

static bool tmp117_platform_set_active_handle(void *bus_handle, Tmp117_Handle_t *handle)
{
    uint32_t idx;
    uint32_t free_idx;
    bool has_free = false;

    if ((NULL == bus_handle) || (NULL == handle))
    {
        return false;
    }

    free_idx = TMP117_PLATFORM_FIRST_INDEX;
    for (idx = TMP117_PLATFORM_FIRST_INDEX; idx < TMP117_PLATFORM_MAX_I2C_BUSES; idx++)
    {
        if (s_tmp117_bus_bindings[idx].bus_handle == bus_handle)
        {
            s_tmp117_bus_bindings[idx].active_handle = handle;
            return true;
        }

        if ((!has_free) && (NULL == s_tmp117_bus_bindings[idx].bus_handle))
        {
            has_free = true;
            free_idx = idx;
        }
    }

    if (!has_free)
    {
        return false;
    }

    s_tmp117_bus_bindings[free_idx].bus_handle = bus_handle;
    s_tmp117_bus_bindings[free_idx].active_handle = handle;
    return true;
}

static Tmp117_Handle_t *tmp117_platform_get_active_handle(void *bus_handle)
{
    uint32_t idx;

    if (NULL == bus_handle)
    {
        return NULL;
    }

    for (idx = TMP117_PLATFORM_FIRST_INDEX; idx < TMP117_PLATFORM_MAX_I2C_BUSES; idx++)
    {
        if (s_tmp117_bus_bindings[idx].bus_handle == bus_handle)
        {
            return s_tmp117_bus_bindings[idx].active_handle;
        }
    }

    return NULL;
}

static void tmp117_platform_clear_active_handle(void *bus_handle)
{
    uint32_t idx;

    if (NULL == bus_handle)
    {
        return;
    }

    for (idx = TMP117_PLATFORM_FIRST_INDEX; idx < TMP117_PLATFORM_MAX_I2C_BUSES; idx++)
    {
        if (s_tmp117_bus_bindings[idx].bus_handle == bus_handle)
        {
            s_tmp117_bus_bindings[idx].active_handle = NULL;
            break;
        }
    }
}

/* --- Private functions for the platform interface implementation --- */

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Mem_Read_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t MemAddress, uint8_t *pData, uint16_t Size)
{
    Tmp117_Handle_t *owner_handle;
    Tmp117_Handle_t *previous_handle;
    I2C_HandleTypeDef *hi2c;
    HAL_StatusTypeDef hal_status;

    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    owner_handle = tmp117_platform_owner_from_data(platform_data);
    if ((NULL == owner_handle) || (owner_handle->platform_data.i2c_handle != platform_data->i2c_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    previous_handle = tmp117_platform_get_active_handle(platform_data->i2c_handle);
    if (!tmp117_platform_set_active_handle(platform_data->i2c_handle, owner_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    hal_status = HAL_I2C_Mem_Read_IT(hi2c, DevAddress, MemAddress, I2C_MEMADD_SIZE_8BIT, pData, Size);
    if (HAL_OK != hal_status)
    {
        if (NULL != previous_handle)
        {
            (void)tmp117_platform_set_active_handle(platform_data->i2c_handle, previous_handle);
        }
        else
        {
            tmp117_platform_clear_active_handle(platform_data->i2c_handle);
        }
    }

    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Mem_Write_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t MemAddress, uint8_t *pData, uint16_t Size)
{
    Tmp117_Handle_t *owner_handle;
    Tmp117_Handle_t *previous_handle;
    I2C_HandleTypeDef *hi2c;
    HAL_StatusTypeDef hal_status;

    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    owner_handle = tmp117_platform_owner_from_data(platform_data);
    if ((NULL == owner_handle) || (owner_handle->platform_data.i2c_handle != platform_data->i2c_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    previous_handle = tmp117_platform_get_active_handle(platform_data->i2c_handle);
    if (!tmp117_platform_set_active_handle(platform_data->i2c_handle, owner_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    hal_status = HAL_I2C_Mem_Write_IT(hi2c, DevAddress, MemAddress, I2C_MEMADD_SIZE_8BIT, pData, Size);
    if (HAL_OK != hal_status)
    {
        if (NULL != previous_handle)
        {
            (void)tmp117_platform_set_active_handle(platform_data->i2c_handle, previous_handle);
        }
        else
        {
            tmp117_platform_clear_active_handle(platform_data->i2c_handle);
        }
    }

    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Master_Transmit_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t *pData, uint16_t Size)
{
    Tmp117_Handle_t *owner_handle;
    Tmp117_Handle_t *previous_handle;
    I2C_HandleTypeDef *hi2c;
    HAL_StatusTypeDef hal_status;

    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    owner_handle = tmp117_platform_owner_from_data(platform_data);
    if ((NULL == owner_handle) || (owner_handle->platform_data.i2c_handle != platform_data->i2c_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    previous_handle = tmp117_platform_get_active_handle(platform_data->i2c_handle);
    if (!tmp117_platform_set_active_handle(platform_data->i2c_handle, owner_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    hal_status = HAL_I2C_Master_Transmit_IT(hi2c, DevAddress, pData, Size);
    if (HAL_OK != hal_status)
    {
        if (NULL != previous_handle)
        {
            (void)tmp117_platform_set_active_handle(platform_data->i2c_handle, previous_handle);
        }
        else
        {
            tmp117_platform_clear_active_handle(platform_data->i2c_handle);
        }
    }

    switch (hal_status)
    {
        case HAL_OK:      return DRV_TMP117_PLATFORM_OK;
        case HAL_BUSY:    return DRV_TMP117_PLATFORM_BUSY;
        default:          return DRV_TMP117_PLATFORM_ERROR;
    }
}

static Drv_TMP117_PlatformStatus_t Drv_TMP117Platform_Master_Receive_IT_Impl(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t *pData, uint16_t Size)
{
    Tmp117_Handle_t *owner_handle;
    Tmp117_Handle_t *previous_handle;
    I2C_HandleTypeDef *hi2c;
    HAL_StatusTypeDef hal_status;

    if (platform_data == NULL || platform_data->i2c_handle == NULL)
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    owner_handle = tmp117_platform_owner_from_data(platform_data);
    if ((NULL == owner_handle) || (owner_handle->platform_data.i2c_handle != platform_data->i2c_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    previous_handle = tmp117_platform_get_active_handle(platform_data->i2c_handle);
    if (!tmp117_platform_set_active_handle(platform_data->i2c_handle, owner_handle))
    {
        return DRV_TMP117_PLATFORM_ERROR;
    }

    hi2c = (I2C_HandleTypeDef *)platform_data->i2c_handle;
    hal_status = HAL_I2C_Master_Receive_IT(hi2c, DevAddress, pData, Size);
    if (HAL_OK != hal_status)
    {
        if (NULL != previous_handle)
        {
            (void)tmp117_platform_set_active_handle(platform_data->i2c_handle, previous_handle);
        }
        else
        {
            tmp117_platform_clear_active_handle(platform_data->i2c_handle);
        }
    }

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
        return TMP117_PLATFORM_NO_ERROR_CODE;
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
    Drv_TMP117_ApiStatus_t api_status;

    api_status = Drv_TMP117_Init(handle, bus_handle, i2c_addr, &gDrv_TMP117_PlatformInterface);
    return api_status;
}

/* --- STM32 HAL I2C Callbacks --- */
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    Tmp117_Handle_t *handle = tmp117_platform_get_active_handle((void *)hi2c);

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MemRxCpltCallback(handle);
    tmp117_platform_clear_active_handle((void *)hi2c);
}

void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    Tmp117_Handle_t *handle = tmp117_platform_get_active_handle((void *)hi2c);

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MemTxCpltCallback(handle);
    tmp117_platform_clear_active_handle((void *)hi2c);
}

void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    Tmp117_Handle_t *handle = tmp117_platform_get_active_handle((void *)hi2c);

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MasterTxCpltCallback(handle);
    tmp117_platform_clear_active_handle((void *)hi2c);
}

void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    Tmp117_Handle_t *handle = tmp117_platform_get_active_handle((void *)hi2c);

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }
    Drv_TMP117_MasterRxCpltCallback(handle);
    tmp117_platform_clear_active_handle((void *)hi2c);
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    Tmp117_Handle_t *handle = tmp117_platform_get_active_handle((void *)hi2c);

    if ((NULL == handle) || (handle->hi2c != (void *)hi2c))
    {
        return;
    }

    Drv_TMP117_ErrorCallback(handle);
    tmp117_platform_clear_active_handle((void *)hi2c);
}
