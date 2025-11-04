#ifndef MEMORY_DEVICE_H
#define MEMORY_DEVICE_H

#include "xil_types.h"
#include "xstatus.h"
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

//forward declaration
struct _MemoryDevice;
typedef struct _MemoryDevice MemoryDevice;
struct _MemoryTarget;
typedef struct _MemoryTarget MemoryTarget;

struct _MemoryTarget{
    MemoryDevice *memoryDevice;  // Pointer to device-specific context
    // Optional function pointers (can be NULL if unsupported)
    u32 (*Read)(MemoryTarget *self, u32 Offset, u32 Length, u8 *Buffer);
    u32 (*Write)(MemoryTarget *self, u32 Offset, u32 Length, const u8 *Buffer);
    // Metadata
    u32 PartitionSize;     // Total size in bytes
    u8  Initialized;   // 1 if initialized, 0 otherwise
    u32 PartitionOffset; //
};


struct _MemoryDevice{
	void * DeviceHandle;
    u32 (*Read)(MemoryDevice *self, u32 Offset, u32 Length, u8 *Buffer);
    u32 (*Write)(MemoryDevice *self, u32 Offset, u32 Length, const u8 *Buffer);
    u32 (*Erase)(MemoryDevice *self, u32 Offset, u32 Length); // not used
    u32 (*Flush)(MemoryDevice *self); //called after every block
    u32 Size;
    u8 * Description; // optional pointer to string for logging. set null to ignore
    u8  Initialized;   // 1 if initialized, 0 otherwise
};

XStatus MemoryTarget_Init(MemoryTarget *target, MemoryDevice *device, u32 partitionOffset, u32 partitionSize);

#ifdef __cplusplus
}
#endif

#endif // MEMORY_DEVICE_H
