 /******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 * (c) EE2028 Teaching Team
 ******************************************************************************/
/* Includes ------------------------------------------------------------------*/
#include "stdio.h"
#include "string.h"
#include "main.h"

#include "allsensors.h"
#include "dronestate.h"
#include "userpushbutton.h"
#include "lasergun.h"
#include "ledblink.h"
#include "zombie.h"
#include "oled.h"



// peripheral handles
UART_HandleTypeDef huart1;
I2C_HandleTypeDef hi2c_oled;


// function declarations
static void UART1_Init(void); //function definition


/* OLED availability */
static uint8_t oledReady = 0U;



//extern void initialise_monitor_handles(void); // for semi-hosting support (printf)
typedef enum //typedef creates a type name you can use when declaring variables; enum defines a set of named integer constants
{
   STANDBY_MODE, //STANBY_MODE is 0 by default
   BATTLE_MODE //BATTLE_MODE is 1 by default
} SystemMode;

SystemMode current_mode = STANDBY_MODE; //current_mode is the variable storing the operating mode







/* GPIO EXTERNAL INTERRUPT DISPATCHER */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    /* Forward HTS221 data-ready interrupt */
    AllSensors_EXTI_Callback(GPIO_Pin);

    /* Forward USER button interrupt */
    UserButton_EXTI_Callback(GPIO_Pin);
}




int main(void)
{
	// for semi-hosting support (printf)
	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();
	UART1_Init();

    /* Initialise OLED I2C peripheral */
    OLED_I2C_Init();

	/* Initialise all six sensors */
	AllSensors_Init();

	// initialize drone state - last of ee2028
	DroneState_Init();

	// initialize lasergun firing
	LaserGun_Init();

	// initialize LED blink
	LEDBlink_Init();

	/* Initialise zombie detection (IR, sound, buzzer) system */
	Zombie_Init();

	/* USER button interrupt and detection */
	UserButton_Init();

	// initialize oled display
	if (OLED_CheckConnection() == HAL_OK)
	{
		if (OLED_Init() == HAL_OK && OLED_Clear() == HAL_OK)
		{
			oledReady = 1U;
			OLED_ShowStatus((uint8_t)current_mode,LaserGun_GetEnergy(),DroneState_IsAttacked(),LaserGun_IsShotFired());
		}
	}

	char startup_message[] = "System Initialised: STANDBY MODE\r\n";
	HAL_UART_Transmit(&huart1, (uint8_t*)startup_message, strlen(startup_message),0xFFFF);

	// main program loop
	while (1)
	{

		// 1. UPDATE BUTTON DETECTION
		UserButton_Update();

		// 2. HANDLE DOUBLE PRESS
		if (UserButton_TakeDoublePress())
		{
		/* STANDBY MODE -> BATTLE MODE */

		if (current_mode == STANDBY_MODE)
		{
			current_mode = BATTLE_MODE;

			char msg[] = "Entering BATTLE MODE\r\n";

			HAL_UART_Transmit(&huart1,(uint8_t *)msg,strlen(msg),0xFFFF);
		}

		else if (current_mode == BATTLE_MODE)
			{
			if (DroneState_IsAttacked())
			{
				//reset and clear the last of ee2028
				DroneState_Clear();
				char msg[] = "The Last of EE2028 CLEARED\r\n";
				HAL_UART_Transmit(&huart1, (uint8_t*)msg,strlen(msg), 0xFFFF);

				// Resume BATTLE MODE
				char battle_msg[] = "Returning to BATTLE MODE\r\n";
				HAL_UART_Transmit(&huart1, (uint8_t *)battle_msg,strlen(battle_msg),0xFFFF);
				}
			else //WITHOUT LAST OF EE2028
			{
			current_mode = STANDBY_MODE;
			char msg[] = "Returning to STANDBY MODE\r\n";
			HAL_UART_Transmit(&huart1, (uint8_t*)msg,strlen(msg), 0xFFFF);
			}
		}
	}
		// 3. HANDLE SINGLE PRESS
		if (UserButton_TakeSinglePress())
		{
			LaserGun_CHARGING((current_mode == BATTLE_MODE),DroneState_IsAttacked());
		}

		// 4. UPDATE SIX SENSORS AND TELEMETRY
		AllSensors_Update(current_mode == STANDBY_MODE); // ADDED argument: telemetry prints only in STANDBY MODE

		// 5. UPDATE DRONE ATTACK DETECTION
		DroneState_Update(AllSensors_GetAccelZ(),(current_mode == BATTLE_MODE));

		// 6. PROCESS RESCUE COUNTDOWN
		DroneState_Process();

		// 7. UPDATE ZOMBIE DETECTION
		Zombie_Update(current_mode == BATTLE_MODE);

		// 8. UPDATE LASER NOTIFICATION
		LaserGun_Update();

		// 9. UPDATE LED BLINKING
		LEDBlink_Update((uint8_t)current_mode,DroneState_IsAttacked());

        // 10. UPDATE OLED WHEN STATE CHANGES
        static uint8_t previous_mode_oled = 255U;
        static uint8_t previous_energy_oled = 255U;
        static uint8_t previous_last_oled = 255U;
        static uint8_t previous_shot_oled = 255U;

        uint8_t current_energy = LaserGun_GetEnergy();
        uint8_t current_last = DroneState_IsAttacked();
        uint8_t current_shot = LaserGun_IsShotFired();

        if (oledReady &&
		   ((uint8_t)current_mode != previous_mode_oled ||
			current_energy != previous_energy_oled ||
			current_last != previous_last_oled ||
			current_shot != previous_shot_oled))
	   {
		   if (OLED_ShowStatus(
				   (uint8_t)current_mode,
				   current_energy,
				   current_last,
				   current_shot
			   ) == HAL_OK)
		   {
			   previous_mode_oled = (uint8_t)current_mode;
			   previous_energy_oled = current_energy;
			   previous_last_oled = current_last;
			   previous_shot_oled = current_shot;
		   }
	   }
	}
}


static void UART1_Init(void) //function declaration: tell the compiler what the function actually does
{
	/* Pin configuration for UART. BSP_COM_Init() can do this automatically */
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    GPIO_InitStruct.Pin = GPIO_PIN_7|GPIO_PIN_6;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    /* Configuring UART1 */
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    if (HAL_UART_Init(&huart1) != HAL_OK)
    {
      while(1);
    }
}
