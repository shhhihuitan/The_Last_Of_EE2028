// define
#ifndef ZOMBIE_H
#define ZOMBIE_H

#include "main.h"



// initialize buzzer countdown
void Zombie_StartRescueCountdown(void);
void Zombie_StopRescueCountdown(void);


/* Zombie threat levels */
typedef enum
{
    ZOMBIE_SAFE = 0,
    ZOMBIE_APPROACHING,
    ZOMBIE_ROARING,
    ZOMBIE_CRITICAL

} ZombieThreat;


/* Public functions */
void Zombie_Init(void);
void Zombie_Update(uint8_t battleMode);
ZombieThreat Zombie_GetThreat(void);
uint16_t Zombie_GetSoundLevel(void);
uint8_t Zombie_IsIRDetected(void);

#endif
