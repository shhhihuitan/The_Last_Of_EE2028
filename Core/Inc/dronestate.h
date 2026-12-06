// drone state - last of ee2028

#ifndef DRONESTATE_H
#define DRONESTATE_H

#include "main.h"

void DroneState_Init(void);

void DroneState_Update(float accelZ,uint8_t battleMode);

void DroneState_Process(void);
void DroneState_Clear(void);

uint8_t DroneState_IsAttacked(void);
uint8_t DroneState_IsDead(void);

#endif


