/*
 * allsensors.c
 *
 *
 * Sensors:
 * 1. Accelerometer
 * 2. STTS751 Temperature
 * 3. Magnetometer
 * 4. Gyroscope
 * 5. Pressure
 * 6. HTS221 Humidity (Interrupt-driven I2C)
 */

#include "allsensors.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>

// BSP Sensor Drivers
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01_accelero.h"
// #include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01_tsensor.h"
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01_magneto.h"
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01_gyro.h"
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01_psensor.h"
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01_hsensor.h"
#include "../../Drivers/BSP/B-L4S5I-IOT01/stm32l4s5i_iot01.h" //provides the declerations for the BSP User Button initialisation



/* Existing BSP I2C handler */
extern I2C_HandleTypeDef hI2cHandler;

/* Existing UART handler from main.c */
extern UART_HandleTypeDef huart1;



// HTS221 register configuration
#define HTS221_CTRL_REG1_ADDRESS    0x20U
#define HTS221_CTRL_REG3_ADDRESS    0x22U

#define HTS221_DRDY_ENABLE          0x04U
#define HTS221_DATA_REGISTER        0xA8U
#define HTS221_DATA_LENGTH          4U

#define HTS221_CALIB_REGISTER       0xB0U
#define HTS221_CALIB_LENGTH         16U


/* CTRL_REG1 settings */
#define HTS221_PD_ACTIVE            0x80U
#define HTS221_BDU_ENABLE           0x04U
#define HTS221_ODR_1HZ              0x01U


/* HTS221 interrupt-driven I2C variables */
static volatile uint8_t i2cReadComplete = 0; // interrupt
static volatile uint8_t sensorDataReady = 0; // interrupt for hts221
static volatile uint8_t i2cReadError = 0;
static volatile uint8_t i2cReadPending = 0;

static uint8_t hts221Buffer[4];

static int16_t H_T_out;
static int16_t T_out;





/* SENSOR THRESHOLDS */
/* Accelerometer thresholds (m/s^2) */
#define ACCEL_LOW       -15.0f
#define ACCEL_HIGH       15.0f

/* Temperature thresholds (C) */
#define TEMP_LOW         10.0f
#define TEMP_HIGH        45.0f

/* Magnetometer thresholds (mG) */
#define MAG_LOW       -6000.0f
#define MAG_HIGH       6000.0f

/* Gyroscope thresholds (mdps) */
#define GYRO_LOW    -200000.0f
#define GYRO_HIGH    200000.0f

/* Pressure thresholds (hPa) */
#define PRESSURE_LOW     800.0f
#define PRESSURE_HIGH   1050.0f

/* Humidity thresholds (%RH) */
#define HUMIDITY_LOW      30.0f
#define HUMIDITY_HIGH     95.0f



/* HTS221 CALIBRATION VARIABLES */
/* Factory humidity calibration points */
static float H0_rH = 0.0f;
static float H1_rH = 0.0f;

/* Factory temperature calibration points */
static float T0_degC = 0.0f;
static float T1_degC = 0.0f;

/* Raw calibration output values */
static int16_t H0_T0_OUT = 0;
static int16_t H1_T0_OUT = 0;

static int16_t T0_OUT = 0;
static int16_t T1_OUT = 0;

/* HTS221 calibrated temperature */
static float hts221TemperatureC = 0.0f;

/* Indicates whether calibration was loaded */
static uint8_t hts221CalibrationValid = 0U;

/* Indicates whether a valid humidity reading exists */
static uint8_t hts221DataValid = 0U;




// Sensor reading variables
/* Accelerometer */
static float accel_data[3];
static int16_t accel_data_i16[3];

/* Magnetometer */
static int16_t magneto[3];

/* Gyroscope */
static float gyro_data[3];

/* Other sensors */
// static float temp_data = 0.0f;
static float pressure_data = 0.0f;
static float humidity_data = 0.0f;

// timing variables
static uint32_t previousSensorTick = 0U;
static uint8_t sensorInitialised = 0U;


