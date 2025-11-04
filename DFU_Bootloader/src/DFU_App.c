#include "DFU_App.h"

#include "xscugic.h"
#include "xparameters.h"
#include "xgpiops.h"

#include "xparameters.h"
#include "xusb_ch9_dfu.h"
#include "xil_exception.h"
#include <xstatus.h>
#include "xil_types.h"
#include "xscugic.h"
#include "xusbps.h"
#include "xil_cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sleep.h>
#include "task_queue.h"
#include "DFU_spec_constants.h"
#include "USB_DFU_Descriptors.h"
#include "dfu_read_write_mananger.h"
#include "DFU_VENDOR_ERRORS.h"
#define LOG_LEVEL LEVEL_NOTICE
#define DISPLAY_FUNC    0
#define DISPLAY_FILE    0
#define DISPLAY_LINE    0
#define DISPLAY_BORDER  0
#include "SEETHE.h"



/************************** Constant Definitions ****************************/
#define ALIGNMENT_CACHELINE  __attribute__((aligned(32)))
#define USB_EP0_DMA_BUFSIZE 0x2000
volatile u8 USB_EP0_BUFFER[USB_EP0_DMA_BUFSIZE] ALIGNMENT_CACHELINE;

#define DFU_USB_RESET_SLEEP 200 //us

/************************** Function Prototypes ******************************/
static s32 SetupInterruptSystem(XUsbPs *InstancePtr, u16 IntcDeviceID, u16 USB_INTR_ID, void *IntcPtr);
static void XUsbPs_Ep0EventHandler(void *CallBackRef, u8 EpNum, u8 EventType, void *Data);


static s32 SetupInterruptSystem(XUsbPs * InstancePtr, u16 IntcDeviceID, u16 USB_INTR_ID, void *IntcPtr);
static void UsbDisableIntrSystem(XScuGic *IntcInstancePtr, u16 UsbIntrId);
static s32 DFU_SetState(struct dfu_context_struct *dfu_context, u8 new_state);
static void XUsbPs_StopTransfer(XUsbPs *InstancePtr, u8 EpNum, u8 Dir);

const char* get_dfu_state_string(u8);

static void DFU_Class_DataReqHandler(XUsbPs * InstancePtr, u8 EpNum);

s32 DFU_GetStatus(struct dfu_context_struct *DFU, u8 *status);


static void DFU_SetIntf(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData);
static void DFU_ClassReq(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData);
static void DFU_CH9_StringProvider(XUsbPs *InstancePtr, u8 Index, u8 ** String);

/************************** Variable Definitions *****************************/


XUsbPs XUsbPsInstance;
XUsbPs * XUsbPsInstancePtr = &XUsbPsInstance;
XScuGic InterruptController;
XScuGic * InterruptControllerPtr = &InterruptController;

static volatile struct dfu_context_struct DFU; /* DFU instance structure*/
struct dfu_context_struct * DFU_App_Ptr; /* DFU instance structure*/

static USBCH9_DATA ch9_dfu_data = { .ch9_func = {
		.Usb_Ch9SetupDevDescReply = Usb_Ch9SetupDevDescReply,
		.Usb_Ch9SetupCfgDescReply = Usb_Ch9SetupCfgDescReply,
		.Usb_Ch9SetupBosDescReply = Usb_Ch9SetupBosDescReply,
		.Usb_Ch9SetupStrDescReply = Usb_Ch9SetupStrDescReply,
		.Usb_SetConfiguration = Usb_SetConfiguration,
		.Usb_GetConfiguration = Usb_GetConfiguration,
		.Usb_SetInterfaceHandler = DFU_SetIntf,
		.Usb_ClassReqDataHandler = DFU_Class_DataReqHandler,
		.Usb_ClassReq = DFU_ClassReq,
		.Usb_StringProvider = DFU_CH9_StringProvider
}, .data_ptr = (void *) &DFU, };



u32 DFU_InitApplication(struct dfu_alt_memoryTarget ** InterfaceObjectlist){


	XUsbPsInstance.data_ptr = &ch9_dfu_data;
	DFU.InstancePtr = &XUsbPsInstance;

	DFU.status = DFU_STATUS_OK;
	DFU.curr_state = DFU_STATE_IDLE;
	DFU.pending_block_num = 0;
	DFU.xfer_ongoing = 0;

	DFU.AltInterfaceObjectList = InterfaceObjectlist;
	DFU.current_inf = DFU.AltInterfaceObjectList[0];

	DFU.numAltInterfaces = 0;
	//iterate over InterfaceList to match candidate.
	for (u8 num_inf = 0; DFU.AltInterfaceObjectList[num_inf] != NULL; num_inf++) {
		struct dfu_alt_memoryTarget * ifaceCandidate = DFU.AltInterfaceObjectList[num_inf];
		ifaceCandidate->ManifestationPending = 0;
		ifaceCandidate->inferfaceDescriptor.bAlternateSetting = num_inf; //number them in order.
		ifaceCandidate->inferfaceDescriptor.iInterface = IFACE_STR_MASK | num_inf; //set the interface for retrieval by the StringProvider.
		DFU.numAltInterfaces ++;

		log_notice("Providing target [%s] at alt %d", ifaceCandidate->interfaceStringDescription, num_inf);
	}

	return XST_SUCCESS;
}

