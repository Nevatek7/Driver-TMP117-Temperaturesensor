/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *sssss
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
#define TMP117_ENABLE_EEPROM_PROGRAMMING_DEMO   0U
#define TMP117_ENABLE_ALERT_RESPONSE_DEMO       0U
#define TMP117_ENABLE_DESTRUCTIVE_TESTS         0U
#define TMP117_OPERATION_TIMEOUT_MS             1000U

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/

/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
Tmp117_Handle_t TmpHandle;

typedef enum
{
	TMP117_DEMO_INIT = 0,
	TMP117_DEMO_READ_DEVICE_ID,
	TMP117_DEMO_WAIT_DEVICE_ID,
	TMP117_DEMO_READ_CONFIG,
	TMP117_DEMO_WAIT_CONFIG,
	TMP117_DEMO_SET_MODE,
	TMP117_DEMO_WAIT_MODE,
	TMP117_DEMO_SET_AVG,
	TMP117_DEMO_WAIT_AVG,
	TMP117_DEMO_SET_CYCLE,
	TMP117_DEMO_WAIT_CYCLE,
	TMP117_DEMO_SET_ALERT_CFG,
	TMP117_DEMO_WAIT_ALERT_CFG,
	TMP117_DEMO_SET_HIGH_LIMIT,
	TMP117_DEMO_WAIT_HIGH_LIMIT,
	TMP117_DEMO_SET_LOW_LIMIT,
	TMP117_DEMO_WAIT_LOW_LIMIT,
	TMP117_DEMO_SET_OFFSET,
	TMP117_DEMO_WAIT_OFFSET,
#if TMP117_ENABLE_EEPROM_PROGRAMMING_DEMO
	TMP117_DEMO_UNLOCK_EEPROM,
	TMP117_DEMO_WAIT_UNLOCK_EEPROM,
	TMP117_DEMO_WRITE_EEPROM2,
	TMP117_DEMO_WAIT_WRITE_EEPROM2,
	TMP117_DEMO_POLL_EEPROM_BUSY,
	TMP117_DEMO_WAIT_POLL_EEPROM_BUSY,
	TMP117_DEMO_GENERAL_RESET,
	TMP117_DEMO_WAIT_GENERAL_RESET,
	TMP117_DEMO_VERIFY_EEPROM2,
	TMP117_DEMO_WAIT_VERIFY_EEPROM2,
#endif
#if TMP117_ENABLE_ALERT_RESPONSE_DEMO
	TMP117_DEMO_ALERT_RESPONSE,
	TMP117_DEMO_WAIT_ALERT_RESPONSE,
#endif
	TMP117_DEMO_START_TEMP_READ,
	TMP117_DEMO_WAIT_TEMP_READ,
	TMP117_DEMO_PROCESS_RESULTS,
	TMP117_DEMO_IDLE,
	TMP117_DEMO_ERROR
} Tmp117_DemoState_t;

static Tmp117_DemoState_t sTmp117DemoState = TMP117_DEMO_INIT;
#if TMP117_ENABLE_ALERT_RESPONSE_DEMO
static uint8_t sTmp117LastAlertResponse = 0U;
#endif

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void); /* MISRA C:2012 Rule 8.4 - function declaration */
/* USER CODE BEGIN PFP */
void RunTmp117Example(void);

void Tmp117_TemperatureReadTask(Tmp117_Handle_t *handle);
void Tmp117_TemperatureRead(Tmp117_Handle_t *handle);
/** @brief Read and cache one TMP117 temperature result. */
HAL_StatusTypeDef Tmp117_TestReadTemperature(Tmp117_Handle_t *handle);
/** @brief Read and cache one TMP117 register. */
HAL_StatusTypeDef Tmp117_TestReadRegister(Tmp117_Handle_t *handle, uint8_t reg);
/** @brief Write one TMP117 register. */
HAL_StatusTypeDef Tmp117_TestWriteRegister(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value);
/** @brief Set TMP117 conversion mode. */
HAL_StatusTypeDef Tmp117_TestSetMode(Tmp117_Handle_t *handle, Tmp117_ConversionMode_t mode);
/** @brief Set TMP117 conversion averaging. */
HAL_StatusTypeDef Tmp117_TestSetAveraging(Tmp117_Handle_t *handle, Tmp117_Averaging_t avg);
/** @brief Set TMP117 conversion cycle. */
HAL_StatusTypeDef Tmp117_TestSetConversionCycle(Tmp117_Handle_t *handle, Tmp117_ConversionCycle_t cycle);
/** @brief Configure TMP117 ALERT behaviour. */
HAL_StatusTypeDef Tmp117_TestSetAlertConfig(Tmp117_Handle_t *handle, Tmp117_AlertMode_t mode,
    Tmp117_AlertPolarity_t polarity, Tmp117_AlertPinMode_t pin_mode);
