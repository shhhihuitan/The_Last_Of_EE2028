/*
 * user_button.c
 *
 * USER pushbutton handling
 * Single press and double press detection
 */


#include "userpushbutton.h"
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01.h"

// Button interrupt variables
static volatile uint32_t T1 = 0;
static volatile uint8_t waiting_second_press = 0;
static volatile uint8_t double_press_detected = 0;
static volatile uint8_t single_press_detected = 0;

/* Debouncing variables */
static uint32_t last_press_time = 0U;
static uint8_t has_previous_press = 0U;


void UserButton_Init(void)
{
    /* Reset button variables */
    T1 = 0U;
    waiting_second_press = 0U;
    double_press_detected = 0U;
    single_press_detected = 0U;
    last_press_time = 0U;
    has_previous_press = 0U;

    /* Initialise USER button using external interrupt */
    BSP_PB_Init(BUTTON_USER, BUTTON_MODE_EXTI);
}


void UserButton_Update(void)
{
	/* Detect single press after 500 ms */
	if (waiting_second_press == 1 &&(uint32_t)(HAL_GetTick() - T1) >= 500U)
	{
		waiting_second_press = 0;
		single_press_detected = 1;
	}
}


/* RETRIEVE SINGLE PRESS EVENT */
uint8_t UserButton_TakeSinglePress(void)
{
    if (single_press_detected == 1U)
    {
        single_press_detected = 0U;
        return 1U;
    }
    return 0U;
}

/* RETRIEVE DOUBLE PRESS EVENT */
uint8_t UserButton_TakeDoublePress(void)
{
    if (double_press_detected == 1U)
    {
        double_press_detected = 0U;
        return 1U;
    }
    return 0U;
}



// BUTTON EXTERNAL INTERRUPT CALLBACK
void UserButton_EXTI_Callback(uint16_t GPIO_Pin) //runs when a configured GPIO interrupt is handled
//declaring the GPIO_Pin identifies the GPIO pin that is associated with the interrupt
//unsigned 16-bit integer
{
    // Blue pushbutton interrupt
    // UserButton_EXTI_Callback(GPIO_Pin);
   if (GPIO_Pin == BUTTON_EXTI13_Pin) //checks whether interrupt of the USER push button is connected to PC13 (port C pin 13) - refer to discovery sheet
   {
	   uint32_t T2 = HAL_GetTick(); //HAL_GetTick() reads the SysTick-based time counter

       // Debounce: ignore events within 50 ms
       if (has_previous_press && 					//if previous button event is == 1 (True)
           (T2 - last_press_time) < 50U)
       	//DEBOUNCE CHECK
       {
           return; //exits the callback, ignoring the event because it might be a mechanical error??
       }

       //the following lines execute only if the event passes the debounce check
       last_press_time = T2;
       has_previous_press = 1; //at least one button press has been accepted

       // checks first or second press
       if (waiting_second_press == 0) //havent recorded a first press for the current pair
       {
           // First press
           T1 = T2; //resets the current time as the first-press timestamp
           waiting_second_press = 1; //first press recorded, now wait for another press
       }
       else //if waiting_second_press == 1; means recorded a first press already
       {
           // Second press
           if ((T2 - T1) < 500U)
           {
               double_press_detected = 1;
               waiting_second_press = 0; //reset back to check the next pair
           }
           else //if second press is more than 0.5s from first press
           {
               // Current press starts a new window
               T1 = T2;
               waiting_second_press = 1;
           }
       }
   }
}
//END OF USER PUSH BUTTON//