static u16 ScuGICDeviceId;
static u16 XUsbPsDeviceId;
static u16 XUsbPsIntrId;


u32 DFU_RunApplication() {
	/* Start the USB engine */
	XUsbPs_Start(XUsbPsInstancePtr);

	while (1) {
		task_q_dispatch_loop();
	}
}

u32 DFU_App_initUSB(u16 IntcDeviceId, u16 UsbDeviceId, u16 UsbIntrId) {

	ScuGICDeviceId = IntcDeviceId;
	XUsbPsDeviceId = UsbDeviceId;
	XUsbPsIntrId = UsbIntrId;

	u32 Status;
	u8 *MemPtr = NULL;
	int ReturnStatus = XST_FAILURE;


	XUsbPs_Config *UsbConfigPtr;
	XUsbPs_DeviceConfig DeviceConfig;

	UsbConfigPtr = XUsbPs_LookupConfig(UsbDeviceId);
	if (NULL == UsbConfigPtr) {
		goto out;
	}

	Status = XUsbPs_CfgInitialize(XUsbPsInstancePtr, UsbConfigPtr, UsbConfigPtr->BaseAddress);
	if (XST_SUCCESS != Status) {
		goto out;
	}

	/* Set up the interrupt subsystem.
	 */

	Status = SetupInterruptSystem(XUsbPsInstancePtr, IntcDeviceId, UsbIntrId, InterruptControllerPtr);
	if (XST_SUCCESS != Status) {
		goto out;
	}

	DeviceConfig.EpCfg[0].Out.Type = XUSBPS_EP_TYPE_CONTROL;
	DeviceConfig.EpCfg[0].Out.NumBufs = 32;
	DeviceConfig.EpCfg[0].Out.BufSize = 64;
	DeviceConfig.EpCfg[0].Out.MaxPacketSize = 64;
	DeviceConfig.EpCfg[0].In.Type = XUSBPS_EP_TYPE_CONTROL;
	DeviceConfig.EpCfg[0].In.NumBufs = 32;
	DeviceConfig.EpCfg[0].In.MaxPacketSize = 64;

	DeviceConfig.NumEndpoints = 1;

	MemPtr = (u8 *) &USB_EP0_BUFFER[0];
	memset(MemPtr, 0, USB_EP0_DMA_BUFSIZE);
	Xil_DCacheFlushRange((unsigned int) MemPtr, USB_EP0_DMA_BUFSIZE);
	DeviceConfig.DMAMemPhys = (u32) MemPtr;

	Status = XUsbPs_ConfigureDevice(XUsbPsInstancePtr, &DeviceConfig);
	if (XST_SUCCESS != Status) {
		goto out;
	}

	Status = XUsbPs_EpSetHandler(XUsbPsInstancePtr, 0, XUSBPS_EP_DIRECTION_OUT, XUsbPs_Ep0EventHandler, XUsbPsInstancePtr);

	/* Enable the interrupts. */
	XUsbPs_IntrEnable(XUsbPsInstancePtr, XUSBPS_IXR_UR_MASK | XUSBPS_IXR_UI_MASK);

	return XST_SUCCESS;

	out:

	log_critical("Cleanup on USB init failure");

	XUsbPs_Stop(XUsbPsInstancePtr);
	XUsbPs_IntrDisable(XUsbPsInstancePtr, XUSBPS_IXR_ALL);
	(int) XUsbPs_IntrSetHandler(XUsbPsInstancePtr, NULL, NULL, 0);

	UsbDisableIntrSystem(InterruptControllerPtr, XUsbPsIntrId);

	/* Free allocated memory.
	 */
	if (NULL != XUsbPsInstancePtr->UserDataPtr) {
		free(XUsbPsInstancePtr->UserDataPtr);
	}
	return ReturnStatus;
}