/** @brief Set TMP117 high temperature limit. */
HAL_StatusTypeDef Tmp117_TestSetHighLimit(Tmp117_Handle_t *handle, float temp_c);
/** @brief Set TMP117 low temperature limit. */
HAL_StatusTypeDef Tmp117_TestSetLowLimit(Tmp117_Handle_t *handle, float temp_c);
/** @brief Set TMP117 temperature offset. */
HAL_StatusTypeDef Tmp117_TestSetTemperatureOffset(Tmp117_Handle_t *handle, float temp_c);
/** @brief Set or clear the TMP117 EEPROM unlock bit. */
HAL_StatusTypeDef Tmp117_TestSetEepromUnlock(Tmp117_Handle_t *handle, bool unlocked);
/** @brief Program one TMP117 EEPROM scratch register. */
HAL_StatusTypeDef Tmp117_TestWriteEeprom(Tmp117_Handle_t *handle, uint8_t index, uint16_t value);
/** @brief Issue a TMP117 software reset. */
HAL_StatusTypeDef Tmp117_TestSoftReset(Tmp117_Handle_t *handle);
/** @brief Issue an I2C general-call reset. */
HAL_StatusTypeDef Tmp117_TestGeneralCallReset(Tmp117_Handle_t *handle);
/** @brief Issue an SMBus alert-response transaction. */
HAL_StatusTypeDef Tmp117_TestAlertResponse(Tmp117_Handle_t *handle);
/** @brief Execute the configured individual TMP117 tests. */
void Tmp117_RunIndividualTests(Tmp117_Handle_t *handle);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{
	/* USER CODE BEGIN 1 */
	uint8_t i = 0U;
	HAL_StatusTypeDef scan_status;

	/* USER CODE END 1 */

	/* MCU Configuration--------------------------------------------------------*/

	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();

	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* Configure the system clock */
	SystemClock_Config();

	/* USER CODE BEGIN SysInit */

	/* USER CODE END SysInit */

	/* Initialize all configured peripherals */
	MX_I2C1_Init();
	MX_USART2_UART_Init();
	for (i = 1U; i < 128U; i++)
	{
		scan_status = HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)((uint16_t)i << 1U), 3U, 5U);
		if (HAL_OK != scan_status) /* No ACK Received At That Address */
		{
			/* Address not present on the bus; nothing to do. */
		}
		else
		{
			/* Address ACKed; nothing to do here besides the scan itself. */
		}
	}

	/* USER CODE BEGIN 2 */
	/* Initialize the TMP117 driver; this must succeed before the driver's
	 * Process()/read task functions are called below. */
	if (DRV_TMP117_API_OK != Drv_TMP117Platform_Init(&TmpHandle, &hi2c1, TMP117_I2C_ADDRESS_ADD0_VCC))
	{
		/* Initialization failed (bad handle/address); nothing further to do here. */
	}
	Tmp117_RunIndividualTests(&TmpHandle);

	sTmp117DemoState = TMP117_DEMO_INIT;
	/* USER CODE END 2 */

	/* Infinite loop */
	/* USER CODE BEGIN WHILE */
	while (1)
	{
		/* USER CODE BEGIN 1 */
		Tmp117_TemperatureReadTask(&TmpHandle);
		/* USER CODE END 1 */
	}
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void)
{
	RCC_OscInitTypeDef RCC_OscInitStruct = {0};
	RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

	/** Configure the main internal regulator output voltage
	 */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
	RCC_OscInitStruct.PLL.PLLM = 16;
	RCC_OscInitStruct.PLL.PLLN = 336;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
	RCC_OscInitStruct.PLL.PLLQ = 2;
	RCC_OscInitStruct.PLL.PLLR = 2;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
	{
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
			|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
	{
		Error_Handler();
	}
}

/**
 * @brief I2C1 Initialization Function
 * @param None
 * @retval None
 */
static void MX_I2C1_Init(void)
{

	/* USER CODE BEGIN I2C1_Init 0 */

	/* USER CODE END I2C1_Init 0 */

	/* USER CODE BEGIN I2C1_Init 1 */

	/* USER CODE END I2C1_Init 1 */
	hi2c1.Instance = I2C1;
	hi2c1.Init.ClockSpeed = 100000;
	hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
	hi2c1.Init.OwnAddress1 = 0;
	hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
	hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
	hi2c1.Init.OwnAddress2 = 0;
	hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
	hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
	if (HAL_I2C_Init(&hi2c1) != HAL_OK)
	{
		Error_Handler();
	}
	/* USER CODE BEGIN I2C1_Init 2 */

	/* USER CODE END I2C1_Init 2 */

}

/**
 * @brief USART2 Initialization Function
 * @param None
 * @retval None
 */
static void MX_USART2_UART_Init(void)
{

	/* USER CODE BEGIN USART2_Init 0 */

	/* USER CODE END USART2_Init 0 */

	/* USER CODE BEGIN USART2_Init 1 */

	/* USER CODE END USART2_Init 1 */
	huart2.Instance = USART2;
	huart2.Init.BaudRate = 115200;
	huart2.Init.WordLength = UART_WORDLENGTH_8B;
	huart2.Init.StopBits = UART_STOPBITS_1;
	huart2.Init.Parity = UART_PARITY_NONE;
	huart2.Init.Mode = UART_MODE_TX_RX;
	huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
	huart2.Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(&huart2) != HAL_OK)
	{
		Error_Handler();
	}
	/* USER CODE BEGIN USART2_Init 2 */

	/* USER CODE END USART2_Init 2 */

}

