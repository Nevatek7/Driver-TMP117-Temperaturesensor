/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file    main.h
 * @author  JKM
 * @brief   Header for main.c file.
 *          This file contains the common defines of the application.
 * @date    2026-08-10
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file in
 * the root directory of this software component. If no LICENSE file comes with
 * this software, it is provided AS-IS.
 *
 * Ported for STM32F44 ISR/async use.
 *
 * @note This code is compliant with MISRA C:2012 guidelines.
 *
 ******************************************************************************
 */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"
#include "Drv_Tmp117.h"
#include "stm32f4xx_nucleo.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

///** @brief Read and cache one TMP117 temperature result. */
//HAL_StatusTypeDef Tmp117_TestReadTemperature(Tmp117_Handle_t *handle);
///** @brief Read and cache one TMP117 register. */
//HAL_StatusTypeDef Tmp117_TestReadRegister(Tmp117_Handle_t *handle, uint8_t reg);
///** @brief Write one TMP117 register. */
//HAL_StatusTypeDef Tmp117_TestWriteRegister(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value);
///** @brief Set TMP117 conversion mode. */
//HAL_StatusTypeDef Tmp117_TestSetMode(Tmp117_Handle_t *handle, Tmp117_ConversionMode_t mode);
///** @brief Set TMP117 conversion averaging. */
//HAL_StatusTypeDef Tmp117_TestSetAveraging(Tmp117_Handle_t *handle, Tmp117_Averaging_t avg);
///** @brief Set TMP117 conversion cycle. */
//HAL_StatusTypeDef Tmp117_TestSetConversionCycle(Tmp117_Handle_t *handle, Tmp117_ConversionCycle_t cycle);
///** @brief Configure TMP117 ALERT behaviour. */
//HAL_StatusTypeDef Tmp117_TestSetAlertConfig(Tmp117_Handle_t *handle, Tmp117_AlertMode_t mode,
//    Tmp117_AlertPolarity_t polarity, Tmp117_AlertPinMode_t pin_mode);
///** @brief Set TMP117 high temperature limit. */
//HAL_StatusTypeDef Tmp117_TestSetHighLimit(Tmp117_Handle_t *handle, float temp_c);
///** @brief Set TMP117 low temperature limit. */
//HAL_StatusTypeDef Tmp117_TestSetLowLimit(Tmp117_Handle_t *handle, float temp_c);
///** @brief Set TMP117 temperature offset. */
//HAL_StatusTypeDef Tmp117_TestSetTemperatureOffset(Tmp117_Handle_t *handle, float temp_c);
///** @brief Set or clear the TMP117 EEPROM unlock bit. */
//HAL_StatusTypeDef Tmp117_TestSetEepromUnlock(Tmp117_Handle_t *handle, bool unlocked);
///** @brief Program one TMP117 EEPROM scratch register. */
//HAL_StatusTypeDef Tmp117_TestWriteEeprom(Tmp117_Handle_t *handle, uint8_t index, uint16_t value);
///** @brief Issue a TMP117 software reset. */
//HAL_StatusTypeDef Tmp117_TestSoftReset(Tmp117_Handle_t *handle);
///** @brief Issue an I2C general-call reset. */
//HAL_StatusTypeDef Tmp117_TestGeneralCallReset(Tmp117_Handle_t *handle);
///** @brief Issue an SMBus alert-response transaction. */
//HAL_StatusTypeDef Tmp117_TestAlertResponse(Tmp117_Handle_t *handle);
///** @brief Execute the configured individual TMP117 tests. */
//HAL_StatusTypeDef Tmp117_RunIndividualTests(Tmp117_Handle_t *handle);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define USART_TX_Pin GPIO_PIN_2
#define USART_TX_GPIO_Port GPIOA
#define USART_RX_Pin GPIO_PIN_3
#define USART_RX_GPIO_Port GPIOA
#define TMS_Pin GPIO_PIN_13
#define TMS_GPIO_Port GPIOA
#define TCK_Pin GPIO_PIN_14
#define TCK_GPIO_Port GPIOA
#define SWO_Pin GPIO_PIN_3
#define SWO_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
