// define
#include <stdio.h> 		// for snprintf
#include <string.h> 	// for strlen()
#include "zombie.h"

#include "stm32l4xx_hal_adc.h"		// ADC functions, structures, constants
#include "stm32l4xx_hal_adc_ex.h"	// extended ADC functions - calibration
#include "stm32l4xx_hal_tim.h"		// timer & PWM functions


/* Peripheral handles - stores configuration & operating state of peripheral */
static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim3;
extern UART_HandleTypeDef huart1; 	// huart1 initialised in main.c



/* Zombie system variables -- Internal state */
static ZombieThreat zombieThreat = ZOMBIE_SAFE;
static uint8_t irDetected = 0;
static uint8_t zombieRoaring = 0;
static uint16_t soundPeakToPeak = 0;
static uint16_t currentBuzzerFrequency = 0;		// current buzzer pitch (unsigned)
static uint32_t lastZombieSampleTick = 0;		// last sensor sample time
static uint32_t threatStartTick = 0;			// when threat state changes
// static ==> variables retain their values between function calls
// but are only accessible within zombie.c



/* Sound thresholds - NEED ADJUST after callibration */
#define SOUND_ROAR_ON_THRESHOLD    500U		// loud sound >= 400 peaktopeak reading
#define SOUND_ROAR_OFF_THRESHOLD   400U		// cancels unfinished roar when <= 250

#define SOUND_SAMPLE_COUNT         32U		// system collects 32 ADC samples for diff b/w highest & lowest readings
// 32 for a compromise between measurement consistency and processing time.

// Function Prototypes
static void IR_Init(void);
static uint8_t IR_Read(void);

static void SoundADC_Init(void);
static uint16_t Sound_ReadPeakToPeak(void);
static void Sound_UpdateDetection(void);

static void BuzzerPWM_Init(void);
static void Buzzer_SetTone(uint16_t frequency);
static void Buzzer_Stop(void);
static void Buzzer_Update(void);

static void Zombie_PrintStatus(void);
static void Zombie_Error_Handler(void);


/* Drone rescue countdown variables */
static uint8_t rescueCountdownActive = 0U;
static uint32_t rescueCountdownStartTick = 0U;



// PUBLIC INITIALISATION FUNCTION
void Zombie_Init(void)
{
	// configures all 3: GPIO, ADC1 & Sound sensor, TIM3 & starts PWM
    IR_Init();
    SoundADC_Init();
    BuzzerPWM_Init();

    // initial threat state
    zombieThreat = ZOMBIE_SAFE;
    irDetected = 0;
    zombieRoaring = 0;
    soundPeakToPeak = 0;

    lastZombieSampleTick = HAL_GetTick();
    threatStartTick = HAL_GetTick();

    Buzzer_Stop();
}


/* IR SENSOR
   Grove A0 -> PC5
   Active LOW when object detected -> GPIO pin */
static void IR_Init(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();		// enables clock to configure and operate GPIO peripheral (not necessarily cus asynchronous!)

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = ARD_A0_Pin;			// physical pin A0 = PC5
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;		// receiver mode
    GPIO_InitStruct.Pull = GPIO_PULLUP;			// weakly pulls input HIGH when nothing actively pulls LOW (prevent floating input)

    HAL_GPIO_Init(ARD_A0_GPIO_Port, &GPIO_InitStruct);		// Applies settings to actual hardware pin A0
}


static uint8_t IR_Read(void)
{
	// if digital volt output of GPIO pin is LOW return 1 (object detected); else return 0
    return (HAL_GPIO_ReadPin(ARD_A0_GPIO_Port, ARD_A0_Pin) == GPIO_PIN_RESET);
}

/* SOUND SENSOR ADC
   Grove A1 -> PC4 -> ADC1_IN13
   cus: sound sensor produces analogue voltage that changes w sound intensity
   -> convert to digital number for STM32 */
