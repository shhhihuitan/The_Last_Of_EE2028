/* oled.c
* EE2028 Drone Status OLED Display */


#include "oled.h"
#include <stdio.h>
#include <string.h>

extern I2C_HandleTypeDef hi2c_oled;

#define OLED_ADDR (0x3C << 1)	//OLED I2C address (7-bit address shifted left for STM32 HAL)


// 1. SEND COMMAND TO OLED
static HAL_StatusTypeDef OLED_Command(uint8_t cmd)		// tells the OLED what to do
{
   uint8_t data[2] = {0x00, cmd};
   return HAL_I2C_Master_Transmit(&hi2c_oled,
       OLED_ADDR,data,2,100U);
   //this is an STM32 HAL function that transmits data through I2C
   //data contains the number of bytes to transmit
   //2 is the number of bytes to transmit
   //100U the timeout of 100 ms
}

// 2. SEND PIXEL DATA TO OLED
static HAL_StatusTypeDef OLED_Data(const uint8_t *data, uint16_t size)	//this function sends the display data (pixel information)
{
   uint8_t buffer[129];		//1 byte is for the control byte and the other 128 are for the display data
   if (data == NULL || size > 128U)
       return HAL_ERROR;
   buffer[0] = 0x40;		//the following bytes are display data, the buffer must start with the address of 0x40
   memcpy(&buffer[1], data, size);		//this copies the pixel data into the buffer, starting from position 1
   return HAL_I2C_Master_Transmit(&hi2c_oled, OLED_ADDR, buffer,size + 1U, 100U);
   //size + 1U because the buffer contains the extra control byte
}

// 3. CHECK OLED CONNECTION
HAL_StatusTypeDef OLED_CheckConnection(void)
{
   return HAL_I2C_IsDeviceReady(&hi2c_oled,OLED_ADDR,3, 100U);
   //check if the OLED responds on the I2C bus
}

// 4. INITIALISE OLED display
HAL_StatusTypeDef OLED_Init(void)
{
   const uint8_t commands[] = {
       0xAE,       // Display OFF
       0xD5, 0x80, // Clock configuration
       0xA8, 0x3F, // Multiplex ratio: 64 rows
       0xD3, 0x00, // Display offset
       0x40,       // Display start line
       0x8D, 0x14, // Enable charge pump
       0x20, 0x02, // Page addressing mode
       0xA1,       // Segment remap
       0xC8,       // COM scan direction
       0xDA, 0x12, // COM pin configuration
       0x81, 0x7F, // Contrast
       0xD9, 0xF1, // Precharge period
       0xDB, 0x40, // VCOMH
       0xA4,       // Display RAM contents
       0xA6,       // Normal display
       0xAF        // Display ON
   };
   for (uint32_t i = 0; i < sizeof(commands); i++)
   {
	   //send the OLED configuration commands sequentially
       if (OLED_Command(commands[i]) != HAL_OK)
           return HAL_ERROR;
   }
   return HAL_OK;
}

// 5. CLEAR OLED SCREEN
HAL_StatusTypeDef OLED_Clear(void)
{
	//the OLED resolution is 128 x 64 pixels, the display is organised into 8 pages (rows), with 8 columns
   uint8_t blank[128] = {0};		//creates an array of 128 bytes of blank pixel data, all initialised to 0 to clear the pages because each page(row) has 128 columns
   for (uint8_t page = 0; page < 8; page++)		//loop through all 8 pages to repeat the clearing process for pages 0 to 7
   {
       if (OLED_Command(0xB0 | page) != HAL_OK)		// select page to clear
           return HAL_ERROR;
       if (OLED_Command(0x00) != HAL_OK)			// lower 4 bits of the column address to 0
           return HAL_ERROR;
       if (OLED_Command(0x10) != HAL_OK)			// sets the higher column address bits to 0
           return HAL_ERROR;
       if (OLED_Data(blank, 128) != HAL_OK)
           return HAL_ERROR;
       //ONLY SENDS the 128 zero bytes (pixel data) to clear all 128 columns of that page; entire page is cleared
   }
   return HAL_OK;
}

