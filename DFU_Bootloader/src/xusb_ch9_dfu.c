
/***************************** Include Files *********************************/
#include "xusb_ch9_dfu.h"
#include "xparameters.h"		/* XPAR parameters */
#include "xusbps.h"
#include "USB_DFU_Descriptors.h"

/************************** Constant Definitions *****************************/
#define LOG_LEVEL LEVEL_WARNING
#define DISPLAY_FUNC    0
#define DISPLAY_FILE    0
#define DISPLAY_LINE    0
#define DISPLAY_BORDER  0
#include "SEETHE.h"
/***************** Macros (Inline Functions) Definitions *********************/
#define WBVAL(x)   ((x) & 0xFF), (((x) >> 8) & 0xFF)
/**************************** Type Definitions *******************************/
#define XUSBPS_BULKIN_EP			0x80
#define XUSBPS_BULKOUT_EP			0x00

#define XUSBPS_EP1_OUT (1 | XUSBPS_BULKOUT_EP)
#define XUSBPS_EP1_IN ( 1 | XUSBPS_BULKIN_EP)

/************************** Function Prototypes ******************************/

/************************** Variable Definitions *****************************/

/*
 * Device Descriptors
 */

extern XUSBPS_STD_DEV_DESC deviceDesc[];
extern XUSBPS_STD_CFG_DESC dfu_cfg_desc;
extern XUSBPS_BOS_DESC bosDesc;
/*
 * DFU String Descriptors
 */


/*****************************************************************************/
/**
*
* This function returns the device descriptor for the device.
*
* @param	InstancePtr is a pointer to the Usb_DevData instance.
* @param	BufPtr is pointer to the buffer that is to be filled
*			with the descriptor.
* @param	BufLen is the size of the provided buffer.
*
* @return	Length of the descriptor in the buffer on success.
*			0 on error.
*
******************************************************************************/
u32 Usb_Ch9SetupDevDescReply(XUsbPs *InstancePtr,
		u8 *BufPtr, u32 BufLen)
{
	log_debug("Requested Ch9SetupDevDesc");
	u8 Index;
//	s32 Status;

	Index = 0;

	/* Check buffer pointer is there and buffer is big enough. */
	if (!BufPtr)
		return 0;

	if (BufLen < sizeof(XUSBPS_STD_DEV_DESC))
		return 0;

	memcpy(BufPtr, &deviceDesc[Index], sizeof(XUSBPS_STD_DEV_DESC));

	return sizeof(XUSBPS_STD_DEV_DESC);
}


/*****************************************************************************/
/**
*
* This function returns the configuration descriptor for the device.
*
* @param	InstancePtr is a pointer to the Usb_DevData instance.
* @param	BufPtr is the pointer to the buffer that is to be filled with
*			the descriptor.
* @param	BufLen is the size of the provided buffer.
*
* @return	Length of the descriptor in the buffer on success.
*			0 on error.
*
******************************************************************************/
u32 Usb_Ch9SetupCfgDescReply(XUsbPs *InstancePtr,
		u8 *BufPtr, u32 BufLen)
{
	log_debug("Requested Ch9SetupCfgDesc");
	/* Check buffer pointer is OK and buffer is big enough. */
	if (!BufPtr)
		return 0;


//	s32 Status;
	u8 *config;
//	u32 CfgDescLen;
	u32 writeLength;
	u32 DataLength = 0;


	USBCH9_DATA *ch9_ptr =	(USBCH9_DATA *)InstancePtr->data_ptr;
	struct dfu_context_struct *DFU = (struct dfu_context_struct *)(ch9_ptr->data_ptr);

	//start copying after the config descriptor. Will be written last for total length
	DataLength = sizeof(XUSBPS_STD_CFG_DESC);

	// iterate over interfaces until null terminator is found
    for (struct dfu_alt_memoryTarget **ptr = DFU->AltInterfaceObjectList; *ptr != NULL; ++ptr) {

    	log_debug("appending CFG DESC for %s", (*ptr)->interfaceStringDescription);

    	XUSBPS_STD_IF_DESC * ifPtr = &((*ptr)->inferfaceDescriptor);
    	config = (u8 *) ifPtr;

    	writeLength = sizeof(XUSBPS_STD_IF_DESC);
    	memcpy(BufPtr + DataLength, config, writeLength);
    	DataLength += writeLength;

    	XUSBPS_DFU_FUNC_DESC * DFUfuncDesc = &((*ptr)->functionalDescriptor);
    	config = (u8 *) DFUfuncDesc;
    	writeLength = sizeof(XUSBPS_DFU_FUNC_DESC);
    	memcpy(BufPtr+DataLength, config, writeLength);
    	DataLength += writeLength;

    }

	// write the CFG at beginning last after the total length is calculated
	dfu_cfg_desc.wTotalLength = DataLength;
	config = (u8 *)&dfu_cfg_desc;
	writeLength  = sizeof(XUSBPS_STD_CFG_DESC);
	memcpy(BufPtr, config, writeLength);

	return DataLength;
}