static s32 SetupInterruptSystem(XUsbPs * InstancePtr, u16 IntcDeviceID, u16 USB_INTR_ID, void *IntcPtr) {

	(void) InstancePtr;
	(void) IntcDeviceID;
	(void) IntcPtr;

	s32 Status;
	XScuGic_Config *IntcConfig; /* The configuration parameters of the
	 interrupt controller */

	XScuGic *IntcInstancePtr = (XScuGic *) IntcPtr;

	IntcConfig = XScuGic_LookupConfig(IntcDeviceID);
	if (NULL == IntcConfig) {
		return XST_FAILURE;
	}

	Status = XScuGic_CfgInitialize(IntcInstancePtr, IntcConfig, IntcConfig->CpuBaseAddress);
	if (Status != XST_SUCCESS) {
		return XST_FAILURE;
	}

	Xil_ExceptionInit();

	Status = XScuGic_Connect(IntcInstancePtr, USB_INTR_ID, (Xil_ExceptionHandler) XUsbPs_IntrHandler, (void *) InstancePtr);
	if (Status != XST_SUCCESS) {
		return XST_FAILURE;
	}

	/*
	 * Enable the interrupt for the USB
	 */
	XScuGic_Enable(IntcInstancePtr, USB_INTR_ID);
	Xil_ExceptionEnableMask(XIL_EXCEPTION_IRQ);
	Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT, (Xil_ExceptionHandler) XScuGic_InterruptHandler, IntcInstancePtr);

	Xil_ExceptionEnable();

	return XST_SUCCESS;
}


static void XUsbPs_Ep0EventHandler(void *CallBackRef, u8 EpNum, u8 EventType, void *Data) {
	XUsbPs *InstancePtr;
	int Status;
	XUsbPs_SetupData SetupData;
	u8 *BufferPtr;
	u32 BufferLen;
	u32 Handle;

	Xil_AssertVoid(NULL != CallBackRef);
	InstancePtr = (XUsbPs *) CallBackRef;
	switch (EventType) {

	case XUSBPS_EP_EVENT_SETUP_DATA_RECEIVED: /* Handle the Setup Packets received on Endpoint 0. */
		Status = XUsbPs_EpGetSetupData(InstancePtr, EpNum, &SetupData);
		if (XST_SUCCESS == Status) {
			Ch9Handler(InstancePtr, &SetupData); // does all the CH9 things and re-dispatches CLASSREQ to ch9_ptr->ch9_func.Usb_ClassReq
		}
		break;

	case XUSBPS_EP_EVENT_DATA_RX:
		USBCH9_DATA *ch9_ptr = (USBCH9_DATA *) InstancePtr->data_ptr;
		if (ch9_ptr->ch9_func.Usb_ClassReqDataHandler) {
			ch9_ptr->ch9_func.Usb_ClassReqDataHandler(InstancePtr, EpNum);
		} else {	//stub function to flush buffer
			Status = XUsbPs_EpBufferReceive(InstancePtr, EpNum, &BufferPtr, &BufferLen, &Handle);
			if (XST_SUCCESS == Status) {
				XUsbPs_EpBufferRelease(Handle);
			}
		}
		break;
	default:
		/* Unhandled event. Ignore. */
		break;
	}

}

static void UsbDisableIntrSystem(XScuGic *IntcInstancePtr, u16 UsbIntrId) {
	/* Disconnect and disable the interrupt for the USB controller. */
	XScuGic_Disconnect(IntcInstancePtr, UsbIntrId);
}

int ResetGIC() {
	XScuGic_Config *GicConfig;
	int Status;

	// Lookup GIC configuration
	GicConfig = XScuGic_LookupConfig(ScuGICDeviceId);
	if (GicConfig == NULL)
		return XST_FAILURE;

	Status = XScuGic_CfgInitialize(&InterruptController, GicConfig, GicConfig->CpuBaseAddress);
	if (Status != XST_SUCCESS)
		return Status;

	// Disable all interrupts
	for (int i = 0; i < XSCUGIC_MAX_NUM_INTR_INPUTS; i++) {
		XScuGic_Disable(&InterruptController, i);
	}
	return XST_SUCCESS;
}




u32 __attribute__((unused)) DFU_Reenumerate(struct dfu_context_struct *DFU) {

	XUsbPs_Stop(DFU->InstancePtr);
	usleep(DFU_USB_RESET_SLEEP);
	XUsbPs_Start(DFU->InstancePtr);
	usleep(DFU_USB_RESET_SLEEP);

	return XST_SUCCESS;

}

s32 DFU_GetStatus(struct dfu_context_struct *dfu_context, u8 *status) {
    /* Get the current polling delay from DFU context */
    u32 pollingDelay = dfu_context->current_inf->current_polling_delay;

    /* DFU status */
    status[0] = (u8) dfu_context->status;

    /* bwPollTimeout: 3 bytes, little-endian */
    status[1] = (u8)(pollingDelay & 0xFF);
    status[2] = (u8)((pollingDelay >> 8) & 0xFF);
    status[3] = (u8)((pollingDelay >> 16) & 0xFF);

    /* DFU current state */
    status[4] = (u8) dfu_context->curr_state;

    /* iString = 0 (no string descriptor for status) */
    status[5] = 0;

    if(dfu_context->status == DFU_STATUS_ERROR_VENDOR)
    	status[5] = dfu_context->status_istring;

    log_debug("Replying pollingDelay = %u ms", (status[1]) | (status[2] << 8) | (status[3] << 16));
    log_debug("GetStatus - DFU State: %s", get_dfu_state_string(dfu_context->curr_state));
    return XST_SUCCESS;
}

