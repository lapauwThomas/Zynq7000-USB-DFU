/***************************** Include Files *********************************/
#include "xusb_ch9.h"
#include "xil_cache.h"
#include "sleep.h"

/************************** Constant Definitions *****************************/
//#define CH9_DEBUG
/**************************** Type Definitions *******************************/

/***************** Macros (Inline Functions) Definitions *********************/

#define ALIGNMENT_CACHELINE __attribute__((aligned(32)))

/************************** Function Prototypes ******************************/
static void Usb_StdDevReq(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData);
static int XUsbPs_EpIsStalled(XUsbPs *InstancePtr, u8 EpNum, u8 Dir);

/************************** Variable Definitions *****************************/

/*****************************************************************************/
/**
 * This function handles a Setup Data packet from the host.
 *
 * @param	InstancePtr is a pointer to Usb_DevData instance of the controller.
 * @param	SetupData is the structure containing the setup request.
 *
 * @return	None.
 *
 * @note		None.
 *
 ******************************************************************************/
void Ch9Handler(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData) {

	USBCH9_DATA *ch9_ptr = (USBCH9_DATA *) InstancePtr->data_ptr;

#ifdef CH9_DEBUG
	printf("Handle setup packet\n");
#endif

	switch (SetupData->bmRequestType & XUSBPS_REQ_TYPE_MASK) {
	case XUSBPS_CMD_STDREQ:
#ifdef CH9_DEBUG
		printf("Handle std REQ\r\n");
#endif
		Usb_StdDevReq(InstancePtr, SetupData);
		break;

	case XUSBPS_CMD_CLASSREQ:
#ifdef CH9_DEBUG
		printf("Handle class REQ\r\n");
#endif
		ch9_ptr->ch9_func.Usb_ClassReq(InstancePtr, SetupData);
		break;

	case XUSBPS_CMD_VENDREQ:

#ifdef CH9_DEBUG
		printf("vendor request %x\n", SetupData->bRequest);
#endif
		break;

	default:
		/* Stall on Endpoint 0 */
#ifdef CH9_DEBUG
		printf("unknown class req, stalling at %s\n", __func__);
#endif
		XUsbPs_EpStall(InstancePtr, 0, XUSBPS_EP_DIRECTION_OUT)
		;
		break;
	}

}

/*****************************************************************************/
/**
 * This function handles a standard device request.
 *
 * @param	InstancePtr is a pointer to Usb_DevData instance of the controller.
 * @param	SetupData is a pointer to the data structure containing the
 *			setup request.
 *
 * @return	None.
 *
 * @note		None.
 *
 ******************************************************************************/