/*****************************************************************************/
/**
*
* This function returns a string descriptor for the given index.
*
* @param	InstancePtr is a pointer to the Usb_DevData instance.
* @param	BufPtr is a  pointer to the buffer that is to be filled with
*			the descriptor.
* @param	BufLen is the size of the provided buffer.
* @param	Index is the index of the string for which the descriptor
*			is requested.
*
* @return	Length of the descriptor in the buffer on success.
*			0 on error.
*
******************************************************************************/
u32 Usb_Ch9SetupStrDescReply(XUsbPs *InstancePtr,
		u8 *BufPtr,	u32 BufLen, u8 Index)
{
	log_debug("Requested Ch9SetupStrDesc for index %d", Index);
	u32 i;
	char *String;
	u32 StringLen;
	u32 DescLen;
	u8 TmpBuf[128];
//	s32 Status;
//	u8 StrArray;
	USBCH9_DATA *ch9_ptr =	(USBCH9_DATA *)InstancePtr->data_ptr;

//	struct dfu_context_struct *DFU = (struct dfu_context_struct *)(ch9_ptr->data_ptr); // NOW UNUSED but left for furute reference



	XUSBPS_STD_STRING_DESC *StringDesc;

//	StrArray = 0;
	if (!BufPtr)
		return 0;



	StringDesc = (XUSBPS_STD_STRING_DESC *) TmpBuf;

	/* Index 0 is special as we can not represent the string required in
	 * the table above. Therefore we handle index 0 as a special case.
	 */
	if (0 == Index) {
		StringDesc->bLength = 4;
		StringDesc->bDescriptorType = 0x03;
		StringDesc->wLANGID[0] = 0x0409; // english only.
	}else{
		ch9_ptr->ch9_func.Usb_StringProvider(InstancePtr, Index, (u8 **)&String);

		StringLen = strlen(String);
		for (i = 0; i < StringLen; i++) {
			StringDesc->wLANGID[i] = (u16) String[i]; 		// Personal note: because wLANGID is 16 bit, the indexing goes by 2 bytes, due to the Zynq PS being Little ENDIAN, this is legal through a cast.
		}
		StringDesc->bLength = StringLen * 2 + 2; // +2 for bLength and bDescriptorType, STRLEN*2 for UTF16LE encoding
		StringDesc->bDescriptorType = 0x03;
	}

	DescLen = StringDesc->bLength;

	/* Check if the provided buffer is big enough to hold the descriptor. */
	if (DescLen > BufLen)
		return 0;

	memcpy(BufPtr, StringDesc, DescLen);

	return DescLen;
}


/*****************************************************************************/
/**
*
* This function returns the BOS descriptor for the device.
*
* @param	BufPtr is the pointer to the buffer that is to be filled with
*			the descriptor.
* @param	BufLen is the size of the provided buffer.
*
* @return	Length of the descriptor in the buffer on success.
*			0 on error.
*
******************************************************************************/
u32 Usb_Ch9SetupBosDescReply(u8 *BufPtr, u32 BufLen)
{
	log_debug("Requested Ch9SetupBosDesc");

	/* Check buffer pointer is OK and buffer is big enough. */
	if (!BufPtr)
		return 0;

	if (BufLen < sizeof(XUSBPS_STD_BOS_DESC))
		return 0;

	memcpy(BufPtr, &bosDesc, sizeof(XUSBPS_BOS_DESC));

	return sizeof(XUSBPS_BOS_DESC);
}


/****************************************************************************/
/**
* Changes State of Core to USB configured State.
*
* @param	InstancePtr is a pointer to the Usb_DevData instance.
* @param	Ctrl is a pointer to the Setup packet data.
*
* @return	XST_SUCCESS else XST_FAILURE
*
* @note		None.
*
*****************************************************************************/
s32 Usb_SetConfiguration(XUsbPs *InstancePtr, XUsbPs_SetupData *Ctrl)
{
	USBCH9_DATA *ch9_ptr =	(USBCH9_DATA *)InstancePtr->data_ptr;
	struct dfu_context_struct *DFU = (struct dfu_context_struct *)(ch9_ptr->data_ptr);

	// Validate here
	if(Ctrl->bRequest != XUSBPS_REQ_SET_CONFIGURATION) return XST_FAILURE;

	u8 NewConfig = (u8)(Ctrl->wValue &0xFF);
	if(NewConfig != 1) return XST_FAILURE; //ONLY ONE CONFIG IN THIS APP

	DFU->current_configuration = NewConfig;

	return XST_SUCCESS;
}

s32 Usb_GetConfiguration(XUsbPs *InstancePtr, u8 * Reply)
{
	USBCH9_DATA *ch9_ptr =	(USBCH9_DATA *)InstancePtr->data_ptr;
	struct dfu_context_struct *DFU = (struct dfu_context_struct *)(ch9_ptr->data_ptr);

	*((u8 *) &Reply[0]) = DFU->current_configuration;
	return XST_SUCCESS;
}

