/* all_sensors.h */

#ifndef ALLSENSORS_H
#define ALLSENSORS_H

#include "main.h"
#include <stdint.h>

/* Initialise all six sensors */
void AllSensors_Init(void);

/* Update sensor readings and telemetry */
void AllSensors_Update(uint8_t telemetryEnabled);

/* Handle HTS221 data-ready interrupt */
void AllSensors_EXTI_Callback(uint16_t GPIO_Pin);

/* Sensor getters */
float AllSensors_GetAccelZ(void);
float AllSensors_GetTemperature(void);
float AllSensors_GetPressure(void);
float AllSensors_GetHumidity(void);


#endif