/* SENSOR DATA STRUCTURE */
typedef struct
{
    float accel[3];
    float temperature;
    int16_t magneto[3];
    float gyro[3];
    float pressure;
    float humidity;
} SensorData;


float AllSensors_GetHTS221Temperature(void)
{
    return hts221TemperatureC;
}



// private function delcarations
static HAL_StatusTypeDef HTS221_Configure(void);
static HAL_StatusTypeDef HTS221_LoadCalibration(void);

static HAL_StatusTypeDef HTS221_EnableDRDY(void);
static void HTS221_DRDY_Init(void);
static void HTS221_Update(void);

static void HTS221_ConvertReadings(void);
static int16_t HTS221_ReadS16(const uint8_t *data);

static void AllSensors_Read(void);
static void AllSensors_SendTelemetry(void);

static uint8_t IsOutsideRange(float value, float low, float high);
static uint8_t Telemetry_CheckThresholds(const SensorData *data);

static void PrintOneViolation(const char *name,float value,float low,float high,const char *unit);
static void Telemetry_PrintViolations(const SensorData *data);
static void Telemetry_Update(const SensorData *data);



/* Peripheral initializations using BSP functions */
void AllSensors_Init(void)
{
    sensorInitialised = 0U;

    BSP_ACCELERO_Init();
//    BSP_TSENSOR_Init();
    BSP_MAGNETO_Init();
    BSP_GYRO_Init();
    BSP_PSENSOR_Init();
    BSP_HSENSOR_Init();

    /* Configure HTS221 for interrupt-driven
       humidity and temperature acquisition */
    if (HTS221_Configure() != HAL_OK)
    {
        return;
    }

    /* Read individual factory calibration values */
    if (HTS221_LoadCalibration() != HAL_OK)
    {
        return;
    }

    /* Configure HTS221 data-ready GPIO interrupt */
    HTS221_DRDY_Init();

    /* Enable HTS221 data-ready output */
    if (HTS221_EnableDRDY() != HAL_OK)
    {
        return;
    }

    /* Reset interrupt flags */
    sensorDataReady = 0U;
    i2cReadComplete = 0U;
    i2cReadError = 0U;
    i2cReadPending = 0U;
    hts221DataValid = 0U;

    // Initialise one-second sensor timer
    previousSensorTick = HAL_GetTick();
    sensorInitialised = 1U;
}



/* =========================================
   CONFIGURE HTS221
   ========================================= */
