// DISCLAIMER: This code was generated using GitHub Copilot model.
// The code was inspected, tested, and may have been rewritten in certain areas.
// No warranty given. This code is provided under a copyleft license due to AI-generated content.

#include "w25q256_qspi_driver.h"
#include "MemoryDevice_Initializers.h"
#include <stdlib.h>
#include "../memory_target.h"


// This is the wrapper for the actual EEPROM, the

static u32 qpsi_WriteWrapper(MemoryDevice *self, u32 Offset, u32 Length, const u8 *Buffer) {
	W25Q256_QSPI_DeviceContext *handle = (W25Q256_QSPI_DeviceContext *) self->DeviceHandle;

	u32 status = W25Q256_Write(handle, Offset, Length, Buffer);
	Xil_AssertNonvoid(status == XST_SUCCESS);
	return status;
}

static u32 qspi_ReadWrapper(MemoryDevice *self, u32 Offset, u32 Length, u8 *Buffer) {
	W25Q256_QSPI_DeviceContext *handle = (W25Q256_QSPI_DeviceContext *) self->DeviceHandle;

	u32 status = W25Q256_Read(handle, Offset, Length, Buffer);
	Xil_AssertNonvoid(status == XST_SUCCESS);
	return status;
}

// for QSPI, this will
static u32 qspi_EraseWrapper(MemoryDevice *self, u32 Offset, u32 Length) {
	W25Q256_QSPI_DeviceContext *handle = (W25Q256_QSPI_DeviceContext *) self->DeviceHandle;
	u32 Result = W25Q256_Erase(handle, Offset, Length);

	return Result;
}

u32 w25q256_qspiflash_memoryDevice_Init(MemoryDevice *dev, XQspiPs *deviceHandle) {

	W25Q256_QSPI_DeviceContext *ctx = (W25Q256_QSPI_DeviceContext *) malloc(sizeof(W25Q256_QSPI_DeviceContext)); // reuse buffer for context if needed
	ctx->QspiHandle = deviceHandle;
	ctx->Is4ByteMode = 0;

	dev->DeviceHandle = (void*) ctx;
	dev->Read = qspi_ReadWrapper;
	dev->Write = qpsi_WriteWrapper;
	dev->Erase = qspi_EraseWrapper;
	dev->Flush = NULL;
	dev->Size = W25Q256_FLASH_SIZE;
    dev->Initialized = 0;

    u32 Status;

	Status = XQspiPs_SetClkPrescaler(deviceHandle, XQSPIPS_CLK_PRESCALE_8);
	if (Status != XST_SUCCESS) {
		return Status;
	}


	u32 Options = XQSPIPS_MANUAL_START_OPTION; //| /* Manual start mode */
//	Options |= XQSPIPS_FORCE_SSELECT_OPTION; /* Force slave select */
//	Options |= XQSPIPS_HOLD_B_DRIVE_OPTION; /* Drive HOLD_B signal */

	Status = XQspiPs_SetOptions(deviceHandle, Options);
	if (Status != XST_SUCCESS) {
		return Status;
	}


	XQspiPs_SetSlaveSelect(deviceHandle);

	Status = W25Q256_Init(ctx);

	if (Status != XST_SUCCESS) {
		return Status;
	}
	dev->Initialized = 1;
	return Status;

//    return XST_SUCCESS;
}
