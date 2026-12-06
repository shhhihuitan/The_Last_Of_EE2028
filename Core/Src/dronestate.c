/*
 * dronestate.c
 *
 * EE2028 - The Last of EE2028
 *
 * Handles:
 * 1. Drone upside-down detection
 * 2. 10-second rescue countdown
 * 3. Periodic attack messages
 * 4. Drone death
 * 5. Successful rescue
 */

#include "dronestate.h"
#include "zombie.h"
#include "oled.h"

#include <stdio.h>
#include <string.h>

/* Existing UART handle from main.c */
extern UART_HandleTypeDef huart1;


// DRONE STATE VARIABLES
static uint32_t attackStartTick = 0U;
static uint32_t lastAttackMessageTick = 0U;
static uint8_t drone_dead = 0U;
static uint8_t last_of_ee2028 = 0U; //sets the binary mode for whether "The Last of EE2028" is active or not

/* The Last of EE2028 timing */
static void processAttackState(void); // initialize 10s countdown function

// initialize drone state
void DroneState_Init(void)
{
	attackStartTick = 0U;
	lastAttackMessageTick = 0U;
	drone_dead = 0U;
	last_of_ee2028 = 0U;
}


static void processAttackState(void)
{
    if (last_of_ee2028 == 1 && drone_dead == 0)
    {
        uint32_t currentAttackTick = HAL_GetTick();

        /* Check if 10 seconds have elapsed */
        if ((uint32_t)(currentAttackTick - attackStartTick) >= 10000U)
        {
            drone_dead = 1;

            char msg[] = "Drone died! Communication terminated. Goodbye EE2028...\r\n";
            HAL_UART_Transmit(&huart1,(uint8_t *)msg,strlen(msg), 1000U);

            /* Turn LED OFF */
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);

            // turn oled display off
            OLED_Off();

            /* Stop further program execution */
            while (1)
            {
                __WFI(); // wait for interrupt -> puts ARM processor state into low-power waiting state until interrupt occurs
            }
        }

        /* Send attack message every 1s */
        if ((uint32_t)(currentAttackTick - lastAttackMessageTick) >= 1000U)
        {
            lastAttackMessageTick = currentAttackTick; // resets timing to count every 1s
            char msg[] = "Drone was attacked!\r\n";
            HAL_UART_Transmit(&huart1,(uint8_t *)msg,strlen(msg),1000U);
        }
    }
}



void DroneState_Update(float accelZ, uint8_t battleMode)
{
	// Check if MCU is upside down
	// Only detect attacks during BATTLE_MODE
	if (battleMode && accelZ < -4.9f && last_of_ee2028 == 0U)
	{
	    /* Activate The Last of EE2028 */
	    last_of_ee2028 = 1U;

		// Start the 10-second rescue countdown
		attackStartTick = HAL_GetTick();

		// Record time for attack messages
		lastAttackMessageTick = attackStartTick; // starts timer for printing drone was attacked

		// buzzer countdown start
	    Zombie_StartRescueCountdown();

	    // Drone attacked message
		char msg[] = "Drone was attacked\r\n";
		HAL_UART_Transmit(&huart1, (uint8_t *)msg, strlen(msg), 1000U);
	}
}




/* PUBLIC DRONE STATE PROCESS FUNCTION */
void DroneState_Process(void)
{
    processAttackState();
}


/* CLEAR ATTACK STATE AFTER RESCUE */
void DroneState_Clear(void)
{
    if (drone_dead == 0U)
    {
        last_of_ee2028 = 0U;
        attackStartTick = 0U;
        lastAttackMessageTick = 0U;

        /* Stop rescue buzzer countdown */
        Zombie_StopRescueCountdown();
    }
}


/* DRONE STATE GETTER FUNCTIONS */
uint8_t DroneState_IsAttacked(void)
{
    return last_of_ee2028;
}

uint8_t DroneState_IsDead(void)
{
    return drone_dead;
}
