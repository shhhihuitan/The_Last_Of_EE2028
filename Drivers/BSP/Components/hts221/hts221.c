/**
 ******************************************************************************
 * @file    hts221.c
 * @author  MCD Application Team
 * @brief   This file provides a set of functions needed to manage the HTS221
 *          humidity and temperature devices
 ******************************************************************************
 * @attention
 *
 * <h2><center>&copy; Copyright (c) 2017 STMicroelectronics.
 * All rights reserved.</center></h2>
 *
 * This software component is licensed by ST under BSD 3-Clause license,
 * the "License"; You may not use this file except in compliance with the
 * License. You may obtain a copy of the License at:
 *                        opensource.org/licenses/BSD-3-Clause
 *
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "hts221.h"

/** @addtogroup BSP
  * @{
  */

/** @addtogroup Component
  * @{
  */

/** @defgroup HTS221 HTS221
  * @{
  */

/** @defgroup HTS221_Private_Variables HTS221 Private Variables
  * @{
  */
/* HTS221 Humidity Private Variables */
HSENSOR_DrvTypeDef HTS221_H_Drv =
{
  HTS221_H_Init,
  HTS221_H_ReadID,
  HTS221_H_ReadHumidity
};

/* HTS221_Temperature_Private_Variables */ 
TSENSOR_DrvTypeDef HTS221_T_Drv =
{
  HTS221_T_Init,
  0,
  0,
  HTS221_T_ReadTemp
};
/**
  * @}
  */ 

/** @defgroup HTS221_Humidity_Private_Functions HTS221 Humidity Private Functions
  * @{
  */
/**
  * @brief  Set HTS221 humidity sensor Initialization.
  */
void HTS221_H_Init(uint16_t DeviceAddr)
{
  uint8_t tmp;
  
  /* Read CTRL_REG1 */
  tmp = SENSOR_IO_Read(DeviceAddr, HTS221_CTRL_REG1);
  
  /* Enable BDU */
  tmp &= ~HTS221_BDU_MASK;
  tmp |= (1 << HTS221_BDU_BIT);
  
  /* Set default ODR */
  tmp &= ~HTS221_ODR_MASK;
  tmp |= (uint8_t)0x01; /* Set ODR to 1Hz */
  
  /* Activate the device */
  tmp |= HTS221_PD_MASK;
  
  /* Apply settings to CTRL_REG1 */
  SENSOR_IO_Write(DeviceAddr, HTS221_CTRL_REG1, tmp);
}

/**
  * @brief  Read HTS221 ID.
  * @retval ID 
  */
uint8_t HTS221_H_ReadID(uint16_t DeviceAddr)
{  
  uint8_t ctrl = 0x00;
 
  /* IO interface initialization */
  SENSOR_IO_Init(); 
  
  /* Read value at Who am I register address */
  ctrl = SENSOR_IO_Read(DeviceAddr, HTS221_WHO_AM_I_REG);
  
  return ctrl;
}

/**
  * @brief  Read humidity value of HTS221
  * @retval humidity value;
  */
float HTS221_H_ReadHumidity(uint16_t DeviceAddr)
{
	static uint8_t calibrated = 0;
	static int16_t H0_T0_out, H1_T0_out;
	static float H0_rh, H1_rh;
	static float humiditySlope;

	int16_t H_T_out;
	uint8_t buffer[2];
	float tmp_f;

	if (calibrated == 0)
	{
		SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_H0_RH_X2 | 0x80), buffer, 2);

		H0_rh = buffer[0] >> 1;
		H1_rh = buffer[1] >> 1;

		SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_H0_T0_OUT_L | 0x80), buffer, 2);

		H0_T0_out = (((uint16_t)buffer[1]) << 8) | (uint16_t)buffer[0];

		SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_H1_T0_OUT_L | 0x80), buffer, 2);

		H1_T0_out = (((uint16_t)buffer[1]) << 8) | (uint16_t)buffer[0];

		// slope m of calibration line
		humiditySlope = (H1_rh - H0_rh) / (float)(H1_T0_out - H0_T0_out);

		calibrated = 1;
	}

	// only keep checking current humidity reading --> before = 4(3+2) = 20 bytes --> 3+2 bytes : reduction = 75%
  SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_HR_OUT_L_REG | 0x80), buffer, 2);

  H_T_out = (((uint16_t)buffer[1]) << 8) | (uint16_t)buffer[0];

  // tmp_f = (float)(H_T_out - H0_T0_out) * (float)(H1_rh - H0_rh) / (float)(H1_T0_out - H0_T0_out)  +  H0_rh;
  tmp_f = humiditySlope * (H_T_out - H0_T0_out) + H0_rh;
  tmp_f *= 10.0f;

  tmp_f = ( tmp_f > 1000.0f ) ? 1000.0f
        : ( tmp_f <    0.0f ) ?    0.0f
        : tmp_f;

  return (tmp_f / 10.0f);
}