/* USER CODE BEGIN 4 */

/**
 * @brief Retargets the C library printf function to the USART.
 * @param file File descriptor
 * @param ptr Pointer to the data to be written
 * @param len Length of the data
 * @return The number of characters written
 */
int _write(int file, char *ptr, int len)
{
  HAL_UART_Transmit(&huart2, (uint8_t*)ptr, len, HAL_MAX_DELAY);
  return len;
}

/**
 * @brief Wait until the TMP117 driver accepts a new request.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] timeout_ms Maximum wait time in milliseconds.
 * @return `HAL_OK` when the driver is ready, `HAL_ERROR` on driver error, or
 *         `HAL_TIMEOUT` when the timeout expires.
 */
static HAL_StatusTypeDef Tmp117_WaitUntilReady(Tmp117_Handle_t *handle, uint32_t timeout_ms)
{
    static TimerTimeOut sDemoIdleTimer;
	if (NULL == handle)
	{
		return HAL_ERROR;
	}
	TimeOut_Init(&sDemoIdleTimer);
	TimeOut_Start(&sDemoIdleTimer, timeout_ms);

	while (!gDrv_TMP117_Interface.IsReady(handle))
	{
		gDrv_TMP117_Interface.Process(handle);
		if (TMP117_STATUS_ERROR == gDrv_TMP117_Interface.GetStatus(handle))
		{
			return HAL_ERROR;
		}
		if( TRUE == TimeOut_IsTimeout(&sDemoIdleTimer) )
		{
			return HAL_TIMEOUT;
		}
	}

	return HAL_OK;
}

/**
 * @brief Wait for one queued TMP117 request to complete.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] timeout_ms Maximum wait time in milliseconds.
 * @return `HAL_OK` on completion, `HAL_ERROR` on driver error, or
 *         `HAL_TIMEOUT` when the timeout expires.
 */
