/**
 ******************************************************************************
 * @file    Drv_TMP117.h
 * @author  JKM
 * @brief   Non-blocking, platform-independent TMP117 temperature sensor driver
 *          public interface.
 * @date    2026-08-10
 ******************************************************************************
 * @details
 * This module provides a state-machine based TMP117 driver that is entirely
 * hardware-independent: it never references a microcontroller vendor's HAL
 * types or functions directly. All bus I/O is performed through the
 * `Drv_TMP117_PlatformInterface_t` function-pointer table supplied at
 * initialization, so this driver can be reused unmodified across any MCU or
 * bus implementation that provides a conforming platform interface (see
 * Drv_TMP117Platform.h/.c for the STM32 HAL I2C implementation).
 *
 * The public API is documented in Doxygen format and uses explicit wording so
 * that side effects, parameter expectations, and non-volatile operations are
 * clear and reviewable. This style is intended to align with MISRA C:2012 /
 * AMD1:2023 documentation practices by favouring deterministic behaviour,
 * explicit ownership, and unambiguous interface contracts.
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

#ifndef DRV_TMP117_H
#define DRV_TMP117_H

#include <stdbool.h>
#include <stdint.h>
#include "Timer.h"
#include "Datatype.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Register map                                                               */
/* -------------------------------------------------------------------------- */

/** @brief Temperature result register address. */
#define TMP117_REG_TEMP_RESULT             (0x00U)
/** @brief Configuration register address. */
#define TMP117_REG_CONFIGURATION           (0x01U)
/** @brief High temperature limit register address. */
#define TMP117_REG_THIGH_LIMIT             (0x02U)
/** @brief Low temperature limit register address. */
#define TMP117_REG_TLOW_LIMIT              (0x03U)
/** @brief EEPROM unlock register address. */
#define TMP117_REG_EEPROM_UL               (0x04U)
/** @brief EEPROM scratch register 1 address. */
#define TMP117_REG_EEPROM1                 (0x05U)
/** @brief EEPROM scratch register 2 address. */
#define TMP117_REG_EEPROM2                 (0x06U)
/** @brief Temperature offset register address. */
#define TMP117_REG_TEMP_OFFSET             (0x07U)
/** @brief EEPROM scratch register 3 address. */
#define TMP117_REG_EEPROM3                 (0x08U)
/** @brief Device identification register address. */
#define TMP117_REG_DEVICE_ID               (0x0FU)

/* -------------------------------------------------------------------------- */
/* Configuration register bit fields                                          */
/* -------------------------------------------------------------------------- */

/** @brief Configuration-register field bit positions. */
#define TMP117_CONFIG_HIGH_ALERT_POS       (15U)
#define TMP117_CONFIG_LOW_ALERT_POS        (14U)
#define TMP117_CONFIG_DATA_READY_POS       (13U)
#define TMP117_CONFIG_EEPROM_BUSY_POS      (12U)
#define TMP117_CONFIG_MODE_POS             (10U)
#define TMP117_CONFIG_CONV_POS             (7U)
#define TMP117_CONFIG_AVG_POS              (5U)
#define TMP117_CONFIG_THERM_MODE_POS       (4U)
#define TMP117_CONFIG_ALERT_POLARITY_POS   (3U)
#define TMP117_CONFIG_ALERT_SELECT_POS     (2U)
#define TMP117_CONFIG_SOFT_RESET_POS       (1U)

/** @brief High alert status flag bit. */
#define TMP117_CONFIG_HIGH_ALERT           (1U << TMP117_CONFIG_HIGH_ALERT_POS)
/** @brief Low alert status flag bit. */
#define TMP117_CONFIG_LOW_ALERT            (1U << TMP117_CONFIG_LOW_ALERT_POS)
/** @brief Data ready status flag bit. */
#define TMP117_CONFIG_DATA_READY           (1U << TMP117_CONFIG_DATA_READY_POS)
/** @brief EEPROM busy status flag bit. */
#define TMP117_CONFIG_EEPROM_BUSY          (1U << TMP117_CONFIG_EEPROM_BUSY_POS)
/** @brief Conversion mode field mask. */
#define TMP117_CONFIG_MODE_MASK            (3U << TMP117_CONFIG_MODE_POS)
/** @brief Conversion cycle field mask. */
#define TMP117_CONFIG_CONV_MASK            (7U << TMP117_CONFIG_CONV_POS)
/** @brief Averaging field mask. */
#define TMP117_CONFIG_AVG_MASK             (3U << TMP117_CONFIG_AVG_POS)
/** @brief Therm mode select bit. */
#define TMP117_CONFIG_THERM_MODE           (1U << TMP117_CONFIG_THERM_MODE_POS)
/** @brief ALERT output polarity select bit. */
#define TMP117_CONFIG_ALERT_POLARITY       (1U << TMP117_CONFIG_ALERT_POLARITY_POS)
/** @brief ALERT output source select bit. */
#define TMP117_CONFIG_ALERT_SELECT         (1U << TMP117_CONFIG_ALERT_SELECT_POS)
/** @brief Software reset command bit. */
#define TMP117_CONFIG_SOFT_RESET           (1U << TMP117_CONFIG_SOFT_RESET_POS)

