/*
 * memory_target.c
 *
 *  Created on: 14 okt. 2025
 *      Author: Thomas
 */
#include "memory_target.h"
#include "xstatus.h"



/**
 * Validate that the operation stays within partition boundaries
 *
 * @param target Pointer to the memory target
 * @param offset Offset within the partition
 * @param length Length of the operation
 * @return XStatus (XST_SUCCESS if valid)
 */
static u32 MemoryTarget_ValidateBoundaries(const MemoryTarget *target, u32 offset, u32 length)
{
    if (!target || !target->Initialized) {
        return XST_DEVICE_NOT_FOUND;
    }

    // Check for overflow
    if (offset > target->PartitionSize) {
        return XST_FLASH_ADDRESS_ERROR;
    }

    if ((offset + length) > target->PartitionSize) {
        return XST_BUFFER_TOO_SMALL;
    }

    return XST_SUCCESS;
}

/**
 * Read from memory target with partition boundary checking
 *
 * @param self Pointer to the memory target
 * @param Offset Offset within the partition (not device offset)
 * @param Length Pointer to length - input: requested, output: actual
 * @param Buffer Buffer to read data into
 * @return XStatus (XST_SUCCESS on success)
 */
static u32 MemoryTarget_Read(MemoryTarget *self, u32 Offset, u32 Length, u8 *Buffer)
{
    if (!self || !Buffer) {
        return XST_INVALID_PARAM;
    }

    if (!self->Initialized || !self->memoryDevice || !self->memoryDevice->Initialized) {
        return XST_DEVICE_NOT_FOUND;
    }

    // Validate boundaries
    XStatus status = MemoryTarget_ValidateBoundaries(self, Offset, Length);
    if (status != XST_SUCCESS) {
        return status;
    }

    // Calculate actual device offset
    u32 deviceOffset = self->PartitionOffset + Offset;

    // Perform the read operation on the underlying device
    if (self->memoryDevice->Read) {
        return self->memoryDevice->Read(self->memoryDevice, deviceOffset, Length, Buffer);
    }

    return XST_FAILURE;
}

/**
 * Write to memory target with partition boundary checking
 *
 * @param self Pointer to the memory target
 * @param Offset Offset within the partition (not device offset)
 * @param Length Pointer to length - input: requested, output: actual
 * @param Buffer Buffer containing data to write
 * @return XStatus (XST_SUCCESS on success)
 */
static u32 MemoryTarget_Write(MemoryTarget *self, u32 Offset, u32 Length, const u8 *Buffer)
{
    if (!self  || !Buffer) {
        return XST_INVALID_PARAM;
    }

    if (!self->Initialized || !self->memoryDevice || !self->memoryDevice->Initialized) {
        return XST_DEVICE_NOT_FOUND;
    }

    // Validate boundaries
    XStatus status = MemoryTarget_ValidateBoundaries(self, Offset, Length);
    if (status != XST_SUCCESS) {
        return status;
    }

    // Calculate actual device offset
    u32 deviceOffset = self->PartitionOffset + Offset;

    // Perform the write operation on the underlying device
    if (self->memoryDevice->Write) {
        status = self->memoryDevice->Write(self->memoryDevice, deviceOffset, Length, Buffer);

        // Flush after write if flush function is available
        if (status == XST_SUCCESS && self->memoryDevice->Flush) {
            XStatus flushStatus = self->memoryDevice->Flush(self->memoryDevice);
            if (flushStatus != XST_SUCCESS) {
                // Log flush error but don't override successful write
                // You might want to handle this differently based on your requirements
                // Return the flush error if write was successful but flush failed
                return flushStatus;
            }
        }

        return status;
    }

    return XST_DEVICE_NOT_FOUND;
}

/**
 * Initialize a memory target with partition boundaries
 *
 * @param target Pointer to the memory target structure
 * @param device Pointer to the underlying memory device
 * @param partitionOffset Offset within device where partition starts
 * @param partitionSize Size of the partition in bytes
 * @return XStatus (XST_SUCCESS on success)
 */
XStatus MemoryTarget_Init(MemoryTarget *target, MemoryDevice *device, u32 partitionOffset, u32 partitionSize)
{
    if (!target || !device) {
        return XST_INVALID_PARAM;
    }

    if (!device->Initialized) {
        return XST_DEVICE_NOT_FOUND;
    }

    // Validate partition boundaries against device size
    if (partitionOffset >= device->Size ||  (partitionOffset + partitionSize) > device->Size) {
        return XST_FLASH_ADDRESS_ERROR;
    }


    target->memoryDevice = device;
    target->PartitionOffset = partitionOffset;
    target->PartitionSize = partitionSize;
    target->Read = MemoryTarget_Read;
    target->Write = MemoryTarget_Write;
    target->Initialized = 1;

    return XST_SUCCESS;
}