static HAL_StatusTypeDef HTS221_Configure(void)
{
    uint8_t ctrl1 = 0U;
    /* Read CTRL_REG1 */
    if (HAL_I2C_Mem_Read(
            &hI2cHandler,
            HTS221_I2C_ADDRESS,
            HTS221_CTRL_REG1_ADDRESS,
            I2C_MEMADD_SIZE_8BIT,
            &ctrl1,
            1U,
            1000U
        ) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* Clear power, BDU and ODR bits */
    ctrl1 &= (uint8_t)~0x87U;

    /* Activate sensor */
    ctrl1 |= HTS221_PD_ACTIVE;

    /* Enable Block Data Update */
    ctrl1 |= HTS221_BDU_ENABLE;

    /* Set output data rate to 1 Hz */
    ctrl1 |= HTS221_ODR_1HZ;

    /* Write CTRL_REG1 */
    if (HAL_I2C_Mem_Write(
            &hI2cHandler,
            HTS221_I2C_ADDRESS,
            HTS221_CTRL_REG1_ADDRESS,
            I2C_MEMADD_SIZE_8BIT,
            &ctrl1,
            1U,
            1000U
        ) != HAL_OK)
    {
        return HAL_ERROR;
    }
    return HAL_OK;
}



/* READ HTS221 CALIBRATION REGISTERS */
static HAL_StatusTypeDef HTS221_LoadCalibration(void)
{
    uint8_t calibrationData[HTS221_CALIB_LENGTH] = {0};

    /* Read calibration registers 0x30 to 0x3F */
    if (HAL_I2C_Mem_Read(&hI2cHandler,HTS221_I2C_ADDRESS,HTS221_CALIB_REGISTER,
    		I2C_MEMADD_SIZE_8BIT,calibrationData,HTS221_CALIB_LENGTH,1000U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* Humidity calibration values */
    H0_rH = (float)calibrationData[0] / 2.0f;
    H1_rH = (float)calibrationData[1] / 2.0f;

    /* Temperature calibration values */
    uint16_t T0_degC_x8 = (uint16_t)calibrationData[2] |
        ((uint16_t)(calibrationData[5] & 0x03U) << 8);

    uint16_t T1_degC_x8 = (uint16_t)calibrationData[3] |
        ((uint16_t)(calibrationData[5] & 0x0CU) << 6);

    T0_degC = (float)T0_degC_x8 / 8.0f;
    T1_degC = (float)T1_degC_x8 / 8.0f;

    /* Raw humidity calibration outputs */
    H0_T0_OUT = HTS221_ReadS16(&calibrationData[6]);
    H1_T0_OUT = HTS221_ReadS16(&calibrationData[10]);

    /* Raw temperature calibration outputs */
    T0_OUT = HTS221_ReadS16(&calibrationData[12]);
    T1_OUT = HTS221_ReadS16(&calibrationData[14]);

    /* Validate calibration interpolation ranges */
    if (H1_T0_OUT == H0_T0_OUT ||
        T1_OUT == T0_OUT)
    {
        return HAL_ERROR;
    }

    if (H1_rH == H0_rH ||
        T1_degC == T0_degC)
    {
        return HAL_ERROR;
    }
    hts221CalibrationValid = 1U;
    return HAL_OK;
}


/* =========================================
   RECONSTRUCT SIGNED 16-BIT VALUE
   ========================================= */
static int16_t HTS221_ReadS16(const uint8_t *data)
{
    uint16_t rawValue =
        (uint16_t)data[0] |
        ((uint16_t)data[1] << 8);
    return (int16_t)rawValue;
}



// HTS221 helper functions
// enable hts221 data ready
static HAL_StatusTypeDef HTS221_EnableDRDY(void)
{
    uint8_t ctrl3 = 0;

    /* Read CTRL_REG3 */
    if (HAL_I2C_Mem_Read(
            &hI2cHandler,
            HTS221_I2C_ADDRESS,
            HTS221_CTRL_REG3_ADDRESS,
            I2C_MEMADD_SIZE_8BIT,
            &ctrl3,
            1,
            1000U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* Enable Data Ready output */
    ctrl3 |= HTS221_DRDY_ENABLE;

    /* Write CTRL_REG3 */
    if (HAL_I2C_Mem_Write(
        &hI2cHandler,
        HTS221_I2C_ADDRESS,
        HTS221_CTRL_REG3_ADDRESS,
        I2C_MEMADD_SIZE_8BIT,
        &ctrl3,
        1,
        1000U) != HAL_OK)
    {
    	return HAL_ERROR;
    }
    return HAL_OK;
}


static void HTS221_DRDY_Init(void)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = HTS221_DRDY_EXTI15_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;

    HAL_GPIO_Init(
        HTS221_DRDY_EXTI15_GPIO_Port,
        &GPIO_InitStruct);

    /* Clear pending interrupt */
    __HAL_GPIO_EXTI_CLEAR_IT(HTS221_DRDY_EXTI15_Pin);

    /* Set interrupt priority */
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 2, 0);

    /* Enable interrupt */
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

// interrupt callbacks
// HTS221 DATA READY GPIO CALLBACK
void AllSensors_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == HTS221_DRDY_EXTI15_Pin)
    {
        sensorDataReady = 1U;
    }
}

// I2C Transfer Completion Callback -> overwrite HAL_I2C_MemRxCpltCallback for interrupt usage when reading temp/ humidity
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c_callback)
{
    if (hi2c_callback == &hI2cHandler)
    {
        i2cReadComplete = 1;
    }
}

/* I2C Error Callback */
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == &hI2cHandler)
    {
        i2cReadError = 1;
        i2cReadComplete = 1;
    }
}