static void SoundADC_Init(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();		// enables port C for PC4 - physical pin
    __HAL_RCC_ADC_CLK_ENABLE();			// enables ADC peripheral clock - allows hardware to perform ADC conversions

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = ARD_A1_Pin;		// physical pin A1 = PC4
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG_ADC_CONTROL;	// configures pin for analog input to ADC - want measurement of voltage rather than HIGH/LOW signal
    GPIO_InitStruct.Pull = GPIO_NOPULL;			// no pull-up / pull-down resistors for actual voltage value, not internally biased voltage

    HAL_GPIO_Init(ARD_A1_GPIO_Port, &GPIO_InitStruct);		// applies configuration

    /* ADC1 initialisation */
    hadc1.Instance = ADC1;		// selects ADC peripheral 1 for sound input
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4; 		// divide peripheral clock by 4 // why??
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;			// 12 bits conversion results (0-4095)
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;			// align right for easier retrieval of numerical result
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;			// disable scanning multiple channels -> only 1 sound sensor used
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;		// signals end of conversion for individual sample retrieval
    hadc1.Init.LowPowerAutoWait = DISABLE;				// Disables automatic waiting for data to be read
    hadc1.Init.ContinuousConvMode = ENABLE;				// repeatedly converts after starting -> repeated sampling of same channel
    hadc1.Init.NbrOfConversion = 1;						// only use channel 13
    hadc1.Init.DiscontinuousConvMode = DISABLE;			// disables continuous sequence operation -> only 1 channel
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;	// uses software to start conversions e.g. HAL_ADC_Start()
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;	// no external trigger edge
    hadc1.Init.DMAContinuousRequests = DISABLE;			// use polling instead of DMA (Direct Memory Access - allows peripheral data to be trsf into mem w/o CPU to retrieve each sample indiv) -> polling is sufficient for collecting 32 samples from 1 channel
    hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;		// Prevents automatic overwriting of the previous data register value
    hadc1.Init.OversamplingMode = DISABLE;				// disable hardware sampling -> own software sampling

    if (HAL_ADC_Init(&hadc1) != HAL_OK)			// apply config to hardware; if initialisation fail, call error handler
    {
    	Zombie_Error_Handler();
    }

    /* Configure ADC1 channel 13 */
    ADC_ChannelConfTypeDef sConfig = {0};		// structure to configure ADC channel
    sConfig.Channel = ADC_CHANNEL_13;			// select ADC1 input channel 13 = physical pin PC4
    sConfig.Rank = ADC_REGULAR_RANK_1; 			// rank first in conversion sequence
    sConfig.SamplingTime = ADC_SAMPLETIME_47CYCLES_5; 	// 47.5 ADC clock cycles for sampling -> compromise between acquisition time and conversion speed (t_sampling = 47.5 /20 000 000 = 2.375 mili secs)
    // -> time to sample & hold the incoming voltage before converting -> longer sampling time helps for relatively high output impedance
    sConfig.SingleDiff = ADC_SINGLE_ENDED;		// measure volt relative to ADC ground
    sConfig.OffsetNumber = ADC_OFFSET_NONE;		// no programmable ADC offset
    sConfig.Offset = 0;							// offset value = 0

    if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)		// Applies the channel-specific configuration
    {
    	Zombie_Error_Handler();
    }


    /* ADCEx function -> calibration to reduce internal measurement errors */
    if (HAL_ADCEx_Calibration_Start(&hadc1,ADC_SINGLE_ENDED) != HAL_OK)
    {
    	Zombie_Error_Handler();
    }
}


/* READ SOUND INTENSITY
   Calculate peak-to-peak ADC variation */