/** @brief EEPROM unlock bit in the EEPROM unlock register. */
#define TMP117_EEPROM_UNLOCK_BIT           (1U << 15U)
/** @brief EEPROM busy mirror bit in the EEPROM unlock register. */
#define TMP117_EEPROM_UNLOCK_BUSY_BIT      (1U << 14U)

/* -------------------------------------------------------------------------- */
/* Constants                                                                  */
/* -------------------------------------------------------------------------- */

/** @brief Expected TMP117 device identifier. */
#define TMP117_DEVICE_ID_VALUE             (0x0117U)
/** @brief Temperature LSB in degrees Celsius. */
#define TMP117_TEMP_LSB_CELSIUS            (0.0078125F)
/** @brief Backward-compatible alias for temperature LSB in degrees Celsius. */
#define TMP117_RESOLUTION_C                (TMP117_TEMP_LSB_CELSIUS)
#define TMP117_MAX_TEMP_C                  (150.0F)
#define TMP117_MIN_TEMP_C                  (-55.0F)
/** @brief Minimum power-up delay used by the driver, in milliseconds. */
#define TMP117_POWER_UP_TIME_MS            (2U)
/** @brief Minimum error-timeout delay used by the driver, in milliseconds. */
#define TMP117_ERROR_TIMEOUT_MS            (10000U)
/** @brief Backward-compatible alias for the error-timeout delay macro. */
#define TMP117_ERROR_TIME_OUT              (TMP117_ERROR_TIMEOUT_MS)
/** @brief Software reset completion delay used by the driver, in milliseconds. */
#define TMP117_SOFT_RESET_TIME_MS          (2U)
/** @brief EEPROM programming completion delay from the datasheet, in milliseconds. */
#define TMP117_EEPROM_PROGRAM_TIME_MS      (7U)

/** @brief I2C address when ADD0 is tied to GND. */
#define TMP117_I2C_ADDRESS_ADD0_GND        (0x48U)
/** @brief I2C address when ADD0 is tied to VCC. */
#define TMP117_I2C_ADDRESS_ADD0_VCC        (0x49U)
/** @brief I2C address when ADD0 is tied to SDA. */
#define TMP117_I2C_ADDRESS_ADD0_SDA        (0x4AU)
/** @brief I2C address when ADD0 is tied to SCL. */
#define TMP117_I2C_ADDRESS_ADD0_SCL        (0x4BU)

/** @brief I2C general-call address used for bus-wide reset. */
#define TMP117_GENERAL_CALL_ADDRESS        (0x00U)
/** @brief General-call reset command byte. */
#define TMP117_GENERAL_CALL_RESET_CMD      (0x06U)
/** @brief SMBus alert response address. */
#define TMP117_ALERT_RESPONSE_ADDRESS      (0x0CU)

/** @brief Generic transfer and encoding helper constants. */
#define TMP117_REG_TRANSFER_SIZE_BYTES     (2U)
#define TMP117_MASTER_TRANSFER_SIZE_BYTES  (1U)
#define TMP117_I2C_ADDR_SHIFT              (1U)
#define TMP117_REG_BYTE_MSB_SHIFT          (8U)
#define TMP117_REG_BYTE_MASK               (0x00FFU)
#define TMP117_BUFFER_INDEX_0              (0U)
#define TMP117_BUFFER_INDEX_1              (1U)
#define TMP117_EEPROM_INDEX_1              (1U)
#define TMP117_EEPROM_INDEX_2              (2U)
#define TMP117_EEPROM_INDEX_3              (3U)

/** @brief TMP117 power-on default register image values. */
#define TMP117_DEFAULT_TEMP_RESULT_RAW     (0x8000U)
#define TMP117_DEFAULT_THIGH_LIMIT_RAW     (0x6000U)
#define TMP117_DEFAULT_TLOW_LIMIT_RAW      (0x8000U)
#define TMP117_DEFAULT_CONFIGURATION_RAW   (0x0220U)

/* -------------------------------------------------------------------------- */
/* Types                                                                      */
/* -------------------------------------------------------------------------- */

typedef enum
{
	DRV_TMP117_API_OK    = 0U, /**< Request accepted / completed successfully. */
	DRV_TMP117_API_ERROR = 1U, /**< Request rejected due to an invalid argument or state. */
	DRV_TMP117_API_BUSY  = 2U  /**< Driver is not ready to accept a new request. */
} Drv_TMP117_ApiStatus_t;

/**
 * @brief TMP117 conversion mode selection.
 */
typedef enum
{
	TMP117_MODE_CONTINUOUS = 0U,    /**< Continuous conversion mode. */
	TMP117_MODE_SHUTDOWN   = 1U,    /**< Shutdown mode. */
	TMP117_MODE_CONTINUOUS_ALT = 2U,/**< Alternate encoding that reads back as continuous mode. */
	TMP117_MODE_ONE_SHOT   = 3U     /**< One-shot conversion mode. */
} Tmp117_ConversionMode_t;

/**
 * @brief TMP117 averaging configuration.
 */
