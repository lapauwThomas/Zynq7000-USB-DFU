#ifndef MEMORY_DEVICE_INIT_H
#define MEMORY_DEVICE_INIT_H

#include "eeprom_24lc04.h"

#include "xqspips.h"
#include "../memory_target.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Creates a RAM-backed virtual memory device.
 *
 * @param dev        Pointer to the MemoryDevice struct to initialize.
 * @param buffer     Pointer to the memory buffer to use.
 * @param size       Size of the buffer in bytes.
 * @param blockSize  Block size in bytes, or 0xFFFFFFFF if unrestricted.
 *
 * @return XST_SUCCESS if successful, or XST_INVALID_PARAM on error.
 */
u32 virtual_memoryDevice_Init(MemoryDevice *dev, u8 *buffer, u32 size);

u32 eeprom_memoryDevice_Init(MemoryDevice *dev, I2C_device *deviceHandle);

u32 w25q256_qspiflash_memoryDevice_Init(MemoryDevice *dev, XQspiPs *QspiInstancePtr);

#ifdef __cplusplus
}
#endif

#endif // MEMORY_DEVICE_INIT_H