void dfu_block_finalize_task(void * context){
	struct dfu_context_struct* dfu_context = (struct dfu_context_struct *) context;
	log_debug("Finalizing block");
	u32 status = dfu_block_finalize(dfu_context);
	if(status != 0 ){
		log_error("Error finalizing block");

		// if we are not OK, that means that error already set
		if(dfu_context->status != DFU_STATUS_OK) return;
		// if not, throw a generic error;
		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_WRITE, 0);
		return;
	}
	DFU_SetState(dfu_context, DFU_STATE_DNLOAD_SYNC);

}


void dfu_detach_task(void * context){
	struct dfu_context_struct* dfu_context = (struct dfu_context_struct *) context;
	log_debug("Running Detach task");
	if(dfu_context->current_inf->DetachHandler == NULL) return;


	u32 status = dfu_context->current_inf->DetachHandler(dfu_context);

	if(status != XST_SUCCESS ){
		log_error("Error detaching");

		// if we are not OK, that means that error already set
		if(dfu_context->status != DFU_STATUS_OK) return;
		// if not, throw a generic error;
		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_UNKNOWN, 0);
		return;
	}

	return;

}

void dfu_manifestation_task(void * context){
	struct dfu_context_struct* dfu_context = (struct dfu_context_struct *) context;

	log_debug("Running manifestation");
	u32 result = XST_SUCCESS;
	if(dfu_context->current_inf->ManifestationFunction){
		result = dfu_context->current_inf->ManifestationFunction(dfu_context);
	}
	dfu_context->current_inf->ManifestationPending = 0;
	if (result == XST_SUCCESS) {
		DFU_SetState(dfu_context, DFU_STATE_MANIFEST_SYNC);
		return;
	}

	// if we are not OK, that means that the manifestation already threw the error.
	if(dfu_context->status != DFU_STATUS_OK){
		return;
	}

	// if not, throw a generic error;
	DFU_assert_error(dfu_context, DFU_STATUS_ERROR_FIRMWARE, 0);
}

void DFU_FSM_GetStatus(struct dfu_context_struct* dfu_context, XUsbPs_SetupData* SetupData) {

	log_info("Got DFU_GETSTATUS");

	if (dfu_context->curr_state == DFU_STATE_DNLOAD_SYNC) {
		if (dfu_block_is_complete()) { //set busy and dispatch to main loop
			log_debug("Dispatching block finalization to main");
			DFU_SetState(dfu_context, DFU_STATE_DNBUSY);
			task_q_dispatch_task(dfu_block_finalize_task, dfu_context);

		} else {
			log_debug("Block download done");
			DFU_SetState(dfu_context, DFU_STATE_DNLOAD_IDLE);
		}
	}

    if (dfu_context->curr_state == DFU_STATE_MANIFEST_SYNC) {
    	if(dfu_context->current_inf->ManifestationPending){
    		log_debug("Dispatching manifestation");
    		DFU_SetState(dfu_context, DFU_STATE_MANIFEST);
    		task_q_dispatch_task(dfu_manifestation_task, dfu_context);
    	}else{
    		log_debug("Manifestation done");
    		DFU_SetState(dfu_context, DFU_STATE_IDLE);
    	}
    }

	static u8 DFUReply[6] ALIGNMENT_CACHELINE;
	DFU_GetStatus(dfu_context, (u8*) DFUReply);

	XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, DFUReply, SetupData->wLength);

	if(dfu_context->status != 0)	log_notice("Reported state [%s] with status 0x%02X", get_dfu_state_string(dfu_context->curr_state), dfu_context->status);
	else log_info("Reported state [%s]", get_dfu_state_string(dfu_context->curr_state));
}

void DFU_FSM_Detach( struct dfu_context_struct* dfu_context, XUsbPs_SetupData* SetupData) {
	log_info("Got DFU_DETACH");
	static u8 DFUReply[6] ALIGNMENT_CACHELINE;
	DFUReply[0] = (u8) DFU_DETACH;
	XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, DFUReply, SetupData->wLength);

	task_q_dispatch_task(dfu_detach_task, dfu_context);
}

void DFU_FSM_ClrStatus(struct dfu_context_struct* dfu_context) {
	log_info("Got DFU_CLRSTATUS");

	dfu_context->status_istring = 0;
	dfu_context->status = DFU_STATUS_OK;
	DFU_SetState(dfu_context, DFU_STATE_IDLE);
	if (dfu_context->curr_state == DFU_STATE_ERROR) {
		XUsbPs_EpUnStall(dfu_context->InstancePtr, 0, XUSBPS_EP_DIRECTION_IN);
	}
	log_notice("Cleared Status");
}
void DFU_assert_error(struct dfu_context_struct* dfu_context, dfu_status_t status, u8 vendor_error_stringIndex){
	dfu_context->status = status;
	dfu_context->status_istring = 0;

	if(status == DFU_STATUS_ERROR_VENDOR) dfu_context->status_istring = vendor_error_stringIndex | DFU_ERROR_VENDOR_STRING_MASK;

	DFU_SetState(dfu_context, DFU_STATE_ERROR);
}

