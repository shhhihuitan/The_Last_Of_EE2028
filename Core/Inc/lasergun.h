// lasergun.h

#ifndef LASERGUN_H
#define LASERGUN_H

#include "main.h"

void LaserGun_Init(void);
void LaserGun_CHARGING(uint8_t battleMode,uint8_t droneAttacked);
void LaserGun_Update(void);

uint8_t LaserGun_GetEnergy(void);
uint8_t LaserGun_IsShotFired(void);

#endif


