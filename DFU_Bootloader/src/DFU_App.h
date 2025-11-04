/*
 * DFU_Platform.c
 *
 *  Created on: 2 jul. 2025
 *      Author: Thomas
 */

#ifndef SRC_DFU_APP_H_
#define SRC_DFU_APP_H_

#include "xusb_ch9.h"
#include "xusb_ch9_dfu.h"
#include "USB_DFU_Descriptors.h"

/************************** Constant Definitions *****************************/

typedef enum {
    DFU_STATE_APP_IDLE = 0,
    DFU_STATE_APP_DETACH = 1,
    DFU_STATE_IDLE = 2,
    DFU_STATE_DNLOAD_SYNC = 3,
    DFU_STATE_DNBUSY = 4,
    DFU_STATE_DNLOAD_IDLE = 5,
    DFU_STATE_MANIFEST_SYNC = 6,
    DFU_STATE_MANIFEST = 7,
    DFU_STATE_MANIFEST_WAIT_RESET = 8,
    DFU_STATE_UPLOAD_IDLE = 9,
    DFU_STATE_ERROR = 10
} dfu_state_t;

/* DFU Status codes */
typedef enum {
    DFU_STATUS_OK = 0x00,
    DFU_STATUS_ERROR_TARGET = 0x01,
    DFU_STATUS_ERROR_FILE = 0x02,
    DFU_STATUS_ERROR_WRITE = 0x03,
    DFU_STATUS_ERROR_ERASE = 0x04,
    DFU_STATUS_ERROR_CHECK_ERASED = 0x05,
    DFU_STATUS_ERROR_PROG = 0x06,
    DFU_STATUS_ERROR_VERIFY = 0x07,
    DFU_STATUS_ERROR_ADDRESS = 0x08,
    DFU_STATUS_ERROR_NOTDONE = 0x09,
    DFU_STATUS_ERROR_FIRMWARE = 0x0A,
    DFU_STATUS_ERROR_VENDOR = 0x0B,
    DFU_STATUS_ERROR_USBR = 0x0C,
    DFU_STATUS_ERROR_POR = 0x0D,
    DFU_STATUS_ERROR_UNKNOWN = 0x0E,
    DFU_STATUS_ERROR_STALLEDPKT = 0x0F
} dfu_status_t;

/**************************** Type Definitions *******************************/


u32 DFU_InitApplication(struct dfu_alt_memoryTarget ** InterfaceObjectlist);

u32 DFU_App_initUSB(u16 IntcDeviceId, u16 UsbDeviceId, u16 UsbIntrId);
u32 DFU_RunApplication();

u32 DFU_Reenumerate(struct dfu_context_struct *DFU);

/**
 * Function to assert errors on the DFU state machine. Will override other error states. For use in manifest or memory read/write functions
 * @param dfu_context
 * @param status
 * @param iString
 */
void DFU_assert_error(struct dfu_context_struct* dfu_context, dfu_status_t status, u8 vendor_error_stringIndex);



#endif /* SRC_DFU_PLATFORM_C_ */