void DFU_FSM_GetState(struct dfu_context_struct* dfu_context, XUsbPs_SetupData* SetupData) {
	static u8 DFUReply[6] ALIGNMENT_CACHELINE;
	log_info("Got DFU_GETSTATE");
	DFUReply[0] = (u8) dfu_context->curr_state;
	XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, DFUReply, SetupData->wLength);
}

struct upload_task_context{
	struct dfu_context_struct * dfu_context;
	u32 blockLength;
	u32 blockNum;
};

void dfu_upload_task(void * context){
	struct upload_task_context* uploadContext = (struct upload_task_context *) context;
	struct dfu_context_struct* dfu_context = uploadContext->dfu_context;
	uint8_t block_buffer[uploadContext->blockLength];
	u16 length = uploadContext->blockLength;
	u16 index = uploadContext->blockNum;
	free(uploadContext);

	log_debug("Running upload task");
	if (!DFU_IF_HAS_UPLOAD(dfu_context->current_inf->functionalDescriptor.bmAttributes)){
		log_debug("Null in bmAttributes");
	}

		u32 result;
		result = dfu_rw_manager_read_buffer(dfu_context, block_buffer, &length, index);
		if (result != XST_SUCCESS) {
			log_error("Error reading block %d for device [%s]", index, dfu_context->current_inf->interfaceStringDescription);

			// if we are not OK, that means that error already set
			if(dfu_context->status != DFU_STATUS_OK) return
			// if not, throw a generic error;
			DFU_assert_error(dfu_context, DFU_STATUS_ERROR_ADDRESS, 0);
			XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP

			return;
		}

		log_notice("Sending block %d with length: %d",index, length);
		result = XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, block_buffer, length);

		if (length < uploadContext->blockLength) {
			log_notice("End of upload");
			DFU_SetState(dfu_context, DFU_STATE_IDLE);

			// send ZLP on transfer of block 0 - Seems to be necessary for dfu-util on blocks < DFU_MAX_TRANSFER
			if(index == 0){
				XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP
			}
		}

		if (result == XST_SUCCESS)
			return;

		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_STALLEDPKT, 0);

}



void DFU_FSM_Upload(struct dfu_context_struct* dfu_context, XUsbPs_SetupData* SetupData) {
	log_info("Got DFU_UPLOAD - wLength: %d - wValue: %d", SetupData->wLength, SetupData->wValue);

	if (!DFU_IF_HAS_UPLOAD(dfu_context->current_inf->functionalDescriptor.bmAttributes)) {
		u8 iface = dfu_context->current_inf->inferfaceDescriptor.bInterfaceNumber;
		u8 alt = dfu_context->current_inf->inferfaceDescriptor.bAlternateSetting;
		log_error("No DFU upload allowed for device [%s] at if:%d - Alt:%d", dfu_context->current_inf->interfaceStringDescription, iface, alt);
		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_PROG, 0);

		XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP signals to dfu-util to signal failure

		return;
	}
	if(dfu_context->curr_state != DFU_STATE_UPLOAD_IDLE) log_notice("Starting upload");

	DFU_SetState(dfu_context, DFU_STATE_UPLOAD_IDLE);

	struct upload_task_context * ctx = malloc(sizeof(struct upload_task_context));
	ctx->blockLength = SetupData->wLength;
	ctx->blockNum = SetupData->wValue;
	ctx->dfu_context = dfu_context;

	// defer sending upload to main loop. Some funky issue with allocating large buffers in interrupt...
	task_q_dispatch_task(dfu_upload_task, ctx);

}

void DFU_FSM_Dnload(struct dfu_context_struct* dfu_context, XUsbPs_SetupData* SetupData) {
	log_info("Got DFU_DOWNLOAD - wLength: %d - wValue: %d", SetupData->wLength, SetupData->wValue);
	log_notice("Downloading block %d with length %d", SetupData->wValue, SetupData->wLength);

	//Error handling of new download with pending XFER
	if(SetupData->wValue == 0 && dfu_context->xfer_ongoing == 1){
		log_error("Received first block while download already is ongoing");
		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_NOTDONE, 0);
		XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP
	}

	if (!DFU_IF_HAS_DOWNLOAD(dfu_context->current_inf->functionalDescriptor.bmAttributes)) {
		u8 iface = dfu_context->current_inf->inferfaceDescriptor.bInterfaceNumber;
		u8 alt = dfu_context->current_inf->inferfaceDescriptor.bAlternateSetting;
		log_error("No DFU download allowed for device [%s] at if:%d - Alt:%d", dfu_context->current_inf->interfaceStringDescription,iface, alt);
		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_PROG, 0);
		XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP
		return;
	}

	if (SetupData->wLength > 0) {
		dfu_context->xfer_ongoing = 1;
		dfu_block_start(SetupData->wValue, SetupData->wLength);
	} else {
		dfu_context->current_inf->ManifestationPending = 1;
		DFU_SetState(dfu_context, DFU_STATE_MANIFEST_SYNC);
		XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP since dfu-util.exe likes them so much...
	}
}

