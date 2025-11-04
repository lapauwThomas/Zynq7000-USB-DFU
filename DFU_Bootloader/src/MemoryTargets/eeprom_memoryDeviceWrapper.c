// DISCLAIMER: This code was generated using GitHub Copilot model.
// The code was inspected, tested, and may have been rewritten in certain areas.
// No warranty given. This code is provided under a copyleft license due to AI-generated content.

#include "eeprom_24lc04.h"
#include "MemoryDevice_Initializers.h"
#include <stdlib.h>
#include "../memory_target.h"

// This is the HAL wrapper for the actual EEPROM functions, the dispatching between the (void*) context and the actual function calls is done here.


static u32 eeprom_WriteWrapper(MemoryDevice *self, u32 Offset, u32 Length, const u8 *Buffer){
	EEPROM_24LC04_Handle *handle = (EEPROM_24LC04_Handle *)self->DeviceHandle;

	u32 status =  Eeprom24LC04_Write(handle,  Offset, Buffer, Length);

	return status;
}

static u32 eeprom_ReadWrapper(MemoryDevice *self, u32 Offset, u32 Length, u8 *Buffer){
	EEPROM_24LC04_Handle *handle = (EEPROM_24LC04_Handle *)self->DeviceHandle;

	u32 status =   Eeprom24LC04_Read(handle,  Offset, Buffer, Length);

	return status;
}


static u32 eeprom_EraseWrapper(MemoryDevice *self, uint32_t Offset, uint32_t Length){
	EEPROM_24LC04_Handle *handle = (EEPROM_24LC04_Handle *)self->DeviceHandle;
	return Eeprom24lc04_Erase(handle,  Offset, Length);
}


u32 eeprom_memoryDevice_Init(MemoryDevice *dev, I2C_device *deviceHandle) {

	EEPROM_24LC04_Handle *ctx = (EEPROM_24LC04_Handle *)malloc(sizeof(EEPROM_24LC04_Handle)); // reuse buffer for context if needed
	ctx->i2c_deviceHandle = *deviceHandle;
	ctx->page = 0;

    dev->DeviceHandle    = (void*)ctx;
    dev->Read       = eeprom_ReadWrapper;
    dev->Write      = eeprom_WriteWrapper;
    dev->Erase      = eeprom_EraseWrapper;
    dev->Flush      = NULL;
    dev->Size		= EEPROM_24LC04_SIZE;
    dev->Initialized = 1;
    return XST_SUCCESS;
}