static void HTS221_Update(void)
{
	/* INTERRUPT-DRIVEN HTS221 SENSOR READ */
	/* STEP 1: Check if new sensor data is ready */
	static uint32_t lastReadTick = 0U; // ADDED
	if (!sensorDataReady && !i2cReadPending &&
		(uint32_t)(HAL_GetTick() - lastReadTick) > 1500U) // ADDED
	{
		sensorDataReady = 1U;   // fallback if DRDY edge is missed // ADDED
	}

	if (sensorDataReady && !i2cReadPending)
	{
		lastReadTick = HAL_GetTick(); // ADDED
		sensorDataReady = 0;
		i2cReadComplete = 0;
		i2cReadError = 0;
		i2cReadPending = 1;

		/* STEP 2: Start non-blocking I2C read */
		if (HAL_I2C_Mem_Read_IT(&hI2cHandler, HTS221_I2C_ADDRESS, HTS221_DATA_REGISTER,
				I2C_MEMADD_SIZE_8BIT, hts221Buffer, HTS221_DATA_LENGTH) != HAL_OK)
		{
			i2cReadPending = 0;
			i2cReadError = 1;
		}
	}

	/* STEP 3: Check if I2C transfer has completed */
	if (i2cReadPending && i2cReadComplete)
	{
		i2cReadPending = 0;
		i2cReadComplete = 0;
		if (!i2cReadError && hts221CalibrationValid)
		{
            /* STEP 4: Reconstruct raw humidity */
            H_T_out = HTS221_ReadS16(&hts221Buffer[0]);

            /* STEP 5: Reconstruct raw temperature */
            T_out = HTS221_ReadS16(&hts221Buffer[2]);

            /* STEP 6: Convert raw readings into physical units */
            HTS221_ConvertReadings();
            hts221DataValid = 1U;
		}
		else
		{
			// Clear error for the next transaction
            i2cReadError = 0U;
		}
	}
}


/* CONVERT RAW HTS221 READINGS */
static void HTS221_ConvertReadings(void)
{
    /* Humidity linear interpolation */
    humidity_data = H0_rH + ((float)(H_T_out - H0_T0_OUT) *
         (H1_rH - H0_rH)) / (float)(H1_T0_OUT - H0_T0_OUT);

    /* Temperature linear interpolation */
    hts221TemperatureC = T0_degC + ((float)(T_out - T0_OUT) *
         (T1_degC - T0_degC)) / (float)(T1_OUT - T0_OUT);

    /* Keep humidity within its physical range */
    if (humidity_data < 0.0f)
    {
        humidity_data = 0.0f;
    }

    if (humidity_data > 100.0f)
    {
        humidity_data = 100.0f;
    }
}



/* READ ALL SIX SENSORS */
static void AllSensors_Read(void)
{
    /* Read pressure */
    pressure_data = BSP_PSENSOR_ReadPressure();

    /* Read accelerometer */
    BSP_ACCELERO_AccGetXYZ(accel_data_i16);

    /* Read magnetometer */
    BSP_MAGNETO_GetXYZ(magneto);

    /* Read gyroscope */
    BSP_GYRO_GetXYZ(gyro_data);

    /* Convert accelerometer from mg to m/s^2 */
    accel_data[0] = (float)accel_data_i16[0] * (9.8f / 1000.0f);
    accel_data[1] = (float)accel_data_i16[1] * (9.8f / 1000.0f);
    accel_data[2] = (float)accel_data_i16[2] * (9.8f / 1000.0f);
}


// SEND SENSOR READINGS THROUGH UART
static void AllSensors_SendTelemetry(void)
{
	char message[256];
	snprintf(message, sizeof(message),
			"\r\n"
			"Accel X: %.2f; Accel Y: %.2f; Accel Z: %.2f m/s^2\r\n"
			"Temperature (HTS221): %.2f C\r\n"
			"Magnetometer X: %d, Y: %d, Z: %d mG\r\n"
			"Gyroscope X: %.2f; Y: %.2f; Z: %.2f mdps\r\n"
			"Pressure: %.2f hPa\r\n"
			"Humidity: %.2f %%RH\r\n", //\r\n sends carriage in return and newline, so the terminal starts the next message at the beginning of a new line
			accel_data[0], accel_data[1], accel_data[2],
			hts221TemperatureC,
			(int)magneto[0], (int)magneto[1], (int)magneto[2],
			gyro_data[0], gyro_data[1], gyro_data[2],
			pressure_data, humidity_data);

	HAL_UART_Transmit(&huart1, (uint8_t*)message, strlen(message),0xFFFF);
	//tells the STM32 to send the contents of message through UART
}