typedef enum
{
	TMP117_AVG_NONE = 0U, /**< No averaging. */
	TMP117_AVG_8    = 1U, /**< Average 8 conversions. */
	TMP117_AVG_32   = 2U, /**< Average 32 conversions. */
	TMP117_AVG_64   = 3U  /**< Average 64 conversions. */
} Tmp117_Averaging_t;

/**
 * @brief TMP117 continuous-conversion cycle selection.
 */
typedef enum
{
	TMP117_CONV_15MS5 = 0U, /**< 15.5 ms cycle. */
	TMP117_CONV_125MS = 1U, /**< 125 ms cycle. */
	TMP117_CONV_250MS = 2U, /**< 250 ms cycle. */
	TMP117_CONV_500MS = 3U, /**< 500 ms cycle. */
	TMP117_CONV_1S    = 4U, /**< 1 s cycle. */
	TMP117_CONV_4S    = 5U, /**< 4 s cycle. */
	TMP117_CONV_8S    = 6U, /**< 8 s cycle. */
	TMP117_CONV_16S   = 7U  /**< 16 s cycle. */
} Tmp117_ConversionCycle_t;

/**
 * @brief ALERT output behaviour selection.
 */
typedef enum
{
	TMP117_ALERT_MODE = 0U, /**< Window alert mode. */
	TMP117_THERM_MODE = 1U  /**< Thermostat mode. */
} Tmp117_AlertMode_t;

/**
 * @brief ALERT output polarity selection.
 */
typedef enum
{
	TMP117_ALERT_ACTIVE_LOW  = 0U, /**< Active-low ALERT output. */
	TMP117_ALERT_ACTIVE_HIGH = 1U  /**< Active-high ALERT output. */
} Tmp117_AlertPolarity_t;

/**
 * @brief ALERT pin source selection.
 */
typedef enum
{
	TMP117_ALERT_PIN_ALERTS     = 0U, /**< ALERT pin reflects alert flags. */
	TMP117_ALERT_PIN_DATA_READY = 1U  /**< ALERT pin reflects data-ready flag. */
} Tmp117_AlertPinMode_t;

/**
 * @brief Public driver status.
 */
typedef enum
{
	TMP117_STATUS_UNINIT = 0U, /**< Driver is not initialized. */
	TMP117_STATUS_IDLE,        /**< Driver is ready for a new request. */
	TMP117_STATUS_BUSY,        /**< Driver is processing a bus request. */
	TMP117_STATUS_WRITE_CYCLE, /**< EEPROM programming cycle is in progress. */
	TMP117_STATUS_COMPLETE,    /**< Last request completed successfully. */
	TMP117_STATUS_ERROR        /**< Driver detected an error. */
} Tmp117_Status_t;

/**
 * @brief Application-visible driver wait state.
 *
 * @details
 * This type intentionally hides the driver's internal I2C transfer states.
 * Applications can use it to make state-machine decisions without depending
 * on the driver's implementation details.
 */
typedef enum
{
	TMP117_WAIT_UNINITIALIZED = 0U, /**< Driver has not been initialized. */
	TMP117_WAIT_READY,              /**< Driver can accept a new request. */
	TMP117_WAIT_BUSY,               /**< A request is being started or processed. */
	TMP117_WAITING_FOR_TRANSFER,    /**< Waiting for an interrupt callback. */
	TMP117_WAITING_FOR_DEVICE,      /**< Waiting for the device's internal cycle. */
	TMP117_WAIT_COMPLETE,           /**< The most recent request completed. */
	TMP117_WAIT_ERROR               /**< The driver is in a fault state. */
} Tmp117_WaitState_t;

/**
 * @brief Internal driver state-machine state.
 */
typedef enum
{
	TMP117_STATE_UNINITIALIZED = 0U,
	TMP117_STATE_STARTUP_DELAY,
	TMP117_STATE_IDLE,
	TMP117_STATE_START_MEM_READ,
	TMP117_STATE_WAIT_MEM_READ,
	TMP117_STATE_START_MEM_WRITE,
	TMP117_STATE_WAIT_MEM_WRITE,
	TMP117_STATE_START_MASTER_TX,
	TMP117_STATE_WAIT_MASTER_TX,
	TMP117_STATE_EEPROM_WRITE_CYCLE,
	TMP117_STATE_START_MASTER_RX,
	TMP117_STATE_WAIT_MASTER_RX,
	TMP117_STATE_POST_RESET_DELAY,
	TMP117_STATE_ERROR
} Tmp117_State_t;

/**
 * @brief Active transfer or command type.
 */
typedef enum
{
	TMP117_OP_NONE = 0U,         /**< No operation is active. */
	TMP117_OP_READ_REG,          /**< Register read is active. */
	TMP117_OP_WRITE_REG,         /**< Register write is active. */
	TMP117_OP_GENERAL_CALL_RESET,/**< General-call reset is active. */
	TMP117_OP_ALERT_RESPONSE     /**< SMBus alert response read is active. */
} Tmp117_Operation_t;

/**
 * @brief Cached copy of key TMP117 registers and decoded status flags.
 */