static void Usb_StdDevReq(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData) {
	static u8 Reply[XUSBPS_REQ_REPLY_LEN] ALIGNMENT_CACHELINE;
	static u8 TmpBuffer[10] ALIGNMENT_CACHELINE;

	s32 Status;
	u8 Error = 0;
	u32 ReplyLen;
	USBCH9_DATA *usb_data = (USBCH9_DATA *) InstancePtr->data_ptr;

	u8 EpNum = SetupData->wIndex & XUSBPS_ENDPOINT_NUMBER_MASK;
	/*
	 * Direction -- XUSBPS_EP_DIR_IN or XUSBPS_EP_DIR_OUT
	 */
	u8 Direction = !!(SetupData->wIndex & XUSBPS_ENDPOINT_DIR_MASK);

	/* Check that the requested reply length is not bigger than our reply
	 * buffer. This should never happen...
	 */
	if (SetupData->wLength > XUSBPS_REQ_REPLY_LEN) {
		return;
	}

#ifdef CH9_DEBUG
	printf("bmRequestType 0x%x\r\n", SetupData->bmRequestType);
	printf("bRequest 0x%x\r\n", SetupData->bRequest);
	printf("wValue 0x%x\r\n", SetupData->wValue);
	printf("wIndex 0x%x\r\n", SetupData->wIndex);
	printf("wLength 0x%x\r\n", SetupData->wLength);
#endif

	switch (SetupData->bRequest) {

	case XUSBPS_REQ_GET_STATUS:

		switch (SetupData->bmRequestType & XUSBPS_STATUS_MASK) {
		case XUSBPS_STATUS_DEVICE:
#ifdef CH9_DEBUG
			printf("GET STATUS DEVICE\r\n");
#endif

			/* It seems we do not have to worry about zeroing out
			 * the rest of the reply buffer even though we are only
			 * using the first two bytes.
			 */
			*((u16 *) &Reply[0]) = 0x0100; /* Self powered */
			break;

		case XUSBPS_STATUS_INTERFACE:
#ifdef CH9_DEBUG
			printf("GET STATUS INTERFACE\r\n");
#endif
			*((u16 *) &Reply[0]) = 0x0;
			break;

		case XUSBPS_STATUS_ENDPOINT:
#ifdef CH9_DEBUG
			printf("GET STATUS ENDPOINT\r\n");
#endif
			*((u16 *) &Reply[0]) = XUsbPs_EpIsStalled(InstancePtr, EpNum, Direction);
			break;

		default:
#ifdef CH9_DEBUG
			printf("unknown request for status %x\r\n",
					SetupData->bmRequestType);
#endif
			break;
		}

		XUsbPs_EpBufferSend(InstancePtr, 0, Reply, SetupData->wLength);
		break;

	case XUSBPS_REQ_SET_ADDRESS:

		/* With bit 24 set the address value is held in a shadow
		 * register until the status phase is acked. At which point it
		 * address value is written into the address register.
		 */
		XUsbPs_SetDeviceAddress(InstancePtr, SetupData->wValue);
#ifdef CH9_DEBUG
		printf("SET ADDRESS: %d\r\n", SetupData->wValue);
#endif

		XUsbPs_EpBufferSend(InstancePtr, 0, NULL, 0);
		break;

	case XUSBPS_REQ_GET_INTERFACE:
#ifdef CH9_DEBUG
		printf("GET INTERFACE %d/%d/%d\r\n",
				SetupData->wIndex, SetupData->wLength, 0);
#endif
		break;

	case XUSBPS_REQ_GET_DESCRIPTOR:
		/* Get descriptor type. */
		switch ((SetupData->wValue >> 8) & 0xff) {

		case XUSBPS_TYPE_DEVICE_DESC:
		case XUSBPS_TYPE_DEVICE_QUALIFIER:
			/*
			 * Set up the reply buffer with the device descriptor
			 * data.
			 */
			ReplyLen = usb_data->ch9_func.Usb_Ch9SetupDevDescReply(InstancePtr, Reply,
			XUSBPS_REQ_REPLY_LEN);

			ReplyLen = ReplyLen > SetupData->wLength ? SetupData->wLength : ReplyLen;
#ifdef CH9_DEBUG
			printf("GET DEV DESC %d/%d\r\n", ReplyLen,
					SetupData->wLength);
#endif
			if (((SetupData->wValue >> 8) & 0xff) ==
			XUSBPS_TYPE_DEVICE_QUALIFIER) {
				Reply[0] = (u8) ReplyLen;
				Reply[1] = (u8) 0x6;
				Reply[2] = (u8) 0x0;
				Reply[3] = (u8) 0x2;
				Reply[4] = (u8) 0xFF;
				Reply[5] = (u8) 0x00;
				Reply[6] = (u8) 0x0;
				Reply[7] = (u8) 0x10;
				Reply[8] = (u8) 0;
				Reply[9] = (u8) 0x0;
			}
			Status = XUsbPs_EpBufferSend(InstancePtr, 0, Reply, ReplyLen);
			if (XST_SUCCESS != Status) {
				/* Failure case needs to be handled */
				for (;;)
					;
			}
			break;

		case XUSBPS_TYPE_CONFIG_DESC:

			/* Set up the reply buffer with the configuration
			 * descriptor data.
			 */
			ReplyLen = usb_data->ch9_func.Usb_Ch9SetupCfgDescReply(InstancePtr, Reply,
			XUSBPS_REQ_REPLY_LEN);

#ifdef CH9_DEBUG
			printf("GET CONFIG DESC %d/%d\r\n", ReplyLen,
					SetupData->wLength);
#endif
			ReplyLen = ReplyLen > SetupData->wLength ? SetupData->wLength : ReplyLen;

			Status = XUsbPs_EpBufferSend(InstancePtr, 0, Reply, ReplyLen);
			if (XST_SUCCESS != Status) {
				/* Failure case needs to be handled */
				for (;;)
					;
			}
			break;

		case XUSBPS_TYPE_STRING_DESC:
			/* Set up the reply buffer with the configuration
			 * descriptor data.
			 */
			ReplyLen = usb_data->ch9_func.Usb_Ch9SetupStrDescReply(InstancePtr, Reply, 128, SetupData->wValue & 0xFF);

#ifdef CH9_DEBUG
			printf("GET STRING DESC %d/%d\r\n", ReplyLen,
					SetupData->wLength);
#endif
			ReplyLen = ReplyLen > SetupData->wLength ? SetupData->wLength : ReplyLen;

			Status = XUsbPs_EpBufferSend(InstancePtr, 0, Reply, ReplyLen);
			if (XST_SUCCESS != Status) {
				/* Failure case needs to be handled */
				for (;;)
					;
			}

			break;

		case XUSBPS_TYPE_BOS_DESC:
			/* Set up the reply buffer with the BOS descriptor
			 * data.
			 */
			ReplyLen = usb_data->ch9_func.Usb_Ch9SetupBosDescReply(Reply,
			XUSBPS_REQ_REPLY_LEN);

#ifdef CH9_DEBUG
			printf("GET BOS DESC %d/%d\r\n", ReplyLen,
					SetupData->wLength);
#endif

			ReplyLen = ReplyLen > SetupData->wLength ? SetupData->wLength : ReplyLen;

			Status = XUsbPs_EpBufferSend(InstancePtr, 0, Reply, ReplyLen);
			if (XST_SUCCESS != Status) {
				/* Failure case needs to be handled */
				for (;;)
					;
			}
			break;

		default:
			if (usb_data->ch9_func.Usb_GetDescReply) {
				/* send any class dependent descriptors */
				ReplyLen = usb_data->ch9_func.Usb_GetDescReply(InstancePtr, SetupData, Reply);
				if (ReplyLen == 0)
					Error = 1;
				else {
					Status = XUsbPs_EpBufferSend(InstancePtr, 0, Reply, ReplyLen);
					if (XST_SUCCESS != Status) {
						/* Failure case needs to be handled */
						for (;;)
							;
					}
				}
			} else {
				Error = 1;
			}
			break;
		}
		break;

	case XUSBPS_REQ_SET_CONFIGURATION:

#ifdef CH9_DEBUG
		printf("SET CONFIG\r\n");
#endif

		Status = usb_data->ch9_func.Usb_SetConfiguration(InstancePtr, SetupData);
		if (Status != XST_SUCCESS) {
			XUsbPs_EpStall(InstancePtr, 0, XUSBPS_EP_DIRECTION_OUT);
			break;
		}
		XUsbPs_EpBufferSend(InstancePtr, 0, NULL, 0);
		break;

	case XUSBPS_REQ_GET_CONFIGURATION:
#ifdef CH9_DEBUG
		printf("GET CONFIGURATION\r\n");
#endif

		/* When we run CV test suite application in Windows, need to
		 * add GET_CONFIGURATION command to pass test suite
		 */

		usb_data->ch9_func.Usb_GetConfiguration(InstancePtr, (u8 *) &Reply);
		Status = XUsbPs_EpBufferSend(InstancePtr, 0, Reply, SetupData->wLength);
		if (XST_SUCCESS != Status) {
			/* Failure case needs to be handled */
			return;
		}
		break;

	case XUSBPS_REQ_CLEAR_FEATURE:
#ifdef CH9_DEBUG
		printf("CLEAR FEATURE\r\n");
#endif
		switch (SetupData->bmRequestType & XUSBPS_STATUS_MASK) {
		case XUSBPS_STATUS_ENDPOINT:
			if (SetupData->wValue == XUSBPS_ENDPOINT_HALT)
				XUsbPs_EpUnStall(InstancePtr, EpNum, Direction)
			;
			break;

		case XUSBPS_STATUS_DEVICE:
			XUsbPs_EpBufferSend(InstancePtr, 0, NULL, 0);
			break;

		default:
			Error = 1;
			break;
		}
		break;

	case XUSBPS_REQ_SET_FEATURE:
#ifdef CH9_DEBUG
		printf("SET FEATURE\r\n");
#endif
		switch (SetupData->bmRequestType & XUSBPS_STATUS_MASK) {
		case XUSBPS_STATUS_ENDPOINT:
			if (SetupData->wValue == XUSBPS_ENDPOINT_HALT)
				XUsbPs_EpStall(InstancePtr, EpNum, Direction)
			;

			XUsbPs_EpBufferSend(InstancePtr, 0, NULL, 0);

			break;

			/* When we run CV test suite application in Windows, need to
			 * add INTRF_FUNC_SUSNPEND command to pass test suite
			 */
		case XUSBPS_STATUS_INTERFACE:
			switch (SetupData->wValue) {
			case XUSBPS_INTRF_FUNC_SUSPEND:
				/* enable Low power suspend */
				/* enable remote wakeup */
				break;
			default:
				Error = 1;
			}
			break;

		case XUSBPS_STATUS_DEVICE:
#ifdef CH9_DEBUG
			printf("USB_STATUS_DEVICE - not implemented\r\n");
#endif
			break;

		default:
			Error = 1;
			break;
		}

		break;

		/* For set interface, check the alt setting host wants */
	case XUSBPS_REQ_SET_INTERFACE:

#ifdef CH9_DEBUG
		printf("SET INTERFACE %d/%d\n", SetupData->wValue, SetupData->wIndex);
#endif

		/* Call the set interface handler, if any*/
		if (usb_data->ch9_func.Usb_SetInterfaceHandler != NULL) {
			usb_data->ch9_func.Usb_SetInterfaceHandler(InstancePtr, SetupData);
		} else { // SetInferfaceHandler should validate the inferface and reply with a ZLP or Stall
			XUsbPs_EpBufferSend(InstancePtr, 0, NULL, 0);
		}
		break;

	case XUSBPS_REQ_SET_SEL:
#ifdef CH9_DEBUG
		printf("SET SEL \r\n");
#endif

		XUsbPs_EpDataBufferReceive(InstancePtr, 0, TmpBuffer, 6);
		break;

	case XUSBPS_REQ_SET_ISOCH_DELAY:
#ifdef CH9_DEBUG
		printf("SET ISOCH DELAY \r\n");
#endif
		break;

	default:
		Error = 1;
		break;
	}

	/* Set the send stall bit if there was an error */
	if (Error) {
#ifdef CH9_DEBUG
		printf("std dev req %d/%d error, stall 0 in out\n",
				SetupData->bRequest, (SetupData->wValue >> 8) & 0xff);
#endif
		XUsbPs_EpStall(InstancePtr, 0, XUSBPS_EP_DIRECTION_OUT);
	}
}

/**
 * Check if the given endpoint is stalled.
 *
 * @param    InstancePtr is a pointer to the XUsbPs instance.
 * @param    EpNum is the endpoint number.
 * @param    Dir is the direction (XUSBPS_EP_DIRECTION_OUT or XUSBPS_EP_DIRECTION_IN).
 *
 * @return    1 if stalled, 0 if not stalled.
 */
int XUsbPs_EpIsStalled(XUsbPs *InstancePtr, u8 EpNum, u8 Dir) {
	u32 EpCr;
	u32 Mask;

	// Read the endpoint control register
	EpCr = XUsbPs_ReadReg(InstancePtr->Config.BaseAddress, XUSBPS_EPCRn_OFFSET(EpNum));

	// Determine which stall bit to check
	if (Dir & XUSBPS_EP_DIRECTION_OUT) {
		Mask = XUSBPS_EPCR_RXS_MASK;
	}
	if (Dir & XUSBPS_EP_DIRECTION_IN) {
		Mask += XUSBPS_EPCR_TXS_MASK;
	} else {
		return -1; // Invalid direction
	}

	// Check if the stall bit is set
	return (EpCr & Mask) > 0;
}
