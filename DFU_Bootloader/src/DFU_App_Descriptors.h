#include "USB_DFU_Descriptors.h"
#include "xusb_ch9.h"



#ifndef DFU_APP_DESCRIPTORS_H
#define DFU_APP_DESCRIPTORS_H

#ifdef __cplusplus
extern "C" {
#endif

#define USB_VID 0x03FD
#define USB_PID 0x0500



#define DFU_MAX_TRANSFER	4096 // this is the block size per transfer. Will allocate buffers.

const char * const USB_stringlist[] = {
		"INVALID STRING", //INDEX ZERO --> WLANGID has separate case - This is used as fallback string - included for easy indexing.
		"XILINX INC", //USB_STR_IDX_MFG
		"DFU Bootloader", //USB_STR_IDX_PROD
		"DEFAULT_SERIAL", //USB_STR_IDX_SERIAL  included here for indexing reasons. Configure USB_CustomSerialString to apply custom serial
		// Additional strings can be added here.

};

const size_t USB_stringlist_size = sizeof(USB_stringlist) / sizeof(USB_stringlist[0]);


//USB_STR_IDX_SERIAL Separate non const case, so Serial can be set dynamically
char USB_CustomSerialString[126] = "CUSTOM_SERIAL";


XUSBPS_STD_DEV_DESC __attribute__ ((aligned(16))) deviceDesc[] = {
    {
        .bLength = sizeof(XUSBPS_STD_DEV_DESC),
        .bDescriptorType = XUSBPS_TYPE_DEVICE_DESC,
        .bcdUSB = 0x0200,
        .bDeviceClass = 0x00,
        .bDeviceSubClass = 0x00,
        .bDeviceProtocol = 0x00,
        .bMaxPacketSize0 = 0x40,
        .idVendor = USB_VID,
        .idProduct = USB_PID,
        .bcdDevice = 0x0100,
        .iManufacturer = USB_STR_IDX_MFG,
        .iProduct = USB_STR_IDX_PROD,
        .iSerialNumber = USB_STR_IDX_SERIAL,
        .bNumConfigurations = 0x01
    }
};

XUSBPS_STD_CFG_DESC __attribute__ ((aligned(16))) dfu_cfg_desc = {
    .bLength = sizeof(XUSBPS_STD_CFG_DESC),
    .bType = XUSBPS_TYPE_CONFIG_DESC,
    .wTotalLength = sizeof(XUSBPS_STD_CFG_DESC),
    .bNumberInterfaces = 0x01,
    .bConfigValue = 0x01,
    .bIConfigString = 0x00,
    .bAttributes = 0xc0,
    .bMaxPower = 0x00
};

XUSBPS_BOS_DESC __attribute__ ((aligned(16))) bosDesc = {
    // BOS descriptor
    {
        .bLength = sizeof(XUSBPS_STD_BOS_DESC),
        .bDescriptorType = XUSBPS_TYPE_BOS_DESC,
        .wTotalLength = sizeof(XUSBPS_BOS_DESC),
        .bNumDeviceCaps = 0x02
    },
    {
        .bLength = sizeof(XUSBPS_STD_DEVICE_CAP_7BYTE),
        .bDescriptorType = 0x10,
        .bDevCapabiltyType = 0x02,
        .bmAttributes = 0x00
    }
};


// both up and download supported
XUSBPS_DFU_FUNC_DESC __attribute__ ((aligned(16))) dfu_functionalDescriptor0 = {
    .bLength = sizeof(XUSBPS_DFU_FUNC_DESC),
    .bDescriptorType = XUSBPS_TYPE_DFUFUNC_DESC,
    .bmAttributes = DFU_ATTR_CAN_DOWNLOAD | DFU_ATTR_CAN_UPLOAD | DFU_ATTR_MANIFEST_TOLERANT | DFU_ATTR_WILL_DETACH,
    .wDetachTimeOut = (u16)8192,
    .wTransferSize = (u16)DFU_MAX_TRANSFER,
    .bcdDFUVersion = (u16)0x0110
};

// no download since it is read_only
XUSBPS_DFU_FUNC_DESC __attribute__ ((aligned(16))) dfu_functionalDescriptor1 = {
    .bLength = sizeof(XUSBPS_DFU_FUNC_DESC),
    .bDescriptorType = XUSBPS_TYPE_DFUFUNC_DESC,
    .bmAttributes = DFU_ATTR_CAN_UPLOAD | DFU_ATTR_MANIFEST_TOLERANT | DFU_ATTR_WILL_DETACH,
    .wDetachTimeOut = (u16)8192,
    .wTransferSize = (u16)DFU_MAX_TRANSFER,
    .bcdDFUVersion = (u16)0x0110
};

// only download, no upload. To illustrate application download prevention.
XUSBPS_DFU_FUNC_DESC __attribute__ ((aligned(16))) dfu_functionalDescriptor2 = {
    .bLength = sizeof(XUSBPS_DFU_FUNC_DESC),
    .bDescriptorType = XUSBPS_TYPE_DFUFUNC_DESC,
    .bmAttributes = DFU_ATTR_CAN_DOWNLOAD | DFU_ATTR_MANIFEST_TOLERANT | DFU_ATTR_WILL_DETACH,
    .wDetachTimeOut = (u16)8192,
    .wTransferSize = (u16)DFU_MAX_TRANSFER,
    .bcdDFUVersion = (u16)0x0110
};


// this one is the base alt descriptor. Needs to be declared once in principle. All dfu_alt_memoryTarget will derive from this and populate.
XUSBPS_STD_IF_DESC __attribute__ ((aligned(16))) iface_dfu_Alt_descriptor_base = {
    .bLength = sizeof(XUSBPS_STD_IF_DESC),
    .bDescriptorType = XUSBPS_TYPE_INTERFACE_DESC,
    .bInterfaceNumber = 0x00,
    .bAlternateSetting = 0x00, //will be overwritten in the DFU_init to match interface index.
    .bNumEndPoints = 0x00,
    .bInterfaceClass = XUSBPS_CLASS_DFU,
    .bInterfaceSubClass = 0x01,
    .bInterfaceProtocol = 0x02,
    .iInterface = IFACE_STR_MASK //will be overwritten in the DFU_init to match interface index.
};



#ifdef __cplusplus
}
#endif

#endif /* DFU_APP_DESCRIPTORS_H */