typedef struct
{
	uint16_t config;           /**< Cached configuration register value. */
	uint16_t high_limit_raw;   /**< Cached high-limit register value. */
	uint16_t low_limit_raw;    /**< Cached low-limit register value. */
	uint16_t temp_offset_raw;  /**< Cached temperature offset register value. */
	uint16_t eeprom_unlock;    /**< Cached EEPROM unlock register value. */
	uint16_t eeprom1;          /**< Cached EEPROM1 register value. */
	uint16_t eeprom2;          /**< Cached EEPROM2 register value. */
	uint16_t eeprom3;          /**< Cached EEPROM3 register value. */
	uint16_t device_id;        /**< Cached device ID register value. */
	uint16_t temperature_raw;  /**< Cached raw temperature register value. */
	float temperature_c;       /**< Cached converted temperature in degrees Celsius. */
	bool data_ready;           /**< Cached data-ready flag state. */
	bool high_alert;           /**< Cached high-alert flag state. */
	bool low_alert;            /**< Cached low-alert flag state. */
	bool eeprom_busy;          /**< Cached EEPROM-busy flag state. */
} Tmp117_RegisterCache_t;

/**
 * @brief Structure to hold platform-specific data (e.g., I2C handle).
 *        The handle is a void pointer to maintain hardware independence.
 */
/**
 * @brief Platform-level status codes for hardware operations.
 */
typedef enum
{
	DRV_TMP117_PLATFORM_OK    = 0U, /**< Platform call accepted / completed successfully. */
	DRV_TMP117_PLATFORM_ERROR = 1U, /**< Platform call failed. */
	DRV_TMP117_PLATFORM_BUSY  = 2U  /**< Underlying bus peripheral is busy. */
} Drv_TMP117_PlatformStatus_t;
typedef struct
{
	void *i2c_handle; /**< Pointer to the platform-specific I2C handle. */
} Drv_TMP117_PlatformData_t;
/**
 * @brief TMP117 driver instance data.
 *
 * @note One handle instance is expected in the current implementation.
 */
typedef struct Tmp117_Handle_s
{
	Tmp117_Status_t status;                  /**< Public driver status. */
	Tmp117_State_t state;                    /**< Internal state-machine state. */
	Tmp117_Operation_t active_op;            /**< Current operation type. */
	void *hi2c;                              /**< Opaque platform-specific bus handle (e.g., an
                                                   I2C peripheral handle). Never dereferenced by
                                                   this generic driver: it is only stored, passed
                                                   back to the platform interface, and compared by
                                                   pointer value to match interrupt callbacks to
                                                   this instance. Owned and interpreted solely by
                                                   the platform layer (see Drv_TMP117Platform.c). */
	uint16_t i2c_addr;                       /**< 7-bit TMP117 device address. */
	uint8_t io_buffer[2];                    /**< Two-byte register transfer buffer. */
	uint8_t master_buffer[2];                /**< Buffer for non-register master transfers. */
	uint8_t pending_reg;                     /**< Register address associated with the active request. */
	uint16_t pending_value;                  /**< Register value associated with the active write. */
	uint8_t alert_response;                  /**< Last SMBus alert-response byte received. */
	uint32_t last_error;                     /**< Last platform-reported error code (see platform_api->GetError()). */
	Tmp117_RegisterCache_t cache;            /**< Cached register image and decoded state. */
	Drv_TMP117_PlatformData_t platform_data; /**< Platform-specific data. */
	const struct Drv_TMP117_PlatformInterface_s *platform_api; /**< Pointer to the platform interface. */
} Tmp117_Handle_t;

typedef struct Drv_TMP117_PlatformInterface_s
{
	/** @brief Start a non-blocking, interrupt-driven register (memory) read. */
	Drv_TMP117_PlatformStatus_t (*Mem_Read_IT)(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t MemAddress, uint8_t *pData, uint16_t Size);
	/** @brief Start a non-blocking, interrupt-driven register (memory) write. */
	Drv_TMP117_PlatformStatus_t (*Mem_Write_IT)(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t MemAddress, uint8_t *pData, uint16_t Size);
	/** @brief Start a non-blocking, interrupt-driven raw master transmit (no register address phase). */
	Drv_TMP117_PlatformStatus_t (*Master_Transmit_IT)(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t *pData, uint16_t Size);
	/** @brief Start a non-blocking, interrupt-driven raw master receive (no register address phase). */
	Drv_TMP117_PlatformStatus_t (*Master_Receive_IT)(Drv_TMP117_PlatformData_t *platform_data, uint16_t DevAddress, uint8_t *pData, uint16_t Size);
	/** @brief Retrieve the platform-specific error code for the most recent bus fault. */
	uint32_t (*GetError)(Drv_TMP117_PlatformData_t *platform_data);
} Drv_TMP117_PlatformInterface_t;

/**
 * @brief Function-pointer interface for application use.
 */
