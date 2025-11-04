/*
 * USB_DFU_Descriptors.h
 *
 *  Created on: 7 okt. 2025
 *      Author: Thomas
 */

#ifndef SRC_USB_DFU_DESCRIPTORS_H_
#define SRC_USB_DFU_DESCRIPTORS_H_

#include <xil_types.h>
#include <xusbps.h>

#include "memory_target.h"
#include "xusb_ch9.h"
#include "xusb_ch9_dfu.h"

#define IFACE_STR_MASK 0xF0 // Mask for the dynamic strings
#define DFU_ERROR_VENDOR_STRING_MASK 0xA0 // Mask for the dynamic strings

#define USB_STR_IDX_MFG 0x01
#define USB_STR_IDX_PROD 0x02
#define USB_STR_IDX_SERIAL 0x03


extern const char * const USB_stringlist[];
extern const size_t USB_stringlist_size;
extern char USB_CustomSerialString[126];


typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u8 bmAttributes;
	u16 wDetachTimeOut;
	u16 wTransferSize;
	u16 bcdDFUVersion;
} attribute(XUSBPS_DFU_FUNC_DESC);


struct dfu_context_struct; //forward declaration

struct dfu_alt_memoryTarget{
	XUSBPS_STD_IF_DESC inferfaceDescriptor;
	XUSBPS_DFU_FUNC_DESC functionalDescriptor;
	u8 interfaceStringDescription[64];
	MemoryTarget * memoryDeviceInstance;
	u32 (*ManifestationFunction)(struct dfu_context_struct* dfu_context);
	u32 (*PreBlockWriteHook)(struct dfu_alt_memoryTarget * dfu_interface, u8 * blockBuffer, u32 Length, u32 BlockIndex);
	u32 (*DetachHandler)(struct dfu_context_struct* dfu_context);
	u8 ManifestationPending;
	u32 current_polling_delay;
	u32 default_polling_delay;
};


struct dfu_context_struct {
	XUsbPs *InstancePtr;
	u8 curr_state;
	u8 next_state;
	u8 status;
	u8 status_istring;
	struct dfu_alt_memoryTarget * current_inf;	/* current interface */
	u8 xfer_ongoing;

	u8 current_configuration;
	u32 block_size;
	u16 pending_block_num;
	struct dfu_alt_memoryTarget ** AltInterfaceObjectList;
	u8 numAltInterfaces;
};




// Bit definitions
#define DFU_ATTR_CAN_DOWNLOAD           (1 << 0)
#define DFU_ATTR_CAN_UPLOAD             (1 << 1)
#define DFU_ATTR_MANIFEST_TOLERANT     (1 << 2)
#define DFU_ATTR_WILL_DETACH           (1 << 3)



#define DFU_IF_HAS_DOWNLOAD(attr)         ((attr) & DFU_ATTR_CAN_DOWNLOAD)
#define DFU_IF_HAS_UPLOAD(attr)           ((attr) & DFU_ATTR_CAN_UPLOAD)
#define DFU_IF_IS_TOLERANT(attr)          ((attr) & DFU_ATTR_MANIFEST_TOLERANT)
#define DFU_IF_WILL_DETACH(attr)          ((attr) & DFU_ATTR_WILL_DETACH)


#endif /* SRC_USB_DFU_DESCRIPTORS_H_ */
