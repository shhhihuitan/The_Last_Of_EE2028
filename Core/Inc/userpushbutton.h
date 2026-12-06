// userpushbutton

#ifndef USERPUSHBUTTON_H
#define USERPUSHBUTTON_H

#include "main.h"

void UserButton_Init(void);

void UserButton_EXTI_Callback(uint16_t GPIO_Pin);

void UserButton_Update(void);

uint8_t UserButton_TakeSinglePress(void);

uint8_t UserButton_TakeDoublePress(void);

#endif