/* CHECK INDIVIDUAL SENSOR THRESHOLD if violated - telementry */
static uint8_t IsOutsideRange(float value,float low,float high)
{
    if (value < low || value > high)
    {
        return 1U;
    }
    return 0U;
}


/* CHECK ALL SENSOR THRESHOLDS */
static uint8_t Telemetry_CheckThresholds(const SensorData *data)
{
    if (data == NULL)
    {
        return 0U;
    }

    /* Check accelerometer */
    if (IsOutsideRange(data->accel[0], ACCEL_LOW, ACCEL_HIGH) ||
        IsOutsideRange(data->accel[1], ACCEL_LOW, ACCEL_HIGH) ||
        IsOutsideRange(data->accel[2], ACCEL_LOW, ACCEL_HIGH))
    {
        return 1U;
    }

    /* Check temperature */
    if (IsOutsideRange(data->temperature, TEMP_LOW, TEMP_HIGH))
    {
        return 1U;
    }

    /* Check magnetometer */
    if (IsOutsideRange((float)data->magneto[0], MAG_LOW, MAG_HIGH) ||
        IsOutsideRange((float)data->magneto[1], MAG_LOW, MAG_HIGH) ||
        IsOutsideRange((float)data->magneto[2], MAG_LOW, MAG_HIGH))
    {
        return 1U;
    }

    /* Check gyroscope */
    if (IsOutsideRange(data->gyro[0], GYRO_LOW, GYRO_HIGH) ||
        IsOutsideRange(data->gyro[1], GYRO_LOW, GYRO_HIGH) ||
        IsOutsideRange(data->gyro[2], GYRO_LOW, GYRO_HIGH))
    {
        return 1U;
    }

    /* Check pressure */
    if (IsOutsideRange(data->pressure, PRESSURE_LOW, PRESSURE_HIGH))
    {
        return 1U;
    }

    /* Check humidity */
    if (IsOutsideRange(data->humidity, HUMIDITY_LOW, HUMIDITY_HIGH))
    {
        return 1U;
    }

    /* All readings are within range */
    return 0U;
}


/* PRINT ONE THRESHOLD VIOLATION */
static void PrintOneViolation(const char *name,float value,float low,float high, const char *unit)
{
    char message[150];
    if (value > high)
    {
        snprintf(message,sizeof(message),
            "%s: %.2f %s, exceeds upper threshold of %.2f %s.\r\n",
            name,value,unit,high,unit);
    }
    else if (value < low)
    {
        snprintf(message,sizeof(message),
            "%s: %.2f %s, below lower threshold of %.2f %s.\r\n",
            name,value,unit,low,unit);
    }
    else
    {
        return;
    }
    HAL_UART_Transmit(&huart1,(uint8_t *)message,strlen(message),1000U);
}