/**
  * @}
  */ 

/** @defgroup HTS221_Temperature_Private_Functions HTS221 Temperature Private Functions
  * @{
  */

/**
  * @brief  Set HTS221 temperature sensor Initialization.
  * @param  DeviceAddr: I2C device address
  * @param  InitStruct: pointer to a TSENSOR_InitTypeDef structure 
  *         that contains the configuration setting for the HTS221.
  */
void HTS221_T_Init(uint16_t DeviceAddr, TSENSOR_InitTypeDef *pInitStruct)
{  
  uint8_t tmp;
  
  /* Read CTRL_REG1 */
  tmp = SENSOR_IO_Read(DeviceAddr, HTS221_CTRL_REG1);
  
  /* Enable BDU */
  tmp &= ~HTS221_BDU_MASK;
  tmp |= (1 << HTS221_BDU_BIT);
  
  /* Set default ODR */
  tmp &= ~HTS221_ODR_MASK;
  tmp |= (uint8_t)0x01; /* Set ODR to 1Hz */
  
  /* Activate the device */
  tmp |= HTS221_PD_MASK;
  
  /* Apply settings to CTRL_REG1 */
  SENSOR_IO_Write(DeviceAddr, HTS221_CTRL_REG1, tmp);
}

/**
  * @brief  Read temperature value of HTS221
  * @param  DeviceAddr: I2C device address
  * @retval temperature value
  */
float HTS221_T_ReadTemp(uint16_t DeviceAddr)
{
	// make calibration temp of T0, T0/T1 MSB, T0 before calibration static -> their values do not change
	static uint8_t calibrated = 0;
	static float T0_degC, T1_degC;
	static int16_t T0_out, T1_out;
	static float tempSlope;

	int16_t T_out;
	uint8_t buffer[4], tmp;
	float tmp_f;

	if (calibrated == 0) // keep values of static temps, only read them if no calibration saved
	{
		SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_T0_DEGC_X8 | 0x80), buffer, 2); // calibration temp of T0 stored after x8
		tmp = SENSOR_IO_Read(DeviceAddr, HTS221_T0_T1_DEGC_H2); // T1/T0 MSB
		uint16_t T0_x8, T1_x8;

		T0_x8 = (((uint16_t)(tmp & 0x03)) << 8) | ((uint16_t)buffer[0]);
		T1_x8 = (((uint16_t)(tmp & 0x0C)) << 6) | ((uint16_t)buffer[1]);

		T0_degC = (float)T0_x8 / 8.0f; // in tutorial 5
		T1_degC = (float)T1_x8 / 8.0f;

		SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_T0_OUT_L | 0x80), buffer, 4); // read T0 before calibration

		T0_out = (int16_t)(((uint16_t)buffer[1]) << 8) | (uint16_t)buffer[0];
		T1_out = (int16_t)(((uint16_t)buffer[3]) << 8) | (uint16_t)buffer[2];

		// slope m of calibration line
		tempSlope = (T1_degC - T0_degC) / (float)(T1_out - T0_out);

		calibrated = 1;
	}

	// only keep checking current temp reading -> (tut 5) 76.19% fewer bytes!
  SENSOR_IO_ReadMultiple(DeviceAddr, (HTS221_TEMP_OUT_L_REG | 0x80), buffer, 2); // read current temp (before calibration)

  T_out = (((uint16_t)buffer[1]) << 8) | (uint16_t)buffer[0];

  // tmp_f = (float)(T_out - T0_out) * (float)(T1_degC - T0_degC) / (float)(T1_out - T0_out)  +  T0_degC;
  // optimised -> call the function instead of calcluating every time
  // og function performs a floating-point division every time the temperature is calculated
  // optimised function performs that division only once during calibration
  tmp_f = tempSlope * (T_out - T0_out) + T0_degC;
  return tmp_f;
}

/**
  * @}
  */

/**
  * @}
  */
  
/**
  * @}
  */
  
/**
  * @}
  */
  