void DFU_FSM_ABORT(struct dfu_context_struct* dfu_context) {
	log_info("Got DFU_ABORT");
	log_warning("Aborting DFU transaction");
	/* Stop current download transfer */
	if (dfu_context->xfer_ongoing == 1) {
		XUsbPs_StopTransfer(dfu_context->InstancePtr, 0, XUSBPS_EP_DIRECTION_OUT);
	}
	dfu_context->curr_state = DFU_STATE_IDLE;
}



void DFU_Class_DataReqHandler(XUsbPs * InstancePtr, u8 EpNum){
	log_debug("DFU_Class_DataReqHandler");
	USBCH9_DATA *ch9_ptr = (USBCH9_DATA *) InstancePtr->data_ptr;
	struct dfu_context_struct *dfu_context = (struct dfu_context_struct *) (ch9_ptr->data_ptr);

	u8	*BufferPtr;
	u32	BufferLen;
	u32	Handle;
	int	Status;
	Status = XUsbPs_EpBufferReceive(InstancePtr, EpNum, &BufferPtr, &BufferLen, &Handle);
	Xil_DCacheInvalidateRange((UINTPTR)BufferPtr, BufferLen);

	if (XST_SUCCESS != Status) return;

	/* Process data phase of control transfers */
	if (dfu_context->xfer_ongoing) {
		switch (dfu_context->curr_state) {
		case DFU_STATE_IDLE:
		case DFU_STATE_DNLOAD_IDLE:
			if (BufferLen > 0) {
				int status = dfu_block_append(BufferPtr, BufferLen);
				if (status)
					log_error("Block append failure code: %d", status);
				if (dfu_block_is_complete()) {
					DFU_SetState(dfu_context, DFU_STATE_DNLOAD_SYNC);
					dfu_context->xfer_ongoing = 0;
					XUsbPs_EpBufferSend(dfu_context->InstancePtr, 0, NULL, 0); //extra ZLP since dfu-util.exe likes them so much...
				}
			} else {
				log_debug("ZLP Received");
			}
			break;
		default:
			break;
		}
	}

    XUsbPs_EpBufferRelease(Handle);
}


void DFU_ClassReq(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData) {
	log_debug("Usb_DfuClassReq");

	Xil_AssertVoid(InstancePtr != NULL);
	Xil_AssertVoid(SetupData != NULL);


	USBCH9_DATA *ch9_ptr = (USBCH9_DATA *) InstancePtr->data_ptr;
	struct dfu_context_struct *dfu_context = (struct dfu_context_struct *) (ch9_ptr->data_ptr);

	switch (SetupData->bRequest) {
	case DFU_DETACH:
		DFU_FSM_Detach(dfu_context, SetupData);
		break;

	case DFU_DNLOAD:
		DFU_FSM_Dnload(dfu_context, SetupData);
		break;

	case DFU_UPLOAD:
		DFU_FSM_Upload(dfu_context, SetupData);
		break;

	case DFU_GETSTATUS:
		DFU_FSM_GetStatus(dfu_context, SetupData);
		break;

	case DFU_CLRSTATUS:
		DFU_FSM_ClrStatus(dfu_context);
		break;

	case DFU_GETSTATE:
		DFU_FSM_GetState(dfu_context, SetupData);
		break;

	case DFU_ABORT:
		DFU_FSM_ABORT(dfu_context);
		break;

	default:
		log_warning("Got DFU_UNKNOWN or UNSUPPORTED");
		/* Unsupported command. Stall the end point. */
		dfu_context->curr_state = DFU_STATE_ERROR;
		XUsbPs_EpStall(InstancePtr, 0, XUSBPS_EP_DIRECTION_IN);
		break;
	}
}


