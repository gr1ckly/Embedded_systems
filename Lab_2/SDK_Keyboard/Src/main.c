#include "main.h"
#include "i2c.h"
#include "usart.h"
#include "gpio.h"
#include "kb.h"
#include "oled.h"
#include "fonts.h"
#include <stdlib.h>
#include <stdio.h>

#define WAIT_FIRST 0
#define WAIT_SECOND 1
#define RESULT 2

#define EQ '='
#define OP_KEY 'O'
#define PLUS '+'
#define MINUS '-'
#define MUL '*'

void SystemClock_Config(void);

void init(void) {
	HAL_Init();
	SystemClock_Config();
	MX_GPIO_Init();
	MX_I2C1_Init();
	MX_USART6_UART_Init();
	oled_Init();
}

static const uint8_t ROW_ORDER[4] = {ROW4, ROW3, ROW2, ROW1};
static const char KEY_MAP[4][3] = {
		{OP_KEY,'0',EQ},
		{'7','8','9'},
		{'4','5','6'},
		{'1','2','3'},
};

char get_key(void) {
	static uint8_t latched = 0;
	uint8_t raw = 0;
	uint8_t row_idx = 0xFF;

	for (uint8_t i = 0; i < 4; i++) {
		raw = Check_Row(ROW_ORDER[i]);
		if (raw != 0) {
			row_idx = i;
			break;
		}
	}

	if (raw == 0) {
		latched = 0;
		return 0;
	}

	if (latched) {
		return 0;
	}

	HAL_Delay(15);
	if (Check_Row(ROW_ORDER[row_idx]) != raw) {
		return 0;
	}

	latched = 1;
	char curr_ch = 0;
	if (raw == 0x04) {
		curr_ch = KEY_MAP[row_idx][0];
	} else if (raw == 0x02) {
		curr_ch = KEY_MAP[row_idx][1];
	} else if (raw == 0x01) {
		curr_ch = KEY_MAP[row_idx][2];
	}
	return curr_ch;
}

void show_char(uint8_t x, uint8_t y, char ch) {
	oled_SetCursor(x, y);
	oled_WriteChar(ch, Font_7x10, White);
	oled_UpdateScreen();
}

void clear_screen(void) {
	oled_Fill(Black);
	oled_UpdateScreen();
}

void show_expression(int first, char curr_operand, int second) {
	char buf[32];

	if (first == -1) {
		return;
	}

	if (curr_operand == '\0') {
		snprintf(buf, sizeof(buf), "%d", first);
	} else if (second == -1) {
		snprintf(buf, sizeof(buf), "%d %c", first, curr_operand);
	} else {
		snprintf(buf, sizeof(buf), "%d %c %d", first, curr_operand, second);
	}

	clear_screen();
	oled_SetCursor(0, 0);
	oled_WriteString(buf, Font_7x10, White);
	oled_UpdateScreen();
}

static char cycle_operand(char op) {
	if (op == PLUS) return MINUS;
	if (op == MINUS) return MUL;
	return PLUS;
}

static int append_digit(int value, char digit) {
	if (digit < '0' || digit > '9') {
		return value;
	}
	if (value < 0) {
		value = 0;
	}
	return value * 10 + (digit - '0');
}

void show_result(int result) {
	char buf[16];
	snprintf(buf, sizeof(buf), "= %d", result);
	oled_SetCursor(0, 12);
	oled_WriteString(buf, Font_7x10, White);
	oled_UpdateScreen();
}

int main(void)
{
  int first = -1;
  int second = -1;
  int curr_state = WAIT_FIRST;
  char curr_operand = '\0';
  int curr_result = -1;
  init();
  while (1)
  {
    char key = get_key();
    if (!key) {
    	continue;
    }

    if (key >= '0' && key <= '9') {
    	if (curr_state == WAIT_FIRST || curr_state == RESULT) {
    		if (curr_state == RESULT) {
    			first = -1;
    			second = -1;
    			curr_operand = '\0';
    			curr_state = WAIT_FIRST;
    		}
    		first = append_digit(first, key);
    	} else if (curr_state == WAIT_SECOND) {
    		second = append_digit(second, key);
    	}
    	show_expression(first, curr_operand, second);
    } else if (key == OP_KEY) {
    	if (first != -1) {
    		curr_operand = cycle_operand(curr_operand);
    		curr_state = WAIT_SECOND;
    		show_expression(first, curr_operand, second);
    	}
    } else if (key == EQ) {
    	if (first != -1 && curr_operand != '\0' && second != -1) {
    		if (curr_operand == PLUS) {
    			curr_result = first + second;
    		} else if (curr_operand == MINUS) {
    			curr_result = first - second;
    		} else if (curr_operand == MUL) {
    			curr_result = first * second;
    		} else {
    			continue;
    		}
    		show_expression(first, curr_operand, second);
    		show_result(curr_result);
    		first = curr_result;
    		second = -1;
    		curr_operand = '\0';
    		curr_state = RESULT;
    	}
    }
  }
  return 0;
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
  /** Initializes the CPU, AHB and APB busses clocks 
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
  /** Initializes the CPU, AHB and APB busses clocks 
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{ 
}
#endif /* USE_FULL_ASSERT */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