static HAL_StatusTypeDef Tmp117_WaitForCompletion(Tmp117_Handle_t *handle, uint32_t timeout_ms)
{
    static TimerTimeOut sDemoIdleTimer;
	TimeOut_Init(&sDemoIdleTimer);
	TimeOut_Start(&sDemoIdleTimer, timeout_ms);
	while (gDrv_TMP117_Interface.GetWaitState(handle) != TMP117_WAIT_COMPLETE)
	{
		gDrv_TMP117_Interface.Process(handle);
		if (gDrv_TMP117_Interface.GetWaitState(handle) == TMP117_WAIT_ERROR)
		{
			return HAL_ERROR;
		}
		if( TRUE == TimeOut_IsTimeout(&sDemoIdleTimer) )
		{
			return HAL_TIMEOUT;
		}
	}
    // Process one more time to transition from COMPLETE to READY
    gDrv_TMP117_Interface.Process(handle);
	return HAL_OK;
}
/**
 * @brief Read and cache the TMP117 temperature once.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestReadTemperature(Tmp117_Handle_t *handle)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status)
	{
		status = gDrv_TMP117_Interface.ReadTemperatureAsync(handle);
	}
	if (HAL_OK == status)
	{
		status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS);
	}
	return status;
}

/**
 * @brief Read and cache one TMP117 register.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] reg TMP117 register address.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestReadRegister(Tmp117_Handle_t *handle, uint8_t reg)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status)
	{
		status = gDrv_TMP117_Interface.ReadRegisterAsync(handle, reg);
	}
	if (HAL_OK == status)
	{
		status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS);
	}
	return status;
}

/**
 * @brief Write one volatile TMP117 register.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] reg Writable TMP117 register address.
 * @param[in] value Register value.
 * @return HAL operation status.
 * @warning EEPROM-backed writes require a prior explicit EEPROM unlock.
 */
HAL_StatusTypeDef Tmp117_TestWriteRegister(Tmp117_Handle_t *handle, uint8_t reg, uint16_t value)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status)
	{
		status = gDrv_TMP117_Interface.WriteRegisterAsync(handle, reg, value);
	}
	if (HAL_OK == status)
	{
		status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS);
	}
	return status;
}

/**
 * @brief Set TMP117 conversion mode and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] mode Requested conversion mode.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetMode(Tmp117_Handle_t *handle, Tmp117_ConversionMode_t mode)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetMode(handle, mode); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS+TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Set TMP117 conversion averaging and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] avg Requested averaging selection.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetAveraging(Tmp117_Handle_t *handle, Tmp117_Averaging_t avg)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetAveraging(handle, avg); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Set TMP117 conversion cycle and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] cycle Requested conversion cycle.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetConversionCycle(Tmp117_Handle_t *handle, Tmp117_ConversionCycle_t cycle)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS*5);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetConversionCycle(handle, cycle); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS*5); }
	return status;
}

/**
 * @brief Configure TMP117 ALERT behaviour and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] mode ALERT or THERM mode.
 * @param[in] polarity ALERT output polarity.
 * @param[in] pin_mode ALERT output source.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetAlertConfig(Tmp117_Handle_t *handle, Tmp117_AlertMode_t mode,
		Tmp117_AlertPolarity_t polarity, Tmp117_AlertPinMode_t pin_mode)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS*5);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetAlertConfig(handle, mode, polarity, pin_mode); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS*5); }
	return status;
}

/**
 * @brief Set the TMP117 high temperature limit and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] temp_c Limit in degrees Celsius.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetHighLimit(Tmp117_Handle_t *handle, float temp_c)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetHighLimit(handle, temp_c); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Set the TMP117 low temperature limit and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] temp_c Limit in degrees Celsius.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetLowLimit(Tmp117_Handle_t *handle, float temp_c)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetLowLimit(handle, temp_c); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Set the TMP117 temperature offset and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] temp_c Offset in degrees Celsius.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSetTemperatureOffset(Tmp117_Handle_t *handle, float temp_c)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetTemperatureOffset(handle, temp_c); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Set or clear the TMP117 EEPROM unlock bit.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] unlocked `true` enables EEPROM programming.
 * @return HAL operation status.
 * @warning Keep EEPROM programming locked unless non-volatile writes are intentional.
 */
HAL_StatusTypeDef Tmp117_TestSetEepromUnlock(Tmp117_Handle_t *handle, bool unlocked)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SetEepromUnlock(handle, unlocked); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Program one TMP117 EEPROM scratch register.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @param[in] index EEPROM index from 1 to 3.
 * @param[in] value Value to program.
 * @return HAL operation status.
 * @warning This can permanently change the sensor's non-volatile contents.
 */
HAL_StatusTypeDef Tmp117_TestWriteEeprom(Tmp117_Handle_t *handle, uint8_t index, uint16_t value)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.WriteEepromAsync(handle, index, value); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Issue a TMP117 software reset and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestSoftReset(Tmp117_Handle_t *handle)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.SoftResetAsync(handle); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS + TMP117_SOFT_RESET_TIME_MS); }
	return status;
}