// 6. FONT: A-Z, 0-9 AND SPACE
// [37][5] because there are 26 letters + 10 numbers + 1 space = 37 and each character is represented by 5 bytes
static const uint8_t font[37][5] = {
   {0x7E,0x11,0x11,0x11,0x7E}, // A
   {0x7F,0x49,0x49,0x49,0x36}, // B
   {0x3E,0x41,0x41,0x41,0x22}, // C
   {0x7F,0x41,0x41,0x22,0x1C}, // D
   {0x7F,0x49,0x49,0x49,0x41}, // E
   {0x7F,0x09,0x09,0x09,0x01}, // F
   {0x3E,0x41,0x49,0x49,0x7A}, // G
   {0x7F,0x08,0x08,0x08,0x7F}, // H
   {0x00,0x41,0x7F,0x41,0x00}, // I
   {0x20,0x40,0x41,0x3F,0x01}, // J
   {0x7F,0x08,0x14,0x22,0x41}, // K
   {0x7F,0x40,0x40,0x40,0x40}, // L
   {0x7F,0x02,0x0C,0x02,0x7F}, // M
   {0x7F,0x04,0x08,0x10,0x7F}, // N
   {0x3E,0x41,0x41,0x41,0x3E}, // O
   {0x7F,0x09,0x09,0x09,0x06}, // P
   {0x3E,0x41,0x51,0x21,0x5E}, // Q
   {0x7F,0x09,0x19,0x29,0x46}, // R
   {0x46,0x49,0x49,0x49,0x31}, // S
   {0x01,0x01,0x7F,0x01,0x01}, // T
   {0x3F,0x40,0x40,0x40,0x3F}, // U
   {0x1F,0x20,0x40,0x20,0x1F}, // V
   {0x7F,0x20,0x18,0x20,0x7F}, // W
   {0x63,0x14,0x08,0x14,0x63}, // X
   {0x03,0x04,0x78,0x04,0x03}, // Y
   {0x61,0x51,0x49,0x45,0x43}, // Z
   {0x3E,0x51,0x49,0x45,0x3E}, // 0
   {0x00,0x42,0x7F,0x40,0x00}, // 1
   {0x42,0x61,0x51,0x49,0x46}, // 2
   {0x21,0x41,0x45,0x4B,0x31}, // 3
   {0x18,0x14,0x12,0x7F,0x10}, // 4
   {0x27,0x45,0x45,0x45,0x39}, // 5
   {0x3C,0x4A,0x49,0x49,0x30}, // 6
   {0x01,0x71,0x09,0x05,0x03}, // 7
   {0x36,0x49,0x49,0x49,0x36}, // 8
   {0x06,0x49,0x49,0x29,0x1E}, // 9
   {0x00,0x00,0x00,0x00,0x00}  // Space
};
// Convert character to font array index
static uint8_t OLED_FontIndex(char c)
{
   if (c >= 'A' && c <= 'Z')
       return (uint8_t)(c - 'A');
   if (c >= '0' && c <= '9')
       return (uint8_t)(c - '0' + 26);
   return 36;
}

// 7. DRAW STRING AT SPECIFIED PAGE AND COLUMN
// DrawString displays the text on the OLED screen
// takes the text string and converts it into pixel data that the OLED can display
HAL_StatusTypeDef OLED_DrawString(uint8_t page,uint8_t column,const char *text)
{
   if (page > 7 || column > 127 || text == NULL)		// if more than page 7 or more than column 127 or invalid
       return HAL_ERROR;
   uint8_t pixels[128] = {0};		// array to store pixel data to be sent to OLED
   uint16_t length = 0;				// how many bytes of pixel data we have added to the pixel array
   while (*text != '\0' &&
          length + 6U <= sizeof(pixels) &&
          column + length + 6U <= 128U)
   {
	   //length + 6U <= sizeof(pixels); 6U = 5 bytes for the font + 1 blank for spacing between characters (check if theres enough space in the pixel aarray for the next character + space)
	   //column + length + 6U <= 128U; checks whether the text will fit within the 128-column width (there must be enough space on the OLED screen to display another character)
       uint8_t index = OLED_FontIndex(*text);		// index of the character
       for (uint8_t j = 0; j < 5; j++)				// copies the character's 5-byte font pattern into the pixels array
       {
           pixels[length++] = font[index][j];
       }
       pixels[length++] = 0x00;
       text++;
   }
   if (length == 0)			// check whether there is any text to display
       return HAL_OK;
   if (OLED_Command(0xB0 | page) != HAL_OK)			// selects which page to display the text
       return HAL_ERROR;
   if (OLED_Command(0x00 | (column & 0x0F)) != HAL_OK)		// sets the lower 4 bits of the starting column address
       return HAL_ERROR;
   if (OLED_Command(0x10 | (column >> 4)) != HAL_OK)		// sets the higher bits of the starting column address
       return HAL_ERROR;
   return OLED_Data(pixels, length);
}