/* =========================================================================
   COMBINED HUMIDITY AND TEMPERATURE CONVERSION
   ========================================================================= */

/*
 * Cache calibration coefficients so that they are read only once.
 * This function accepts the raw humidity and temperature values
 * obtained from the four-byte burst I2C read.
 */

uint8_t HTS221_ConvertRawPair(
    uint16_t DeviceAddr,
    int16_t H_T_out,
    int16_t T_out,
    float *humidity,
    float *temperature)
{
    static uint8_t calibrated = 0;

    static int16_t H0_T0_out;
    static int16_t H1_T0_out;

    static int16_t T0_out;
    static int16_t T1_out;

    static float H0_rh;
    static float H1_rh;

    static float T0_degC;
    static float T1_degC;

    static float humiditySlope;
    static float tempSlope;

    uint8_t buffer[4] = {0};
    uint8_t tmp = 0;

    if ((humidity == 0) || (temperature == 0))
    {
        return 0;
    }

    /* Read calibration data only once */

    if (calibrated == 0)
    {
        /* 1. Humidity calibration endpoints */

        if (SENSOR_IO_ReadMultiple(
                DeviceAddr,
                (HTS221_H0_RH_X2 | 0x80U),
                buffer,
                2) != 0U)
        {
            return 0;
        }

        H0_rh = (float)buffer[0] / 2.0f;
        H1_rh = (float)buffer[1] / 2.0f;


        /* 2. Humidity calibration output values */

        if (SENSOR_IO_ReadMultiple(
                DeviceAddr,
                (HTS221_H0_T0_OUT_L | 0x80U),
                buffer,
                2) != 0U)
        {
            return 0;
        }

        H0_T0_out = (int16_t)(
            ((uint16_t)buffer[1] << 8) |
            (uint16_t)buffer[0]
        );


        if (SENSOR_IO_ReadMultiple(
                DeviceAddr,
                (HTS221_H1_T0_OUT_L | 0x80U),
                buffer,
                2) != 0U)
        {
            return 0;
        }

        H1_T0_out = (int16_t)(
            ((uint16_t)buffer[1] << 8) |
            (uint16_t)buffer[0]
        );


        /* 3. Temperature calibration endpoints */

        if (SENSOR_IO_ReadMultiple(
                DeviceAddr,
                (HTS221_T0_DEGC_X8 | 0x80U),
                buffer,
                2) != 0U)
        {
            return 0;
        }

        if (SENSOR_IO_ReadMultiple(
                DeviceAddr,
                HTS221_T0_T1_DEGC_H2,
                &tmp,
                1) != 0U)
        {
            return 0;
        }

        uint16_t T0_x8 =
            (((uint16_t)(tmp & 0x03U)) << 8) |
            (uint16_t)buffer[0];

        uint16_t T1_x8 =
            (((uint16_t)(tmp & 0x0CU)) << 6) |
            (uint16_t)buffer[1];

        T0_degC = (float)T0_x8 / 8.0f;
        T1_degC = (float)T1_x8 / 8.0f;


        /* 4. Temperature calibration raw output values */

        if (SENSOR_IO_ReadMultiple(
                DeviceAddr,
                (HTS221_T0_OUT_L | 0x80U),
                buffer,
                4) != 0U)
        {
            return 0;
        }

        T0_out = (int16_t)(
            ((uint16_t)buffer[1] << 8) |
            (uint16_t)buffer[0]
        );

        T1_out = (int16_t)(
            ((uint16_t)buffer[3] << 8) |
            (uint16_t)buffer[2]
        );


        /* 5. Check calibration denominators */

        if ((H1_T0_out == H0_T0_out) ||
            (T1_out == T0_out))
        {
            return 0;
        }


        /* 6. Calculate both slopes once */

        humiditySlope =
            (H1_rh - H0_rh) /
            (float)(H1_T0_out - H0_T0_out);

        tempSlope =
            (T1_degC - T0_degC) /
            (float)(T1_out - T0_out);


        calibrated = 1;
    }


    /* 7. Convert current humidity */

    *humidity =
        humiditySlope * (float)(H_T_out - H0_T0_out) + H0_rh;


    /* Clamp humidity to 0-100 %RH */

    if (*humidity > 100.0f)
    {
        *humidity = 100.0f;
    }

    if (*humidity < 0.0f)
    {
        *humidity = 0.0f;
    }


    /* 8. Convert current temperature */

    *temperature =
        tempSlope * (float)(T_out - T0_out) + T0_degC;


    return 1;
}


/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
