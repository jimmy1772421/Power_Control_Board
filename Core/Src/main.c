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
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "i2c.h"
#include "usb_device.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "measurements.h"
#include "control.h"
#include "telemetry.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static Measurements measurements;
static Control control;
static volatile bool initialized;
static volatile bool display_ok;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void Power_Kill(void)
{
  initialized = false;
  if (RCC->AHB2ENR & RCC_AHB2ENR_GPIOBEN) GPIOB->BRR = POWER_ENABLE_Pin;
}

static void Power_Init(void)
{
  GPIOB->BRR = POWER_ENABLE_Pin; // PB13 low lets Q2 clamp EN
  GPIO_InitTypeDef inputs = {
    .Pin = ENC_A_Pin | ENC_B_Pin | ENC_BUTTON_Pin,
    .Mode = GPIO_MODE_INPUT, .Pull = GPIO_PULLUP
  };
  HAL_GPIO_Init(GPIOB, &inputs);

  // CubeMX configures PA5 analog. Use the repo's CMSIS definitions
  // directly because this project does not include the HAL DAC driver.
  RCC->AHB2ENR |= RCC_AHB2ENR_DAC1EN;
  (void)RCC->AHB2ENR;
  DAC1->CR = 0;
  DAC1->MCR = DAC_MCR_HFSEL_0; // 144 MHz AHB, buffered external DAC1_OUT2
  Control_Init(&control, GPIOB->IDR & 3U);
  DAC1->DHR12R2 = Control_DacCode(&control);
  DAC1->CR = DAC_CR_EN2;
  initialized = true;
}

void Power_Tick(void)
{
  if (!initialized) return;
  uint32_t pins = GPIOB->IDR;
  Control_Tick(&control, pins & 3U, (pins & ENC_BUTTON_Pin) == 0);
  if (!display_ok && control.state == RUNNING) control.state = DISPLAY_FAULT;
  if (control.state != RUNNING) GPIOB->BRR = POWER_ENABLE_Pin;
  DAC1->DHR12R2 = Control_DacCode(&control);
  if (control.state == RUNNING) GPIOB->BSRR = POWER_ENABLE_Pin;
}

static const char *Output_Label(OutputState state)
{
  switch (state) {
    case OFF: return "OFF";
    case RUNNING: return "ON";
    case SUPPLY_FAULT: return "VIN ERR";
    case SENSE_FAULT: return "ADC ERR";
    case TRACK_FAULT: return "OUT ERR";
    case DISCHARGE_FAULT: return "DRAIN ERR";
    default: return "OLED ERR";
  }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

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
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_USB_Device_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(30);  // Allow the OLED to power up

  OLED_Init();
  OLED_NewFrame();

  if (!Measurements_Init()) {
    Error_Handler();
  }

  OLED_PrintASCIIString(
      0, 0,
      "Power Controller",
      &afont8x6,
      OLED_COLOR_NORMAL
  );

  OLED_PrintASCIIString(
      0, 16,
      "Starting...",
      &afont8x6,
      OLED_COLOR_NORMAL
  );

  OLED_ShowFrame();
  Power_Init();
  uint32_t last_display_ms = HAL_GetTick() - 200U;
  uint32_t last_sample_ms = HAL_GetTick() - 10U;
  uint32_t last_telemetry_ms = HAL_GetTick();
  uint32_t sample_ms = 0;
  uint8_t page = 8;
  bool valid = false;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t now = HAL_GetTick();

    if ((uint32_t)(now - last_sample_ms) >= 10U) {
      last_sample_ms = now;
      valid = Measurements_Read(&measurements);
      if (valid) sample_ms = HAL_GetTick();
      // SysTick owns the output. Keep the ADC conversion outside the lock.
      __disable_irq();
      Control_Sample(&control, valid ? &measurements : NULL);
      if (control.state != RUNNING) GPIOB->BRR = POWER_ENABLE_Pin;
      __enable_irq();
    }
    if ((uint32_t)(now - last_telemetry_ms) >= 100U) {
      last_telemetry_ms = now;
      uint32_t saved_mask = __get_PRIMASK();
      __disable_irq();
      Control snapshot = control;
      __set_PRIMASK(saved_mask);
      (void)Telemetry_Send(HAL_GetTick(), sample_ms, valid ? &measurements : NULL,
                           &snapshot);
    }
    if (page == 8 && (uint32_t)(now - last_display_ms) >= 200U) {
      last_display_ms = now;
      __disable_irq();
      int target = control.target_v;
      OutputState state = control.state;
      bool discharging = control.discharging;
      __enable_irq();

      char line[32];

      OLED_NewFrame();

      snprintf(line, sizeof(line), "SET %2dV  %s", target, state == RUNNING && discharging ? "FALL" : Output_Label(state));
      OLED_PrintASCIIString(
          0, 0, line,
          &afont8x6, OLED_COLOR_NORMAL
      );

      if (valid) {
        snprintf(line, sizeof(line), "Vin : %lu.%03lu V",
                 (unsigned long)(measurements.vin_mv / 1000U),
                 (unsigned long)(measurements.vin_mv % 1000U));

        OLED_PrintASCIIString(
            0, 16, line, &afont8x6, OLED_COLOR_NORMAL
        );

        snprintf(line, sizeof(line), "Vout: %lu.%03lu V",
                 (unsigned long)(measurements.vout_mv / 1000U),
                 (unsigned long)(measurements.vout_mv % 1000U));

        OLED_PrintASCIIString(
            0, 32, line, &afont8x6, OLED_COLOR_NORMAL
        );

        snprintf(line, sizeof(line), "Iout: %lu.%03lu A",
                 (unsigned long)(measurements.current_ma / 1000U),
                 (unsigned long)(measurements.current_ma % 1000U));

        OLED_PrintASCIIString(
            0, 48, line, &afont8x6, OLED_COLOR_NORMAL
        );
      } else {
        OLED_PrintASCIIString(
            0, 24, "ADC read error",
            &afont8x6, OLED_COLOR_NORMAL
        );
      }

      page = 0;
    }
    if (page < 8) {
      if (!OLED_ShowPage(page)) {
        display_ok = false;
        page = 8;
      } else if (++page == 8) {
        display_ok = true;
      }
    }
  }
  /* USER CODE END 3 */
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
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV3;
  RCC_OscInitStruct.PLL.PLLN = 36;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV6;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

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
  Power_Kill();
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

