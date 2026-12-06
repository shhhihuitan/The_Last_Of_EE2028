/* oled.h */


#ifndef OLED_H
#define OLED_H
#include "main.h"

extern I2C_HandleTypeDef hi2c_oled;


HAL_StatusTypeDef OLED_I2C_Init(void);
HAL_StatusTypeDef OLED_CheckConnection(void);
HAL_StatusTypeDef OLED_Init(void);
HAL_StatusTypeDef OLED_Clear(void);
HAL_StatusTypeDef OLED_DisplayHello(void);
HAL_StatusTypeDef OLED_Off(void);


// New functions
HAL_StatusTypeDef OLED_DrawString(uint8_t page,
                                  uint8_t column,
                                  const char *text);
HAL_StatusTypeDef OLED_ShowStatus(uint8_t mode,
                                 uint8_t energy,
                                 uint8_t last,
                                 uint8_t shot);

#endif
