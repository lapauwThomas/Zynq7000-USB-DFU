#include <string.h> // for memcpy, memset
#include <stdlib.h>
#include <xil_types.h>

#include "../memory_target.h"


typedef struct {
    u8 *Buffer;
} VirtualMemoryContext;

static u32 VirtualMemory_Read(MemoryDevice *dev, u32 Offset, u32 Length, u8 *Buffer) {
    VirtualMemoryContext *ctx = (VirtualMemoryContext *)dev->DeviceHandle;

    if (!dev || !ctx|| !dev->Initialized || (Offset+Length) > dev->Size) {

        return XST_FAILURE;
    }

    memcpy(Buffer, &ctx->Buffer[Offset], Length);

    return XST_SUCCESS;
}

static u32 VirtualMemory_Write(MemoryDevice *dev, u32 Offset, u32 Length, const u8 *Buffer) {
    VirtualMemoryContext *ctx = (VirtualMemoryContext *)dev->DeviceHandle;

    if (!dev || !ctx|| !dev->Initialized || (Offset+Length) > dev->Size) {
        return XST_FAILURE;
    }


    memcpy(&ctx->Buffer[Offset], Buffer, Length);


    return XST_SUCCESS;
}

static u32 VirtualMemory_Erase(MemoryDevice *dev, u32 Offset, u32 Length) {
    VirtualMemoryContext *ctx = (VirtualMemoryContext *)dev->DeviceHandle;

    if (!dev || !ctx|| !dev->Initialized || (Offset+Length) > dev->Size) {
        return XST_FAILURE;
    }


    memset(&ctx->Buffer[Offset], 0x00, Length);

    return XST_SUCCESS;
}

u32 virtual_memoryDevice_Init(MemoryDevice *dev, u8 *buffer, u32 size) {
    if (!dev || !buffer || size == 0) {
        return XST_INVALID_PARAM;
    }

    // We work under the assumption to never deallocate the context. Lives till reset.
    VirtualMemoryContext *ctx = (VirtualMemoryContext *)malloc(sizeof(VirtualMemoryContext)); // reuse buffer for context if needed
    ctx->Buffer = buffer;

    dev->DeviceHandle = ctx;
    dev->Read = VirtualMemory_Read;
    dev->Write = VirtualMemory_Write;
    dev->Erase = VirtualMemory_Erase;
    dev->Flush = NULL;
    dev->Initialized = 1;
    dev->Size = size;

    return XST_SUCCESS;
}
