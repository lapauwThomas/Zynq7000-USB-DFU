/*
 * memoryTargets.h
 *
 *  Created on: 15 okt. 2025
 *      Author: Thomas
 */

#ifndef SRC_MEMORYTARGETDEFINITIONS_H_
#define SRC_MEMORYTARGETDEFINITIONS_H_

#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)



#define QSPI_SIZE 						0x1000000 //32MB

#define BOOTROM_STRIDE 					0x8000 // this also corresponds to a 32K block size of the QSPI - Things are easier this way, nice!
#define BLOCK_SIZE_32K 					0x8000

#define APP_OFFSET 						0 // for Xilinx BootROM to function offeset should be 32KB aligned (15LSBs should be 0)
#define APP_SIZE_32K_BLOCKS 			384

#define APP_SIZE 						(BLOCK_SIZE_32K * APP_SIZE_32K_BLOCKS) //


#define BOOTLOADER_SIZE_32K_BLOCKS 		128
#define BOOTLOADER_SIZE 				(BLOCK_SIZE_32K * BOOTLOADER_SIZE_32K_BLOCKS) //
#define BOOTLOADER_OFFSET 				(((QSPI_SIZE - BOOTLOADER_SIZE) >>15) <<15) // shifting should drop the 15LSB to align in a way that the partition fits at the end.

// MACRO to check if app size is sensible
#if APP_SIZE < (93804*2)
#error "APP partition too small"
#endif

// MACRO to check if app size is sensible
#if BOOTLOADER_SIZE < (93804*2)
#error "Bootloader partition too small"
#endif

// Some free sanity checking
#if (APP_OFFSET & 0x7FFF) != 0
#error "APP ADDRESS must be 32KB aligned (lower 15 bits must be zero)"
#endif

#if (BOOTLOADER_OFFSET & 0x7FFF) != 0
#error "Bootloader ADDRESS must be 32KB aligned (lower 15 bits must be zero)"
#endif

#if (((APP_OFFSET + APP_SIZE ) >= QSPI_SIZE) || ((APP_OFFSET + APP_SIZE ) > BOOTLOADER_OFFSET))
#error "APP partition too large or overlapping bootloader"
#endif

#if (QSPI_BOOTLOADER_OFFSET & 0x7FFF) != 0
#error "BOOT_ADDRESS must be 32KB aligned (lower 15 bits must be zero)"
#endif

#if ((QSPI_BOOTLOADER_OFFSET + QSPI_BOOTLOADER_SIZE ) > QSPI_SIZE) // checks, but considering the bootloader offset is dynamc, this tracks.
#error "Bootloader partition too large"
#endif


// One array with two partitions at different offset
#define VM_size 4*1024
u8 virtualMemoryBuffer[VM_size*2];



#endif /* SRC_MEMORYTARGETDEFINITIONS_H_ */