/**
 * @brief Issue an I2C general-call reset and wait for completion.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @return HAL operation status.
 * @warning This may reset other compatible devices on the same I2C bus.
 */
HAL_StatusTypeDef Tmp117_TestGeneralCallReset(Tmp117_Handle_t *handle)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.GeneralCallResetAsync(handle); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Issue an SMBus alert-response transaction.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @return HAL operation status.
 */
HAL_StatusTypeDef Tmp117_TestAlertResponse(Tmp117_Handle_t *handle)
{
	HAL_StatusTypeDef status = Tmp117_WaitUntilReady(handle, TMP117_OPERATION_TIMEOUT_MS);

	if (HAL_OK == status) { status = gDrv_TMP117_Interface.AlertResponseAsync(handle); }
	if (HAL_OK == status) { status = Tmp117_WaitForCompletion(handle, TMP117_OPERATION_TIMEOUT_MS); }
	return status;
}

/**
 * @brief Execute the safe individual TMP117 operation tests before the main loop.
 * @param[in,out] handle Initialized TMP117 driver instance.
 * @return `HAL_OK` when all enabled tests complete successfully.
 * @note EEPROM programming and bus-wide reset tests are disabled by default.
 */
void Tmp117_RunIndividualTests(Tmp117_Handle_t *handle)
{
	HAL_StatusTypeDef status = Tmp117_TestReadRegister(handle, TMP117_REG_DEVICE_ID);

	uint16_t DeviceId = gDrv_TMP117_Interface.GetRegisterShadow(handle, TMP117_REG_DEVICE_ID);

		status = Tmp117_TestReadRegister(handle, TMP117_REG_CONFIGURATION);

	status = Tmp117_TestSetMode(handle, TMP117_MODE_CONTINUOUS);

	status = Tmp117_TestSetAveraging(handle, TMP117_AVG_NONE);

	status = Tmp117_TestSetConversionCycle(handle, TMP117_CONV_1S);

		 status = Tmp117_TestSetAlertConfig(handle, TMP117_ALERT_MODE, TMP117_ALERT_ACTIVE_LOW, TMP117_ALERT_PIN_ALERTS);

	status = Tmp117_TestSetHighLimit(handle, 30.0F);

	status = Tmp117_TestSetLowLimit(handle, 0.0F);

		status = Tmp117_TestSetTemperatureOffset(handle, 0.0F);

	status = Tmp117_TestReadTemperature(handle);

	status = Tmp117_TestSetEepromUnlock(handle, false);


#if TMP117_ENABLE_DESTRUCTIVE_TESTS
	if (HAL_OK == status) { status = Tmp117_TestSetEepromUnlock(handle, true); }
	if (HAL_OK == status) { status = Tmp117_TestWriteEeprom(handle, 2U, 0xA55AU); }
	if (HAL_OK == status) { status = Tmp117_TestSetEepromUnlock(handle, false); }
	if (HAL_OK == status) { status = Tmp117_TestSoftReset(handle); }
	if (HAL_OK == status) { status = Tmp117_TestGeneralCallReset(handle); }
	if (HAL_OK == status) { status = Tmp117_TestAlertResponse(handle); }
#endif

}

/**
 * @brief   Periodic non-blocking TMP117 temperature acquisition task.
 * @details Call once per main-loop iteration. Advances the driver state
 *          machine, starts one ReadTemperatureAsync() request per interval
 *          once the driver is ready, and prints the result on completion.
 *          If the driver reports an unrecovered error, reinitializes it so
 *          acquisition can resume on a later iteration.
 * @param[in,out] handle  Driver instance.
 * @retval  None
 * @note    Non-blocking; performs at most one driver request per call.
 */