typedef struct
{
	Drv_TMP117_ApiStatus_t (*Init)(Tmp117_Handle_t *handle, void *bus_handle, uint16_t i2c_addr, const Drv_TMP117_PlatformInterface_t *platform_api); /**< @see Drv_TMP117_Init() */
	Drv_TMP117_ApiStatus_t (*ReadTemperatureAsync)(Tmp117_Handle_t *handle); /**< @see Drv_TMP117_ReadTemperatureAsync() */
	Drv_TMP117_ApiStatus_t (*ReadRegisterAsync)(Tmp117_Handle_t *handle, uint8_t reg); /**< @see Drv_TMP117_ReadRegisterAsync() */
	Drv_TMP117_ApiStatus_t (*WriteRegisterAsync)(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value); /**< @see Drv_TMP117_WriteRegisterAsync() */
	Drv_TMP117_ApiStatus_t (*SetMode)(Tmp117_Handle_t *handle, Tmp117_ConversionMode_t mode); /**< @see Drv_TMP117_SetMode() */
	Drv_TMP117_ApiStatus_t (*SetAveraging)(Tmp117_Handle_t *handle, Tmp117_Averaging_t avg); /**< @see Drv_TMP117_SetAveraging() */
	Drv_TMP117_ApiStatus_t (*SetConversionCycle)(Tmp117_Handle_t *handle, Tmp117_ConversionCycle_t cycle); /**< @see Drv_TMP117_SetConversionCycle() */
	Drv_TMP117_ApiStatus_t (*SetAlertConfig)(Tmp117_Handle_t *handle, Tmp117_AlertMode_t mode, Tmp117_AlertPolarity_t polarity, Tmp117_AlertPinMode_t pin_mode); /**< @see Drv_TMP117_SetAlertConfig() */
	Drv_TMP117_ApiStatus_t (*SetHighLimit)(Tmp117_Handle_t *handle, float temp_c); /**< @see Drv_TMP117_SetHighLimit() */
	Drv_TMP117_ApiStatus_t (*SetLowLimit)(Tmp117_Handle_t *handle, float temp_c); /**< @see Drv_TMP117_SetLowLimit() */
	Drv_TMP117_ApiStatus_t (*SetTemperatureOffset)(Tmp117_Handle_t *handle, float temp_c); /**< @see Drv_TMP117_SetTemperatureOffset() */
	Drv_TMP117_ApiStatus_t (*SetEepromUnlock)(Tmp117_Handle_t *handle, bool unlocked); /**< @see Drv_TMP117_SetEepromUnlock() */
	Drv_TMP117_ApiStatus_t (*WriteEepromAsync)(Tmp117_Handle_t *handle, uint8_t eeprom_index, uint16_t value); /**< @see Drv_TMP117_WriteEepromAsync() */
	Drv_TMP117_ApiStatus_t (*SoftResetAsync)(Tmp117_Handle_t *handle); /**< @see Drv_TMP117_SoftResetAsync() */
	Drv_TMP117_ApiStatus_t (*GeneralCallResetAsync)(Tmp117_Handle_t *handle); /**< @see Drv_TMP117_GeneralCallResetAsync() */
	Drv_TMP117_ApiStatus_t (*AlertResponseAsync)(Tmp117_Handle_t *handle); /**< @see Drv_TMP117_AlertResponseAsync() */
	Tmp117_Status_t (*GetStatus)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_GetStatus() */
	Tmp117_WaitState_t (*GetWaitState)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_GetWaitState() */
	uint32_t (*GetLastError)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_GetLastError() */
	bool (*IsReady)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_IsReady() */
	void (*Process)(Tmp117_Handle_t *handle); /**< @see Drv_TMP117_Process() */
	float (*GetTemperatureC)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_GetTemperatureC() */
	uint16_t (*GetRegisterShadow)(const Tmp117_Handle_t *handle, uint8_t reg); /**< @see Drv_TMP117_GetRegisterShadow() */
	bool (*IsDataReady)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_IsDataReady() */
	bool (*IsEepromBusy)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_IsEepromBusy() */
	uint8_t (*GetAlertResponseByte)(const Tmp117_Handle_t *handle); /**< @see Drv_TMP117_GetAlertResponseByte() */
} Tmp117_Interface_t;

/** @brief Singleton TMP117 interface instance. */
extern const Tmp117_Interface_t gDrv_TMP117_Interface;

/** @brief Shared timeout instance used by the driver's internal time-based
 *         states (power-up delay, soft-reset delay, EEPROM write cycle). */
extern TimerTimeOut sTmp117WaiteTimer;

/**
 * @note `gDrv_TMP117_PlatformInterface` (the concrete platform interface
 *       instance) is intentionally *not* declared here: it is a
 *       platform-specific binding, private to the platform layer's .c file
 *       (e.g., Drv_TMP117Platform.c for STM32 HAL I2C). Application code
 *       never needs to reference it directly — see
 *       `Drv_TMP117Platform_Init()` below.
 */

