/*
 * File: w25q256_qspi_driver.h
 * Date: 2025-10-13 12:10:31 UTC
 *
 * DISCLAIMER: This code was generated using Claude (Anthropic AI).
 * Review and test thoroughly before use in production systems.
 */

#ifndef W25Q256_QSPI_DRIVER_H
#define W25Q256_QSPI_DRIVER_H

#include "xqspips.h"
#include "xstatus.h"

#include "../memory_target.h"


#define W25Q256_FLASH_SIZE  (32 * 1024 * 1024)// 32MB (256Mbit)


// Device Context
typedef struct {
    XQspiPs *QspiHandle;
    u8 Is4ByteMode;
} W25Q256_QSPI_DeviceContext;



// Function Prototypes
u32 W25Q256_Init(W25Q256_QSPI_DeviceContext *ctx);
u32 W25Q256_Read(W25Q256_QSPI_DeviceContext *ctx, u32 Offset, u32 Length, u8 *Buffer);
u32 W25Q256_Write(W25Q256_QSPI_DeviceContext *ctx, u32 Offset, u32 Length, const u8 *Buffer);
u32 W25Q256_Erase(W25Q256_QSPI_DeviceContext *ctx, u32 Offset, u32 Length);




#endif // W25Q256_QSPI_DRIVER_H