void Tmp117_TemperatureReadTask(Tmp117_Handle_t *handle)
{
    static TimerTimeOut sDemoIdleTimer;
	static bool sReadPending = true;
	/* Snapshot before Process() advances the state machine, since Process()
	 * collapses a just-completed transfer's one-shot COMPLETE status back
	 * to IDLE/READY within the same call it is observed in. */
	Tmp117_WaitState_t wait_state = gDrv_TMP117_Interface.GetWaitState(handle);

	if (TMP117_WAIT_ERROR == wait_state)
	{
		sReadPending = false;
		if (DRV_TMP117_API_OK != Drv_TMP117Platform_Init(&TmpHandle, &hi2c1, TMP117_I2C_ADDRESS_ADD0_VCC))
		{
			/* Re-init failed; retry on the next error observation. */
		}
	}
	else if (sReadPending)
	{
		sReadPending = false;
		TimeOut_Init(&sDemoIdleTimer);
		TimeOut_Start(&sDemoIdleTimer, TMP117_OPERATION_TIMEOUT_MS);
	}
	else if (TMP117_WAIT_READY == wait_state)
	{
		if( TRUE == TimeOut_IsTimeout(&sDemoIdleTimer) )
		{
			if (DRV_TMP117_API_OK == gDrv_TMP117_Interface.ReadTemperatureAsync(handle))
			{
				sReadPending = true;
			}
		}
	}
	gDrv_TMP117_Interface.Process(handle);
}
void Tmp117_TemperatureRead(Tmp117_Handle_t *handle)
{
    static TimerTimeOut sReadTimer;
    static bool sTimerInitialized = false;
    static bool sReadPending = false; // A read is in progress
    static float sLastTemperature = 0.0F; // To store the last read temperature

    // Initialize timer on first run
    if (!sTimerInitialized)
    {
        TimeOut_Init(&sReadTimer);
        TimeOut_Start(&sReadTimer, TMP117_OPERATION_TIMEOUT_MS);
        sTimerInitialized = true;
    }

	/* Snapshot before Process() advances the state machine, since Process()
	 * collapses a just-completed transfer's one-shot COMPLETE status back
	 * to IDLE/READY within the same call it is observed in. */
    Tmp117_WaitState_t wait_state = gDrv_TMP117_Interface.GetWaitState(handle);

    if (TMP117_WAIT_ERROR == wait_state)
    {
        /* Unrecovered fault: drop any pending read and reinitialize the driver. */
        sReadPending = false;
    	if (DRV_TMP117_API_OK != Drv_TMP117Platform_Init(&TmpHandle, &hi2c1, TMP117_I2C_ADDRESS_ADD0_VCC))
        {
            Error_Handler(); // Halt on re-initialization failure
        }
        TimeOut_Start(&sReadTimer, TMP117_OPERATION_TIMEOUT_MS); // Restart timer after error
    }
    else if (sReadPending)
    {
        if (TMP117_WAIT_COMPLETE == wait_state)
        {
            sLastTemperature = gDrv_TMP117_Interface.GetTemperatureC(handle);
            // NOTE: sLastTemperature now holds the latest reading.
            // You can add code here to process it (e.g., print to UART).
            (void)sLastTemperature; // Suppress unused variable warning if not used

            sReadPending = false;
        }
        // If still busy (wait_state == TMP117_WAIT_BUSY), do nothing and wait for completion.
    }
    else // Not pending, check if it's time to start a new read
    {
        // Use TimeOut_IsTimeoutRestart to check and automatically restart the timer
        if ((TMP117_WAIT_READY == wait_state) && (1U == TimeOut_IsTimeoutRestart(&sReadTimer)))
        {
            if (DRV_TMP117_API_OK == gDrv_TMP117_Interface.ReadTemperatureAsync(handle))
            {
                sReadPending = true;
            }
            else
            {
                // Failed to start read, will retry after timer expires again.
            }
        }
    }

    // Process() must be called to advance the driver's internal state machine
    gDrv_TMP117_Interface.Process(handle);
}
bool Drv_TMP117_TImerWaitForFinish(Tmp117_Handle_t *handle,TimeOutType TimeOutValue)
{

	static TimerTimeOut sDemoIdleTimer;
	static bool sReadPending = false;
	if(sReadPending)
	{
		sReadPending = false;
		TimeOut_Init(&sDemoIdleTimer);
		TimeOut_Start(&sDemoIdleTimer, TimeOutValue);
	}
	if( TRUE == TimeOut_IsTimeout(&sDemoIdleTimer) )
	{
		sReadPending = true;
		return TRUE;
	}
	if( FALSE == TimeOut_IsTimerRunning(&sDemoIdleTimer) )
	{
		sReadPending = true;
	}
	return FALSE;
}

/* USER CODE END 4 */

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1)
	{
	}
	/* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
	/* USER CODE BEGIN 6 */
	/* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
	/* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