/**
 * @brief   Initialize a TMP117 driver instance using the platform layer's
 *          bus implementation.
 * @details Implemented in the platform layer (e.g., Drv_TMP117Platform.c),
 *          not in Drv_TMP117.c. Declared here, with a fully generic
 *          signature, purely so application code can call it after
 *          including only this header — no separate platform header is
 *          required. Internally it binds `bus_handle` and the platform's
 *          `Drv_TMP117_PlatformInterface_t` instance and forwards to
 *          `Drv_TMP117_Init()`.
 * @param[out] handle     Driver instance to initialize.
 * @param[in]  bus_handle Platform-specific bus handle (e.g., an
 *                         `I2C_HandleTypeDef *` on STM32), passed as `void *`
 *                         so this declaration stays hardware-independent.
 *                         The platform layer casts it back internally.
 * @param[in]  i2c_addr   7-bit TMP117 address.
 * @retval  DRV_TMP117_API_OK    Request accepted; driver is starting its power-up delay.
 * @retval  DRV_TMP117_API_ERROR `handle`/`bus_handle` is `NULL`, or `i2c_addr` is out of range.
 * @note    Not reentrant; call once during system/module init, not from an ISR.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117Platform_Init(Tmp117_Handle_t *handle, void *bus_handle, uint16_t i2c_addr);

void Drv_TMP117_MemRxCpltCallback(Tmp117_Handle_t *handle);
void Drv_TMP117_MemTxCpltCallback(Tmp117_Handle_t *handle);
void Drv_TMP117_MasterTxCpltCallback(Tmp117_Handle_t *handle);
void Drv_TMP117_MasterRxCpltCallback(Tmp117_Handle_t *handle);
void Drv_TMP117_ErrorCallback(Tmp117_Handle_t *handle);
/* -------------------------------------------------------------------------- */
/* Driver API                                                                 */
/* -------------------------------------------------------------------------- */

