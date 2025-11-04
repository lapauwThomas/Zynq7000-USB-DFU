// DISCLAIMER: This code was generated using GitHub Copilot model.
// The code was inspected, tested, and may have been rewritten in certain areas.
// No warranty given. This code is provided under a copyleft license due to AI-generated content.
#ifndef EEPROM_24LC04_H
#define EEPROM_24LC04_H

#include "../platform.h"

#define EEPROM_24LC04_PAGE_SIZE 16
#define EEPROM_24LC04_SIZE      512

typedef struct {
	I2C_device i2c_deviceHandle;
	uint16_t   page; // can be used to track page for advanced operations
} EEPROM_24LC04_Handle;

int Eeprom24LC04_Write(EEPROM_24LC04_Handle *dev, uint16_t mem_addr, const uint8_t *data, uint16_t len);
int Eeprom24LC04_Read(EEPROM_24LC04_Handle *dev, uint16_t mem_addr, uint8_t *data, uint16_t len) ;
int Eeprom24lc04_Erase(EEPROM_24LC04_Handle *dev, uint32_t Offset, uint32_t Length) ;

void Eeprom24LC04_Init(EEPROM_24LC04_Handle *dev, XIicPs *iic, uint8_t address);

#endif // EEPROM_24LC04_H
