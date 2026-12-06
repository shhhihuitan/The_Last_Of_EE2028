/*
 * lasergun.c
 *
 * EE2028 Laser Gun Energy Management
 *
 * Handles:
 * 1. Laser energy charging
 * 2. Energy consumption
 * 3. Laser firing
 * 4. Shot notification timing
 */

#include "lasergun.h"

#include <stdio.h>
#include <string.h>

/* Existing UART handle from main.c */
extern UART_HandleTypeDef huart1;



// laser energy calculation
static uint8_t energy = 0;
static uint8_t shot_fired = 0;
static uint32_t lastShotTick = 0;


// initialize laser gun
void LaserGun_Init(void)
{
    energy = 0U;
    shot_fired = 0U;
    lastShotTick = 0U;
}


void LaserGun_CHARGING(uint8_t battleMode,uint8_t droneAttacked)
{
	/* Only allow laser operation during BATTLE_MODE
	 * when the drone is not under attack */

	 if (battleMode && !droneAttacked)
	 {
		energy += 3;
	    if (energy > 10)
	    {
	        energy = 10;
	    }

	    char message[100];
	    snprintf(message,sizeof(message),
	        "LASERGUN CHARGING...\r\n"
	        "Current Energy: %u/10\r\n",
	        (unsigned int)energy);

        HAL_UART_Transmit(&huart1, (uint8_t*)message, strlen(message), 0xFFFF);

	    /* Check whether enough energy is available */
	    if (energy >= 5)
	    {
	        energy -= 5;
	        shot_fired = 1;
	        lastShotTick = HAL_GetTick();

			snprintf(message,sizeof(message),"LASERGUN FIRED!\r\n"
				"Remaining Energy: %u/10\r\n", (unsigned int)energy);
		}
		else
		{
			snprintf(message,sizeof(message),"Insufficient energy to fire!\r\n");
		}

		HAL_UART_Transmit(&huart1, (uint8_t*)message, strlen(message), 0xFFFF);
	}
}


/* UPDATE LASER NOTIFICATION (non-blocking) */
void LaserGun_Update(void)
{
    if (shot_fired == 1U &&(uint32_t)(HAL_GetTick() - lastShotTick) >= 1000U)
    {
        shot_fired = 0U;
    }
}



// Getter functions
uint8_t LaserGun_GetEnergy(void)
{
    return energy;
}

uint8_t LaserGun_IsShotFired(void)
{
    return shot_fired;
}