/**
 * @brief Initialize the TMP117 driver instance.
 * @details Clears the handle, stores the opaque bus handle, device address,
 *          and platform interface, seeds the register-cache power-on
 *          defaults, and starts the driver's internal power-up delay.
 *          Non-blocking: call Drv_TMP117_Process() afterwards until the
 *          driver reports ready.
 * @param[out] handle       Driver instance to initialize.
 * @param[in]  bus_handle   Opaque platform-specific bus handle (e.g., an
 *                           `I2C_HandleTypeDef *` on STM32); stored and
 *                           passed back to `platform_api` verbatim, never
 *                           dereferenced by this generic driver. Callers
 *                           normally obtain this indirectly through a
 *                           platform-specific init wrapper such as
 *                           `Drv_TMP117Platform_Init()`.
 * @param[in]  i2c_addr     7-bit TMP117 address.
 * @param[in]  platform_api Platform interface providing the non-blocking bus
 *                           primitives this driver requires. Must remain
 *                           valid for the lifetime of `handle`.
 * @retval DRV_TMP117_API_OK    Request accepted; driver is starting its power-up delay.
 * @retval DRV_TMP117_API_ERROR `handle`/`bus_handle`/`platform_api` is `NULL`,
 *                                or `i2c_addr` is out of range.
 * @note Not reentrant; call once during system/module init, not from an ISR.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_Init(Tmp117_Handle_t *handle, void *bus_handle, uint16_t i2c_addr, const Drv_TMP117_PlatformInterface_t *platform_api);

/**
 * @brief Start a non-blocking temperature register read.
 * @details Queues an interrupt-driven read of the temperature result
 *          register. Completion is reported asynchronously; poll
 *          Drv_TMP117_GetStatus()/GetWaitState() and read back the value
 *          with Drv_TMP117_GetTemperatureC().
 * @param[in,out] handle Driver instance.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `handle` is `NULL` or not initialized.
 * @note Non-blocking; poll for completion instead of waiting here.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_ReadTemperatureAsync(Tmp117_Handle_t *handle);

/**
 * @brief Start a non-blocking register read.
 * @details Queues an interrupt-driven read of any supported TMP117 register.
 *          Completion is reported asynchronously; retrieve the value with
 *          Drv_TMP117_GetRegisterShadow() once complete.
 * @param[in,out] handle Driver instance.
 * @param[in] reg Register address; must be one of the `TMP117_REG_*` values.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `reg` is not a supported register address.
 * @note Non-blocking; poll for completion instead of waiting here.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_ReadRegisterAsync(Tmp117_Handle_t *handle, uint8_t reg);

/**
 * @brief Start a non-blocking register write.
 * @details Queues an interrupt-driven write to any writable TMP117 register.
 *          EEPROM-backed registers additionally require EEPROM programming
 *          to be unlocked via Drv_TMP117_SetEepromUnlock() first.
 * @param[in,out] handle Driver instance.
 * @param[in] reg Register address; must be a writable `TMP117_REG_*` value.
 * @param[in] value Register value to write.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `reg` is not writable, or is EEPROM-backed while locked.
 * @warning If EEPROM programming is unlocked, writes to EEPROM-backed registers can become non-volatile.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_WriteRegisterAsync(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value);

/**
 * @brief Set the conversion mode field in the configuration register.
 * @details Performs a read-modify-write of the configuration register's
 *          mode field, preserving all other configuration bits.
 * @param[in,out] handle Driver instance.
 * @param[in] mode Requested conversion mode.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `mode` is not a valid `Tmp117_ConversionMode_t` value.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetMode(Tmp117_Handle_t *handle, Tmp117_ConversionMode_t mode);

/**
 * @brief Set the averaging field in the configuration register.
 * @details Performs a read-modify-write of the configuration register's
 *          averaging field, preserving all other configuration bits.
 * @param[in,out] handle Driver instance.
 * @param[in] avg Requested averaging selection.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `avg` is not a valid `Tmp117_Averaging_t` value.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetAveraging(Tmp117_Handle_t *handle, Tmp117_Averaging_t avg);

/**
 * @brief Set the conversion cycle field in the configuration register.
 * @details Performs a read-modify-write of the configuration register's
 *          conversion-cycle field, preserving all other configuration bits.
 * @param[in,out] handle Driver instance.
 * @param[in] cycle Requested conversion cycle selection.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `cycle` is not a valid `Tmp117_ConversionCycle_t` value.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetConversionCycle(Tmp117_Handle_t *handle, Tmp117_ConversionCycle_t cycle);

/**
 * @brief Configure ALERT or THERM behaviour.
 * @details Performs a read-modify-write of the configuration register's
 *          therm-mode, polarity, and ALERT-select bits, preserving all
 *          other configuration bits.
 * @param[in,out] handle Driver instance.
 * @param[in] mode Alert operating mode.
 * @param[in] polarity Output polarity.
 * @param[in] pin_mode ALERT output source selection.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR One of the enum arguments is out of range.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetAlertConfig(Tmp117_Handle_t *handle, Tmp117_AlertMode_t mode, Tmp117_AlertPolarity_t polarity, Tmp117_AlertPinMode_t pin_mode);

/**
 * @brief Set the high temperature limit register.
 * @details Converts `temp_c` to the TMP117 raw register format and queues
 *          a write to the high-limit register, clamping to the
 *          representable range.
 * @param[in,out] handle Driver instance.
 * @param[in] temp_c High limit in degrees Celsius.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetHighLimit(Tmp117_Handle_t *handle, float temp_c);

/**
 * @brief Set the low temperature limit register.
 * @details Converts `temp_c` to the TMP117 raw register format and queues
 *          a write to the low-limit register, clamping to the
 *          representable range.
 * @param[in,out] handle Driver instance.
 * @param[in] temp_c Low limit in degrees Celsius.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetLowLimit(Tmp117_Handle_t *handle, float temp_c);

/**
 * @brief Set the temperature offset register.
 * @details Converts `temp_c` to the TMP117 raw register format and queues
 *          a write to the offset register, clamping to the representable
 *          range.
 * @param[in,out] handle Driver instance.
 * @param[in] temp_c Offset in degrees Celsius.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @note This change is volatile unless EEPROM programming is unlocked.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetTemperatureOffset(Tmp117_Handle_t *handle, float temp_c);

/**
 * @brief Lock or unlock EEPROM programming.
 * @details Queues a write to the EEPROM unlock register. Must be called
 *          with `unlocked == true` before Drv_TMP117_WriteEepromAsync() or
 *          any write to an EEPROM-backed configuration register will take
 *          non-volatile effect.
 * @param[in,out] handle Driver instance.
 * @param[in] unlocked `true` to unlock EEPROM programming, `false` to lock it.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @warning When EEPROM programming is unlocked, subsequent writes to EEPROM-backed registers can permanently modify device defaults.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SetEepromUnlock(Tmp117_Handle_t *handle, bool unlocked);

/**
 * @brief Program one of the scratch EEPROM registers.
 * @details Queues a bus write to the selected EEPROM register, then
 *          transitions the driver to `TMP117_STATUS_WRITE_CYCLE` for the
 *          datasheet-specified internal programming time before reporting
 *          completion. Requires EEPROM programming to already be unlocked.
 * @param[in,out] handle Driver instance.
 * @param[in] eeprom_index EEPROM slot index. Valid values are `1U`, `2U`, and `3U`.
 * @param[in] value Value to program.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @retval DRV_TMP117_API_ERROR `eeprom_index` is out of range, or EEPROM programming is locked.
 * @warning This operation can permanently change non-volatile device contents.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_WriteEepromAsync(Tmp117_Handle_t *handle, uint8_t eeprom_index, uint16_t value);

/**
 * @brief Issue a TMP117 software reset using the configuration register.
 * @details Sets the configuration register's soft-reset bit, then restores
 *          the cached register defaults and waits out the datasheet reset
 *          delay before reporting completion.
 * @param[in,out] handle Driver instance.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_SoftResetAsync(Tmp117_Handle_t *handle);

/**
 * @brief Issue an I2C general-call reset command.
 * @details Transmits the general-call reset command byte to the I2C
 *          general-call address, then restores the cached register
 *          defaults and waits out the power-up delay before reporting
 *          completion.
 * @param[in,out] handle Driver instance.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @warning This command can affect other devices on the same bus that support general-call reset.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_GeneralCallResetAsync(Tmp117_Handle_t *handle);

/**
 * @brief Issue an SMBus alert-response transaction.
 * @details Reads one byte from the SMBus alert-response address. Retrieve
 *          the received byte with Drv_TMP117_GetAlertResponseByte() once
 *          complete.
 * @param[in,out] handle Driver instance.
 * @retval DRV_TMP117_API_OK Request queued.
 * @retval DRV_TMP117_API_BUSY Driver is not ready for a new request.
 * @warning This command can clear or service the alert state of the responding device on the shared bus.
 */
Drv_TMP117_ApiStatus_t Drv_TMP117_AlertResponseAsync(Tmp117_Handle_t *handle);