static uint16_t Sound_ReadPeakToPeak(void)
{
    uint16_t minValue = 4095U;		// 0 to (2^12-1=4095) => 16 bit is sufficient cus sound sensor uses 12-bit ADC
    uint16_t maxValue = 0U;
    if (HAL_ADC_Start(&hadc1) != HAL_OK) 	// start ADC1 conversion; else return 0
    {
        return 0U;
    }

    for (uint16_t i = 0U; i < SOUND_SAMPLE_COUNT; i++)		// loop for 32 ADC samples
    {
        if (HAL_ADC_PollForConversion(&hadc1, 2U) != HAL_OK)	// function returns when conversion completes or 2ms timeout reached
        {
            HAL_ADC_Stop(&hadc1);		// if polling fails, stop ADC & return error-like 0 reading
            return 0U;
        }

        uint16_t sample = (uint16_t)HAL_ADC_GetValue(&hadc1);		// gets latest 12-bit ADC conversion
        if (sample < minValue)
        {
            minValue = sample;
        }

        if (sample > maxValue)
        {
            maxValue = sample;
        }
    }

    HAL_ADC_Stop(&hadc1);		// stop ADC conversion after 32 samples obtained

    return (uint16_t)(maxValue - minValue);		// peak to peak measures the amount of variation during the sampling window -> more useful for loud sounds
}


/* SOUND ROAR DETECTION
   requires roar for at least 1.5 seconds */
static void Sound_UpdateDetection(void)
{
	static uint32_t loudStartTick = 0U;		// when 1st loud sound detected
	static uint8_t loudTiming = 0U;			// time potential roar or not (temp)
    static uint8_t quietCount = 0U;			// counts consecutive quiet measurements

    uint32_t currentSoundTick = HAL_GetTick();

    if (soundPeakToPeak >= SOUND_ROAR_ON_THRESHOLD)
    {
        quietCount = 0U;

        /* Start timing when loud sound first occurs */
        if (loudTiming == 0U && zombieRoaring == 0U)		// if system is not yet timing & roar not already confirmed
        {
        	loudStartTick = currentSoundTick;		// record start time & activate timing flag
        	loudTiming = 1U;
        }

        /* Check whether loud sound has lasted 1.5 seconds */
        if (loudTiming == 1U &&
            (uint32_t)(currentSoundTick - loudStartTick) >= 1500U)
        {
            zombieRoaring = 1U;		// roar confirmed & resets loud timer
            loudTiming = 0U;
        }
    }

    /* Sound has dropped below the OFF threshold */
    else if (soundPeakToPeak <= SOUND_ROAR_OFF_THRESHOLD)
    {
        /* Cancel unfinished roar detection */
        loudTiming = 0U;

        /* Count consecutive quiet readings */
        if (quietCount < 4U)
        {
            quietCount++;
        }

        /* Clear roar after 4 quiet readings */
        if (quietCount >= 4U) 		// sensor sampled every 50ms -> threshold of 0.2s of quiet(<250U) to clear a confirmed roar
        {
            zombieRoaring = 0U;
        }
    }
}


/* BUZZER PWM INITIALISATION
 * -> digital signal that repeatedly switches between HIGH and LOW
 * Grove connector D3 -> PB0 -> TIM3_CH3 */