/* PRINT ALL THRESHOLD VIOLATIONS */
static void Telemetry_PrintViolations(const SensorData *data)
{
    if (data == NULL)
    {
        return;
    }

    /* Accelerometer */
    PrintOneViolation(
        "A:X", data->accel[0],
        ACCEL_LOW, ACCEL_HIGH, "m/s^2"
    );
    PrintOneViolation(
        "A:Y", data->accel[1],
        ACCEL_LOW, ACCEL_HIGH, "m/s^2"
    );
    PrintOneViolation(
        "A:Z", data->accel[2],
        ACCEL_LOW, ACCEL_HIGH, "m/s^2"
    );

    /* Temperature */
    PrintOneViolation(
        "T", data->temperature,
        TEMP_LOW, TEMP_HIGH, "C"
    );

    /* Magnetometer */
    PrintOneViolation(
        "M:X", (float)data->magneto[0],
        MAG_LOW, MAG_HIGH, "mG"
    );
    PrintOneViolation(
        "M:Y", (float)data->magneto[1],
        MAG_LOW, MAG_HIGH, "mG"
    );
    PrintOneViolation(
        "M:Z", (float)data->magneto[2],
        MAG_LOW, MAG_HIGH, "mG"
    );

    /* Gyroscope */
    PrintOneViolation(
        "G:X", data->gyro[0],
        GYRO_LOW, GYRO_HIGH, "mdps"
    );
    PrintOneViolation(
        "G:Y", data->gyro[1],
        GYRO_LOW, GYRO_HIGH, "mdps"
    );
    PrintOneViolation(
        "G:Z", data->gyro[2],
        GYRO_LOW, GYRO_HIGH, "mdps"
    );

    /* Pressure */
    PrintOneViolation(
        "P", data->pressure,
        PRESSURE_LOW, PRESSURE_HIGH, "hPa"
    );

    /* Humidity */
    PrintOneViolation("H", data->humidity,
        HUMIDITY_LOW, HUMIDITY_HIGH, "%RH");
}





/* TELEMETRY TRANSMISSION CONTROL */
static void Telemetry_Update(
    const SensorData *data)
{
    static uint32_t lastViolationLogTick = 0U;
    static uint8_t firstViolation = 1U;

    if (data == NULL)
    {
        return;
    }

    uint32_t currentTick = HAL_GetTick();

    /* Check whether any sensor violates its threshold */
    if (Telemetry_CheckThresholds(data))
    {
        /* Send immediately on first violation,
           then once every second */
        if (firstViolation == 1U ||
            (uint32_t)(currentTick - lastViolationLogTick) >= 1000U)
        {
            Telemetry_PrintViolations(data);
            lastViolationLogTick = currentTick;
            firstViolation = 0U;
        }
    }

    else
    {
        /* All readings are back within range */
        firstViolation = 1U;

        /* Resume normal six-sensor telemetry */
        AllSensors_SendTelemetry();
    }
}







/* UPDATE ALL SENSORS */
void AllSensors_Update(uint8_t telemetryEnabled) // ADDED parameter
{
    if (!sensorInitialised)
    {
        return;
    }

    /* Process HTS221 interrupt-driven I2C */
    HTS221_Update();

    /* Wait if the HTS221 I2C transfer is still ongoing.
       Other BSP sensors may use the same I2C bus. */
    if (i2cReadPending)
    {
        return;
    }

    /* Do not transmit until valid humidity is available */
    if (!hts221DataValid)
    {
        return;
    }

    /* Check whether one second has elapsed */
    uint32_t currentTick = HAL_GetTick();

    if ((uint32_t)(currentTick - previousSensorTick) >= 1000U)
    {
        previousSensorTick = currentTick;

        /* Read all six sensors */
        AllSensors_Read();

        /* Group readings into SensorData structure */
        SensorData data = {0};

        /* Accelerometer */
	   data.accel[0] = accel_data[0];
	   data.accel[1] = accel_data[1];
	   data.accel[2] = accel_data[2];

	   /* Temperature */
	   data.temperature = hts221TemperatureC;

	   /* Magnetometer */
	   data.magneto[0] = magneto[0];
	   data.magneto[1] = magneto[1];
	   data.magneto[2] = magneto[2];

	   /* Gyroscope */
	   data.gyro[0] = gyro_data[0];
	   data.gyro[1] = gyro_data[1];
	   data.gyro[2] = gyro_data[2];

	   /* Pressure and humidity */
	   data.pressure = pressure_data;
	   data.humidity = humidity_data;

	   /* Check thresholds and decide what to transmit */
	   if (telemetryEnabled) // ADDED
	   {
	       Telemetry_Update(&data);
	   }
    }
}





// Getter functions
float AllSensors_GetAccelZ(void)
{
    return accel_data[2];
}

float AllSensors_GetTemperature(void)
{
    return hts221TemperatureC;
}

float AllSensors_GetPressure(void)
{
    return pressure_data;
}

float AllSensors_GetHumidity(void)
{
    return humidity_data;
}