// 8. DISPLAY DRONE STATUS
HAL_StatusTypeDef OLED_ShowStatus(uint8_t mode,uint8_t energy,
                                  uint8_t last,uint8_t shot)
{
   char line[24];
   // Clear previous screen contents
   if (OLED_Clear() != HAL_OK)
       return HAL_ERROR;
   // STANDBY MODE: Display mode only
   if (mode == 0)
   {
       return OLED_DrawString(0, 0, "MODE STANDBY");
   }
   // BATTLE MODE
   if (OLED_DrawString(0, 0, "MODE BATTLE") != HAL_OK)
       return HAL_ERROR;
   // Laser gun energy
   snprintf(line, sizeof(line),
            "ENERGY %u OF 10",
            (unsigned int)energy);
   if (OLED_DrawString(2, 0, line) != HAL_OK)
       return HAL_ERROR;
   // Display notification when laser fires
   if (shot == 1)
   {
       if (OLED_DrawString(3, 0, "SHOT FIRED") != HAL_OK)
           return HAL_ERROR;
   }
   // The Last of EE2028
   if (OLED_DrawString(5, 0, "LAST OF EE2028") != HAL_OK)
       return HAL_ERROR;
   if (last == 1)
   {
       if (OLED_DrawString(6, 0, "ACTIVE") != HAL_OK)
           return HAL_ERROR;
   }
   else
   {
       if (OLED_DrawString(6, 0, "INACTIVE") != HAL_OK)
           return HAL_ERROR;
   }
   return HAL_OK;
}

// 9. TURN OLED OFF WHEN DRONE DIES
HAL_StatusTypeDef OLED_Off(void)
{
   return OLED_Command(0xAE);
}


//initialise the STM32 I2C peripheral
HAL_StatusTypeDef OLED_I2C_Init(void)
{
   // Enable GPIOB and I2C1 clocks
   __HAL_RCC_GPIOB_CLK_ENABLE();		 // enable GPIO clock for port B, to configure PB8 and PB9
   __HAL_RCC_I2C1_CLK_ENABLE();			// enable the clock for the I2C1 peripheral (provides hardware logic for the I2C communication)

   GPIO_InitTypeDef GPIO_InitStruct = {0};
   // Configure PB8 (SCL) and PB9 (SDA)
   GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9;		//select PB8 (for SCL)and PB9 (for SDA) for configuration
   GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;				//alternate function open drain (pull the signal LOW but does not actively drive the signal HIGH)
   GPIO_InitStruct.Pull = GPIO_PULLUP;					// the bus needs to pull-up resistors to establish a HIGH logic level)
   GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
   GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;			// pin AF4 connects the pins to I2C1

   HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

   // Configure I2C1 peripheral
   hi2c_oled.Instance = I2C1;
   hi2c_oled.Init.Timing = 0x00702681;				// configures the I2C timing register
   hi2c_oled.Init.OwnAddress1 = 0;
   hi2c_oled.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;		// 7-bit addressing format

   //DISABLE UNECESSARY I2C features
   hi2c_oled.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
   hi2c_oled.Init.OwnAddress2 = 0;
   hi2c_oled.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
   hi2c_oled.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
   hi2c_oled.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

   /* Initialise I2C1 */
   return HAL_I2C_Init(&hi2c_oled);
   // initialise I2C1 and return the status
}