static void BuzzerPWM_Init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();		// enables GPIOB for PB0
    __HAL_RCC_TIM3_CLK_ENABLE();		// Enables TIM3 clock for timer counter & PWM generation to operate (generates timed output waveforms)

    /* Configure PB0 as TIM3_CH3 */
    GPIO_InitTypeDef GPIO_InitStruct = {0};		// GPIO config structure
    GPIO_InitStruct.Pin = ARD_D3_Pin;			// D3 pin
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;		// config pin for AF push-pull output
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM3;	// connect PB0 to TIM3 AF -> timer can control pin's output automatically (AF cus of PWM required by buzzer)
    GPIO_InitStruct.Pull = GPIO_NOPULL;			// disable internal pull resistor
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;	// LOW GPIO output setting

    HAL_GPIO_Init(ARD_D3_GPIO_Port, &GPIO_InitStruct);	// applies pin config

    /* Get TIM3 timer clock */
    RCC_ClkInitTypeDef clockConfig;
    uint32_t flashLatency;
    HAL_RCC_GetClockConfig(&clockConfig, &flashLatency);	// gets system clock config according to APB1 prescaler
    uint32_t timerClock = HAL_RCC_GetPCLK1Freq();			// retrieves APB1 peripheral clock freq
    if (clockConfig.APB1CLKDivider != RCC_HCLK_DIV1)		// if APB1 prescaler != 1, timer clock is x2 the APB1 clock on STM32 ; else timer clock = APB1 clock -> find the scaler for clock to get a 1MHz counter rate
    {
        timerClock *= 2U;
    }

    /* Set timer counter frequency to 1 MHz -> make it operate at a slower freq */
    uint32_t prescalerDiv = timerClock / 1000000U;
    if (prescalerDiv == 0U)			// call error handler if invalid -> if timerclock less than 1MHz, integer div = 0
    {
    	Zombie_Error_Handler();
    }
    uint32_t prescaler = prescalerDiv - 1U;		// f_counter = f_timer / (PSC, Pre-Scaler Register +1) ==> PSC = f_counter / f_timer - 1

    /* Configure TIM3 */
    htim3.Instance = TIM3;				// select timer 3
    htim3.Init.Prescaler = prescaler;	// divide timer clock to 1MHz
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;	// timer counts upwards from 0
    htim3.Init.Period = 999U;			// timer counts from 0 - 999 ==> ARR (Auto-Reload Register) + 1 = f_PWM
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;	// division setting = 1 // what is this for??
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;	// disable auto-reload feature

    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)		// configures TIM3 for PWM, if fail call error handler
    {
    	Zombie_Error_Handler();
    }

    /* Configure PWM channel 3 */
    TIM_OC_InitTypeDef sConfigOC = {0};
    sConfigOC.OCMode = TIM_OCMODE_PWM1;			// selects PWM mode 1
    sConfigOC.Pulse = 0U;						// initial compare value = 0 (buzzer silent)
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;	// active-HIGH PWM polarity
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;	// disable timer's fast-mode feature

    if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)		// configure channel 3 to PWM settings
    {
    	Zombie_Error_Handler();
    }

    /* Start PWM output */
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3) != HAL_OK)			// starts PWM output
    {
    	Zombie_Error_Handler();
    }
    Buzzer_Stop();		// ensures buzzer is off
}


/*  SET BUZZER FREQUENCY */ //review code
static void Buzzer_SetTone(uint16_t frequency)
{
    if (frequency == 0U)		// 0 freq = silent
    {
        Buzzer_Stop();
        return;
    }

    if (frequency == currentBuzzerFrequency)		// if requested freq is alr active, no need to reconfigure timer
    {
        return;										// else, it will repeatedly calc period -> update ARR -> update compare register -> reset timer counter -> generate update event
    }

    uint32_t periodTicks = 1000000U / frequency;	// e.g. for 2500 Hz, period ticks = 1,000,000 / 2500 Hz = 400U

    if (periodTicks < 2U)		// ignore too short periods
    {
        return;
    }

    __HAL_TIM_SET_AUTORELOAD(&htim3, periodTicks - 1U);		// when timer counter resets -> cus starts at 0, need to -1 for ARR

    /* 50 percent duty cycle */
    __HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_3, periodTicks / 2U);

    __HAL_TIM_SET_COUNTER(&htim3, 0U);		// reset timer counter so freq starts from beginning of a period
    HAL_TIM_GenerateEvent(&htim3, TIM_EVENTSOURCE_UPDATE);		// generates new update event for new timing configuration
    currentBuzzerFrequency = frequency;		// updates to current freq
}


/* STOP BUZZER */
static void Buzzer_Stop(void)
{
    __HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_3,0U);		// compare value = 0 ==> PWM output has 0 active Duty cycle -> buzzer is silent
    currentBuzzerFrequency = 0U;						// freq variable reset to 0 -> buzzer_settone() will then configure new freq
}