/**
 * @brief Get the current driver status.
 * @details Safe to call from any context; reads a single status enum that
 *          may be updated asynchronously by callbacks.
 *          Intended to be polled directly from an application state machine.
 * @param[in] handle Driver instance.
 * @return Current public driver status, or `TMP117_STATUS_UNINIT` for a null handle.
 */
Tmp117_Status_t Drv_TMP117_GetStatus(const Tmp117_Handle_t *handle);

/**
 * @brief Get the application-visible driver wait state.
 * @details Maps the driver's internal status and state-machine state onto
 *          the reduced, implementation-independent `Tmp117_WaitState_t` set
 *          so applications can branch without depending on internal states.
 * @param[in] handle Driver instance.
 * @return Public wait state, or `TMP117_WAIT_UNINITIALIZED` for a null handle.
 */
Tmp117_WaitState_t Drv_TMP117_GetWaitState(const Tmp117_Handle_t *handle);

/**
 * @brief Get the last platform-level error captured by the driver.
 * @details Valid after `Drv_TMP117_GetStatus()` or `GetWaitState()` reports
 *          an error; holds the value returned by the platform interface's
 *          `GetError()` callback at the time of the fault. The meaning of
 *          the code is platform-specific (e.g., an `HAL_I2C_GetError()`
 *          bitmask on STM32).
 * @param[in] handle Driver instance.
 * @return Platform-specific error code, or `0U` when no handle is supplied.
 */
uint32_t Drv_TMP117_GetLastError(const Tmp117_Handle_t *handle);

/**
 * @brief Check whether the driver can accept a new request.
 * @details True when status is `TMP117_STATUS_IDLE` or `TMP117_STATUS_COMPLETE`;
 *          false while uninitialized, busy, in an EEPROM write cycle, or in error.
 * @param[in] handle Driver instance.
 * @retval true Driver is ready.
 * @retval false Driver is not ready.
 */
bool Drv_TMP117_IsReady(const Tmp117_Handle_t *handle);

/**
 * @brief Advance the internal TMP117 state machine.
 * @details Starts queued bus transfers through the platform interface
 *          (`Mem_Read_IT`, `Mem_Write_IT`, `Master_Transmit_IT`,
 *          `Master_Receive_IT`), and services time-based states (startup
 *          delay, reset delay, EEPROM write cycle) using the `TimeOut_*`
 *          timer API. Transfer completion itself is reported by the
 *          platform layer invoking `Drv_TMP117_MemRxCpltCallback()` and its
 *          sibling completion callbacks, not by this function.
 * @param[in,out] handle Driver instance.
 * @note Call this function periodically from the application main loop or task context.
 *       It services startup, reset, and EEPROM programming timing without blocking.
 */
void Drv_TMP117_Process(Tmp117_Handle_t *handle);

/* -------------------------------------------------------------------------- */
/* Cache helpers                                                              */
/* -------------------------------------------------------------------------- */

/**
 * @brief Get the cached temperature in degrees Celsius.
 * @details Returns the value decoded from the most recent successful
 *          temperature-register read; does not trigger a new read.
 * @param[in] handle Driver instance.
 * @return Cached temperature value, or `0.0F` for a null handle.
 */
float Drv_TMP117_GetTemperatureC(const Tmp117_Handle_t *handle);

/**
 * @brief Get the cached value of a supported register.
 * @details Returns the value captured by the most recent successful read of
 *          `reg` (or write, for registers that mirror their write value);
 *          does not trigger a new bus transaction.
 * @param[in] handle Driver instance.
 * @param[in] reg Register address.
 * @return Cached register value, or `0U` if the register is unsupported.
 */
uint16_t Drv_TMP117_GetRegisterShadow(const Tmp117_Handle_t *handle, uint8_t reg);

/**
 * @brief Get the cached data-ready flag state.
 * @details Reflects the configuration register's data-ready bit as of the
 *          last register read; cleared locally after a temperature or
 *          configuration read consumes it.
 * @param[in] handle Driver instance.
 * @retval true Data-ready flag is set in the cache.
 * @retval false Data-ready flag is clear in the cache.
 */
bool Drv_TMP117_IsDataReady(const Tmp117_Handle_t *handle);

/**
 * @brief Get the cached EEPROM-busy flag state.
 * @details Set when an EEPROM-backed write is queued or its internal
 *          programming cycle is in progress; cleared once
 *          `TMP117_STATUS_WRITE_CYCLE` completes.
 * @param[in] handle Driver instance.
 * @retval true EEPROM is reported busy in the cache.
 * @retval false EEPROM is reported ready in the cache.
 */
bool Drv_TMP117_IsEepromBusy(const Tmp117_Handle_t *handle);

/**
 * @brief Get the last received SMBus alert-response byte.
 * @details Valid after Drv_TMP117_AlertResponseAsync() reports completion.
 * @param[in] handle Driver instance.
 * @return Cached alert-response byte, or `0U` for a null handle.
 */
uint8_t Drv_TMP117_GetAlertResponseByte(const Tmp117_Handle_t *handle);

#ifdef __cplusplus
}
#endif

#endif // DRV_TMP117_H
