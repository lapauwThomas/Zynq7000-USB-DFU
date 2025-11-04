

#ifndef XUSB_CH9_H
#define XUSB_CH9_H

#ifdef __cplusplus
extern "C" {
#endif

/***************************** Include Files *********************************/
#include "xusbps.h"
#include "xil_types.h"
#include "xstatus.h"
#include "xil_printf.h"

#ifdef CH9_DEBUG
#include <stdio.h>
#define printf	xil_printf
#endif

#define attribute(attr) __attribute__((__packed__)) attr

/************************** Constant Definitions *****************************/

/************************** TypeDef Definitions *****************************/
/*
 * Standard USB structures as per 2.0 specification
 */

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u16 bcdUSB;
	u8 bDeviceClass;
	u8 bDeviceSubClass;
	u8 bDeviceProtocol;
	u8 bMaxPacketSize0;
	u16 idVendor;
	u16 idProduct;
	u16 bcdDevice;
	u8 iManufacturer;
	u8 iProduct;
	u8 iSerialNumber;
	u8 bNumConfigurations;
}attribute(XUSBPS_STD_DEV_DESC);

typedef struct {
	u8 bLength;
	u8 bType;
	u16 wTotalLength;
	u8 bNumberInterfaces;
	u8 bConfigValue;
	u8 bIConfigString;
	u8 bAttributes;
	u8 bMaxPower;
}attribute(XUSBPS_STD_CFG_DESC);

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u8 bInterfaceNumber;
	u8 bAlternateSetting;
	u8 bNumEndPoints;
	u8 bInterfaceClass;
	u8 bInterfaceSubClass;
	u8 bInterfaceProtocol;
	u8 iInterface;
}attribute(XUSBPS_STD_IF_DESC);

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u8 bEndpointAddress;
	u8 bmAttributes;
	u8 bMaxPacketSizeL;
	u8 bMaxPacketSizeH;
	u8 bInterval;
}attribute(XUSBPS_STD_EP_DESC);

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u16 wLANGID[1];
}attribute(XUSBPS_STD_STRING_DESC);

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u16 wTotalLength;
	u8 bNumDeviceCaps;
}attribute(XUSBPS_STD_BOS_DESC);

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u8 bDevCapabiltyType;
	u32 bmAttributes;
}attribute(XUSBPS_STD_DEVICE_CAP_7BYTE);

typedef struct {
	u8 bLength;
	u8 bDescriptorType;
	u8 bDevCapabiltyType;
	u8 bmAttributes;
	u16 wSpeedsSupported;
	u8 bFunctionalitySupport;
	u8 bU1DevExitLat;
	u16 wU2DevExitLat;
}attribute(XUSBPS_STD_DEVICE_CAP_10BYTE);

typedef struct {
	XUSBPS_STD_BOS_DESC bos_desc;
	XUSBPS_STD_DEVICE_CAP_7BYTE dev_cap7;
	XUSBPS_STD_DEVICE_CAP_10BYTE dev_cap10;
}attribute(XUSBPS_BOS_DESC);

typedef struct {
	u32 (*Usb_Ch9SetupDevDescReply)(XUsbPs *, u8 *, u32);
	u32 (*Usb_Ch9SetupCfgDescReply)(XUsbPs *, u8 *, u32);
	u32 (*Usb_Ch9SetupBosDescReply)(u8 *, u32);
	u32 (*Usb_Ch9SetupStrDescReply)(XUsbPs *, u8 *, u32, u8);
	s32 (*Usb_SetConfiguration)(XUsbPs *, XUsbPs_SetupData *);
	s32 (*Usb_GetConfiguration)(XUsbPs *, u8 *ReplyBuf);
	void (*Usb_SetInterfaceHandler)(XUsbPs *, XUsbPs_SetupData *);
	void (*Usb_ClassReqDataHandler)(XUsbPs *, u8 EpNum);
	void (*Usb_ClassReq)(XUsbPs *, XUsbPs_SetupData *);
	u32 (*Usb_GetDescReply)(XUsbPs *, XUsbPs_SetupData *, u8 *);
	void (*Usb_StringProvider)(XUsbPs *, u8,  u8 **); // Usb handle, string index, pointer where the pointer to the char array will be placed.
}attribute(CH9FUNC_CONTAINER);

typedef struct {
	CH9FUNC_CONTAINER ch9_func;
	void * data_ptr;
}attribute(USBCH9_DATA);

/************************** Constant Definitions *****************************/
/**
 * @name Request types
 * @{
 */
