/*
 * ledblink.c
 *
 * EE2028 Drone LED Blinking Control
 *
 * STANDBY MODE:
 * LED always ON
 *
 * BATTLE MODE:
 * Normal          -> 1 Hz blinking
 * Drone attacked  -> 2 Hz blinking
 */

#include "ledblink.h"


/* LED VARIABLES */
static uint32_t previousTick = 0U;
static uint8_t previousMode = 0U;



// INITIALISE LED GPIO
void LEDBlink_Init(void)
{
	// Enable GPIOB clock
	__HAL_RCC_GPIOB_CLK_ENABLE();
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	GPIO_InitStruct.Pin = GPIO_PIN_14;
	GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

	/* Initially turn LED ON */
	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_14,GPIO_PIN_SET);

    previousTick = HAL_GetTick();
    previousMode = 0U;
}


// define standby & battle mode in ledblink.c so dont need to refer back to main.c
typedef enum
{
    STANDBY_MODE,  // 0
    BATTLE_MODE    // 1
} SystemMode;





void LEDBlink_Update(uint8_t current_mode, uint8_t droneAttacked)
{
	uint32_t currentTick = HAL_GetTick();

	if (current_mode == 0U) // STANDBY_MODE
	{
		//LED is always ON is STANBY_MODE
		HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
		//WritePin sets the pin to a specified output level instead of toggling it, GPIO_PIN_SET sets the output HIGH
	}
	else if (current_mode == 1U) // BATTLE_MODE
	{
		//LED OFFs in BATTLE_MODE
		if (previousMode != 1U) // BATTLE_MODE
		{
			previousTick = currentTick;
			HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
		}

		uint32_t blink_interval;// stores how many milliseconds must pass before the LED will change its state

		if (droneAttacked)
		{
			blink_interval = 250U; //blinking at 2Hz
		}
		else
		{
			blink_interval = 500U; //blinking at 1Hz
		}

		//Toggle LED every 500ms for ON and 500ms for OFF = 1Hz blinking
		if ((uint32_t)(currentTick - previousTick) >= blink_interval)
		{
			previousTick = currentTick;
			HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_14);
		}
	}
	// update previous mode
	previousMode = current_mode;
}