s32 DFU_SetState(struct dfu_context_struct *dfu_context, u8 new_state)
{

	u8 next_state_candidate = dfu_context->curr_state;

	if(new_state == DFU_STATE_ERROR){
		log_warning("Transition to %s from %s", get_dfu_state_string(DFU_STATE_ERROR), get_dfu_state_string(dfu_context->curr_state));
		dfu_context->curr_state = DFU_STATE_ERROR;
		return XST_SUCCESS;
	}


	 switch(dfu_context->curr_state) {
	        case DFU_STATE_APP_IDLE:
	            if (new_state == DFU_STATE_APP_DETACH) {
	            	next_state_candidate = new_state;
	            }
	            break;

	        case DFU_STATE_APP_DETACH:
	            if (new_state == DFU_STATE_IDLE) {
	            	next_state_candidate = new_state;
	            }
	            break;

	        case DFU_STATE_IDLE:
	            if (new_state == DFU_STATE_DNLOAD_SYNC ||
	                new_state == DFU_STATE_UPLOAD_IDLE) {
	            	next_state_candidate = new_state;
	            }
	            break;

	        case DFU_STATE_DNLOAD_SYNC:
	            if (new_state == DFU_STATE_DNBUSY ||
	                new_state == DFU_STATE_DNLOAD_IDLE ||
	                new_state == DFU_STATE_IDLE ||
	                new_state == DFU_STATE_ERROR) {
	            	next_state_candidate = new_state;
	            }
	            break;

	        case DFU_STATE_DNLOAD_IDLE:
	            if (new_state == DFU_STATE_DNLOAD_SYNC ||
	                new_state == DFU_STATE_MANIFEST_SYNC) {
	            	next_state_candidate = new_state;
	            }
	            break;

	        case DFU_STATE_DNBUSY:
	            if (new_state == DFU_STATE_DNLOAD_SYNC) {
	            	next_state_candidate = new_state;
	            }
	            break;
	        case DFU_STATE_MANIFEST_SYNC:
	            if (new_state == DFU_STATE_IDLE ||
	                new_state == DFU_STATE_MANIFEST) {
	            	next_state_candidate = new_state;
	            }
	            break;
	        case DFU_STATE_MANIFEST:
				if (new_state == DFU_STATE_MANIFEST_SYNC) {
					next_state_candidate = new_state;
				}
				break;

	        case DFU_STATE_UPLOAD_IDLE:
				if (new_state == DFU_STATE_IDLE) {
					next_state_candidate = new_state;
				}else if (new_state == DFU_STATE_UPLOAD_IDLE){
					//only state that loops back; so no validation wanted
					return XST_SUCCESS;
				}
				break;
	        case DFU_STATE_ERROR:
				if (new_state == DFU_STATE_IDLE) {
					next_state_candidate = new_state;
				}
				break;
	        default:
	            log_warning("Ignoring invalid transition - Asserting error\n");
	            break;
	    }

		if (dfu_context->curr_state == next_state_candidate) {
			log_warning("Cannot transition to %s from %s", get_dfu_state_string(new_state), get_dfu_state_string(dfu_context->curr_state));
			XUsbPs_EpStall(dfu_context->InstancePtr, 0, XUSBPS_EP_DIRECTION_IN);
			log_error("Stalling EP0 for invalid transition. Transitioning to %s",get_dfu_state_string(DFU_STATE_ERROR));
			dfu_context->curr_state = DFU_STATE_ERROR;
			return XST_SUCCESS;
		} else {
			log_debug("Transition to %s from %s", get_dfu_state_string(next_state_candidate), get_dfu_state_string(dfu_context->curr_state));
		}

		dfu_context->curr_state = next_state_candidate;


	return XST_SUCCESS;
}


void XUsbPs_StopTransfer(XUsbPs *InstancePtr, u8 EpNum, u8 Dir) {
	log_info("Stopping transfer on EP %d - %d", EpNum, Dir);
	u32 EpCrOffset = XUSBPS_EPCRn_OFFSET(EpNum);
	u32 EpCr = XUsbPs_ReadReg(InstancePtr->Config.BaseAddress, EpCrOffset);

	XUsbPs_EpDisable(InstancePtr, EpNum, Dir)

	XUsbPs_WriteReg(InstancePtr->Config.BaseAddress, EpCrOffset, EpCr);

	// Optionally flush FIFO if needed //hacky way of doing it to deal with macro ternary operation
	if (Dir & XUSBPS_EP_DIRECTION_OUT) {
		XUsbPs_EpDisable(InstancePtr, EpNum, XUSBPS_EP_DIRECTION_OUT)
	}
	if (Dir & XUSBPS_EP_DIRECTION_IN) {
		XUsbPs_EpDisable(InstancePtr, EpNum, XUSBPS_EP_DIRECTION_IN)
	}
}





void DFU_SetIntf(XUsbPs *InstancePtr, XUsbPs_SetupData *SetupData) {
	Xil_AssertVoid(InstancePtr != NULL);

	USBCH9_DATA *ch9_ptr = (USBCH9_DATA *) InstancePtr->data_ptr;
	struct dfu_context_struct *DFU = (struct dfu_context_struct *) (ch9_ptr->data_ptr);

	u8 AltSetting = SetupData->wValue;
	u8 IfaceNumber = SetupData->wIndex;

	//iterate over InterfaceList to match candidate.
	for (u8 num_inf = 0; DFU->AltInterfaceObjectList[num_inf] != NULL; num_inf++) {

		struct dfu_alt_memoryTarget * ifaceCandidate = DFU->AltInterfaceObjectList[num_inf];

		if (ifaceCandidate->inferfaceDescriptor.bInterfaceNumber == IfaceNumber && ifaceCandidate->inferfaceDescriptor.bAlternateSetting == AltSetting) {
			DFU->current_inf = ifaceCandidate;
			log_notice("Setting USB interface to %d - Alt: %d [%s]", IfaceNumber, AltSetting, ifaceCandidate->interfaceStringDescription);
			XUsbPs_EpBufferSend(InstancePtr, 0, NULL, 0);
			return;
		}
	}
	log_warning("Invalid USB interface request to %d - Alt: %d - Out of range", IfaceNumber, AltSetting);
	XUsbPs_EpStall(InstancePtr, 0, XUSBPS_EP_DIRECTION_IN);
}