#define XUSBPS_REQ_TYPE_MASK			0x60	/**< Mask for request opcode */

#define XUSBPS_CMD_STDREQ				0x00	/**< Standard Request */
#define XUSBPS_CMD_CLASSREQ				0x20	/**< Class Request */
#define XUSBPS_CMD_VENDREQ				0x40	/**< Vendor Request */

#define XUSBPS_REQ_REPLY_LEN			1024	/**< Max size of reply buffer. */

#define XUSBPS_ENDPOINT_NUMBER_MASK		0x0f
#define XUSBPS_ENDPOINT_DIR_MASK		0x80

#define XUSBPS_ENDPOINT_XFERTYPE_MASK	0x03
/* @} */

/**
 * @name Request Values
 * @{
 */
#define XUSBPS_REQ_GET_STATUS			0x00
#define XUSBPS_REQ_CLEAR_FEATURE		0x01
#define XUSBPS_REQ_SET_FEATURE			0x03
#define XUSBPS_REQ_SET_ADDRESS			0x05
#define XUSBPS_REQ_GET_DESCRIPTOR		0x06
#define XUSBPS_REQ_SET_DESCRIPTOR		0x07
#define XUSBPS_REQ_GET_CONFIGURATION	0x08
#define XUSBPS_REQ_SET_CONFIGURATION	0x09
#define XUSBPS_REQ_GET_INTERFACE		0x0a
#define XUSBPS_REQ_SET_INTERFACE		0x0b
#define XUSBPS_REQ_SYNC_FRAME			0x0c
#define XUSBPS_REQ_SET_SEL				0x30
#define XUSBPS_REQ_SET_ISOCH_DELAY		0x31
/* @} */

/**
 * @name Feature Selectors
 * @{
 */
#define XUSBPS_ENDPOINT_HALT			0x00
#define XUSBPS_DEVICE_REMOTE_WAKEUP		0x01
#define XUSBPS_TEST_MODE				0x02
#define XUSBPS_U1_ENABLE				0x30
#define XUSBPS_U2_ENABLE				0x31
#define XUSBPS_INTRF_FUNC_SUSPEND		0x00	/* function suspend */
/* @} */

/**
 * @name Descriptor Types
 * @{
 */
#define XUSBPS_TYPE_DEVICE_DESC				0x01
#define XUSBPS_TYPE_CONFIG_DESC				0x02
#define XUSBPS_TYPE_STRING_DESC				0x03
#define XUSBPS_TYPE_INTERFACE_DESC			0x04
#define XUSBPS_TYPE_ENDPOINT_CFG_DESC		0x05
#define XUSBPS_TYPE_DEVICE_QUALIFIER		0x06
#define OSD_TYPE_CONFIG_DESCR				0x07
#define XUSBPS_TYPE_INTERFACE_ASSOCIATION	0x0b
#define XUSBPS_TYPE_BOS_DESC				0x0F
#define XUSBPS_TYPE_HID_DESC				0x21	// Get descriptor: HID
#define XUSBPS_TYPE_REPORT_DESC				0x22	// Get descriptor:Report
#define XUSBPS_TYPE_DFUFUNC_DESC			0x21    /* DFU Functional Desc */
/* @} */

/**
 * @name Status type
 * @{
 */
#define XUSBPS_STATUS_MASK			0x03
#define XUSBPS_STATUS_DEVICE		0x00
#define XUSBPS_STATUS_INTERFACE		0x01
#define XUSBPS_STATUS_ENDPOINT		0x02
/* @} */

/**
 * @name EP Types
 * @{
 */
#define XUSBPS_EP_CONTROL			0
#define XUSBPS_EP_ISOCHRONOUS		1
#define XUSBPS_EP_BULK				2
#define XUSBPS_EP_INTERRUPT			3
/* @} */

/**
 * @name Device Classes
 * @{
 */
#define XUSBPS_CLASS_AUDIO			0x01
#define XUSBPS_CLASS_HID			0x03
#define XUSBPS_CLASS_STORAGE		0x08
#define XUSBPS_CLASS_MISC			0xEF
#define XUSBPS_CLASS_DFU			0xFE
#define XUSBPS_CLASS_VENDOR			0xFF
/* @} */

/***************** Macros (Inline Functions) Definitions *********************/

/************************** Function Prototypes ******************************/
void Ch9Handler(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData);

#ifdef __cplusplus
}
#endif

#endif /* XUSB_CH9_H */