/* BUZZER THREAT PATTERNS
 * non-blocking code: checks the current timing phase and decides
 * whether the buzzer should sound or remain silent */
static void Buzzer_Update(void)
{
    uint32_t currentBuzzerTick = HAL_GetTick();
    uint32_t elapsed = (uint32_t)(currentBuzzerTick - threatStartTick);

    /* HIGHEST PRIORITY: DRONE RESCUE COUNTDOWN */
    if (rescueCountdownActive)
    {
        uint32_t rescueElapsed = (uint32_t)(currentBuzzerTick - rescueCountdownStartTick);

        /* Stop countdown beeping after 10 seconds */
        if (rescueElapsed >= 10000U)
        {
            Buzzer_Stop();
            return;
        }

        /* Generate One beep every second for countdown */
        uint32_t phase = rescueElapsed % 1000U;

        /* Increase pitch for the final 3 seconds
         * first 7 secs = 2300Hz; last 3 secs = 2800 Hz */
        uint16_t frequency = (rescueElapsed >= 7000U) ? 2800U : 2300U;

        // when to sound -- the first 120ms of each 1s cycle ==> effect: 1 short beep every second
        if (phase < 120U)
        {
            Buzzer_SetTone(frequency);
        }
        else
        {
            Buzzer_Stop();
        }
        return;
    }

    // if last of ee2028 not active, check for threat levels
    switch (zombieThreat)
    {
        /* LEVEL 0: SAFE */
        case ZOMBIE_SAFE:
            Buzzer_Stop();
            break;

        /* LEVEL 1: ONE SHORT BEEP EVERY 2 SECONDS */
        case ZOMBIE_APPROACHING:
        {
            uint32_t phase = elapsed % 2000U;
            if (phase < 100U)		// buzzer beeps for 0.1s @ 2300Hz -> 1 short beep every 2s
            {
                Buzzer_SetTone(2300U);
            }
            else
            {
                Buzzer_Stop();
            }
            break;
        }

        /* LEVEL 2: TWO BEEPS EVERY 1.5 SECONDS */
        case ZOMBIE_ROARING:
        {
            uint32_t phase = elapsed % 1500U;
            if (phase < 100U ||
                (phase >= 200U && phase < 300U))	// 2 beeps from 0-0.1s and 0.2-0.3s @ 2300Hz
            {
                Buzzer_SetTone(2300U);
            }
            else
            {
                Buzzer_Stop();
            }
            break;
        }


        /* LEVEL 3: ALTERNATING HIGH AND LOW TONES */
        case ZOMBIE_CRITICAL:
        {
            uint32_t phase = (elapsed / 120U) % 2U; 	// alternates b/w 2 phases, 2000Hz & 25000Hz every 0.12s
            if (phase == 0U)
            {
                Buzzer_SetTone(2500U);
            }
            else
            {
                Buzzer_SetTone(2000U);
            }
            break;
        }

        // stops buzzer if unexpected threat state encountered
        default:
            Buzzer_Stop();
            break;
    }
}


/* PRINT THREAT STATUS THROUGH UART -> TeraTerm */
static void Zombie_PrintStatus(void)
{
    char message[180];
    switch (zombieThreat)		// print appropriate msg for each case
    {
        case ZOMBIE_SAFE:
            snprintf(message,sizeof(message),
                "\r\n"
                "BATTLE MODE\r\n"
                "ZOMBIE STATUS: SAFE\r\n"
                "IR: NO OBJECT DETECTED\r\n"
                "SOUND: QUIET\r\n"
            );
            break;

        case ZOMBIE_APPROACHING:
            snprintf(message, sizeof(message),
                "\r\n"
                "!!! WARNING !!!\r\n"
                "ZOMBIE DETECTED\r\n"
                "IR: OBJECT WITHIN RANGE\r\n"
                "SOUND: QUIET\r\n"
                "PREPARE YOUR LASER!\r\n"
            );
            break;

        case ZOMBIE_ROARING:
            snprintf(message,sizeof(message),
                "\r\n"
                "!!! SOUND DETECTED !!!\r\n"
                "ZOMBIE IS ROARING\r\n"
                "THREAT LEVEL: HIGH\r\n"
                "PREPARE TO DEFEND!\r\n"
            );
            break;

        case ZOMBIE_CRITICAL:
            snprintf(message,sizeof(message),
                "\r\n"
                "!!! DANGER !!!\r\n"
                "ZOMBIE ATTACK IMMINENT\r\n"
                "IR: OBJECT DETECTED\r\n"
                "SOUND: ROARING\r\n"
                "FIRE YOUR LASER!\r\n"
            );
            break;

        default:

            return;
    }
    // selects UART1, converts char array into byte pointer for HAL, message length, max timeout of 1s
    HAL_UART_Transmit(&huart1,(uint8_t *)message,strlen(message), 1000U);
}