static inline void DFU_WaitForReset(struct dfu_context_struct *DFU) {
	XUsbPs_Stop(DFU->InstancePtr);
	usleep(DFU_USB_RESET_SLEEP);
	XUsbPs_Start(DFU->InstancePtr);

}


const char* get_dfu_state_string(u8 state){
    switch (state) {
        case DFU_STATE_APP_IDLE:              return "STATE_APP_IDLE";
        case DFU_STATE_APP_DETACH:            return "STATE_APP_DETACH";
        case DFU_STATE_IDLE:                  return "STATE_DFU_IDLE";
        case DFU_STATE_DNLOAD_SYNC:           return "STATE_DFU_DOWNLOAD_SYNC";
        case DFU_STATE_DNBUSY:                return "STATE_DFU_DOWNLOAD_BUSY";
        case DFU_STATE_DNLOAD_IDLE:           return "STATE_DFU_DOWNLOAD_IDLE";
        case DFU_STATE_MANIFEST_SYNC:         return "STATE_DFU_MANIFEST_SYNC";
        case DFU_STATE_MANIFEST:              return "STATE_DFU_MANIFEST";
        case DFU_STATE_MANIFEST_WAIT_RESET:   return "STATE_DFU_MANIFEST_WAIT_RESET";
        case DFU_STATE_UPLOAD_IDLE:           return "STATE_DFU_UPLOAD_IDLE";
        case DFU_STATE_ERROR:                 return "STATE_DFU_ERROR";
        default:                              return "UNKNOWN";
    }
}



void DFU_CH9_StringProvider(XUsbPs *InstancePtr, u8 Index, u8 ** String){
	USBCH9_DATA *ch9_ptr =	(USBCH9_DATA *)InstancePtr->data_ptr;
	struct dfu_context_struct *DFU = (struct dfu_context_struct *)(ch9_ptr->data_ptr);
	//Handle cases with the IFACE STR MASK
	if( (Index & IFACE_STR_MASK) == IFACE_STR_MASK){
		u8 numInterfaces = DFU->numAltInterfaces;
		u8 iFaceIndex =  Index & ~IFACE_STR_MASK;

		log_debug("CH9 String - Trying DescriptionString for iface %d of %d", iFaceIndex, numInterfaces);
		// Validate index
		if(iFaceIndex >= numInterfaces) goto InvalidStringIndex; //fallback should not happen.


		struct dfu_alt_memoryTarget * ifacePtr = DFU->AltInterfaceObjectList[iFaceIndex];

		// Validate ptr
		if(ifacePtr == NULL) goto InvalidStringIndex; //fallback should not happen.

		*String = ifacePtr->interfaceStringDescription;
		log_debug("CH9 String - Returning DescriptionString for iface %d - %s", iFaceIndex, *String);
		return;

	}

	// UNTESTED AS dfu-util has no support.
	if( (Index & DFU_ERROR_VENDOR_STRING_MASK) == DFU_ERROR_VENDOR_STRING_MASK){
		u8 numErrStrings = sizeof(USB_DFU_ERROR_VENDOR_stringlist) / sizeof(USB_DFU_ERROR_VENDOR_stringlist[0]);
		u8 errStringIndex =  Index & ~DFU_ERROR_VENDOR_STRING_MASK;
		// Validate index
		if(errStringIndex >= numErrStrings) goto InvalidStringIndex; //fallback should not happen.

		*String = (u8*)USB_DFU_ERROR_VENDOR_stringlist[errStringIndex];
		log_debug("CH9 String - Returning DFU vendor error for index %d - %s", Index, *String);
		return;
	}

	if(Index < USB_stringlist_size){

		//SPECIAL DYNAMIC CASES - NOTE: SPECIAL CASES NEED PLACEHOLDER IN USB_stringlist
		if(Index == USB_STR_IDX_SERIAL){
			*String = (u8*)USB_CustomSerialString;
			log_debug("CH9 String - Returning serial: %s", *String);
			return;
		}

		*String = (u8*)USB_stringlist[Index];
		log_debug("CH9 String - Returning string at %d: %s", Index, *String);
		return;

	}

InvalidStringIndex:
	log_warning("CH9 String - INVALID STRING FOR index %d", Index);
	*String = (u8*)USB_stringlist[0];
}

