// led blinking


#ifndef LEDBLINK_H
#define LEDBLINK_H

#include "main.h"
#include <stdint.h>

/* Initialise LED GPIO */
void LEDBlink_Init(void);

/* Update LED according to game state */
void LEDBlink_Update(
    uint8_t battleMode,
    uint8_t droneAttacked
);

#endif