/* MAIN ZOMBIE SYSTEM UPDATE*/
void Zombie_Update(uint8_t battleMode)		// function: 1 when in BATTLE mode, else 0
{
    uint32_t currentTick = HAL_GetTick();

    /* Stop zombie detection outside BATTLE MODE = none */
    if (!battleMode)
    {
        Buzzer_Stop();
        zombieRoaring = 0U;
        irDetected = 0U;
        return;
    }



    /* Sample sensors every 50 ms (non-blocking) */
    if ((uint32_t)(currentTick - lastZombieSampleTick) >= 50U)
    {
        lastZombieSampleTick = currentTick;

        /* Read IR sensor */
        irDetected = IR_Read();

        /* Read sound intensity */
        soundPeakToPeak = Sound_ReadPeakToPeak();

        /* Update roar detection */
        Sound_UpdateDetection();

        /* Classify zombie threat */
        ZombieThreat newThreat;

        /* LEVEL 3: Object detected AND roaring */
        if (irDetected && zombieRoaring)
        {
            newThreat = ZOMBIE_CRITICAL;
        }

        /* LEVEL 2: Roaring */
        else if (zombieRoaring)
        {
            newThreat = ZOMBIE_ROARING;
        }

        /* LEVEL 1: Object detected */
        else if (irDetected)
        {
            newThreat = ZOMBIE_APPROACHING;
        }

        /* LEVEL 0: SAFE */
        else
        {
            newThreat = ZOMBIE_SAFE;
        }

        /* Only print status when threat level changes */
        if (newThreat != zombieThreat)
        {
            zombieThreat = newThreat;
            threatStartTick = currentTick;
            Zombie_PrintStatus();
        }
    }

    /* Update buzzer continuously according to PWM state */
    Buzzer_Update();
}

/* PUBLIC GETTER FUNCTIONS -> returns each data when used in main.c */
ZombieThreat Zombie_GetThreat(void)
{
    return zombieThreat;
}

uint16_t Zombie_GetSoundLevel(void)
{
    return soundPeakToPeak;
}

uint8_t Zombie_IsIRDetected(void)
{
    return irDetected;
}


/* START DRONE RESCUE COUNTDOWN */
void Zombie_StartRescueCountdown(void)
{
    rescueCountdownActive = 1U;			// activate rescue countdown
    rescueCountdownStartTick = HAL_GetTick();	// when drone is first flipped

    /* Reset buzzer before countdown starts */
    Buzzer_Stop();
}


/* STOP DRONE RESCUE COUNTDOWN -> when double press, no more countdown */
void Zombie_StopRescueCountdown(void)
{
    rescueCountdownActive = 0U;
    /* Stop countdown buzzer immediately */
    Buzzer_Stop();
}



/* ZOMBIE HARDWARE ERROR HANDLER */
static void Zombie_Error_Handler(void)
{
    __disable_irq();				// Disables interrupts globally
    while (1)						// causes infinite loop, does not run code -> halts processor when system is in invalid state
    {
        /* Stop execution if hardware initialisation fails */
    }
}

