
#include "dfu_read_write_mananger.h"
#include "xil_types.h"
#include "xstatus.h"

#include "DFU_App_Descriptors.h"

#define LOG_LEVEL LEVEL_WARNING
#define DISPLAY_FUNC    0
#define DISPLAY_FILE    0
#define DISPLAY_LINE    0
#define DISPLAY_BORDER  0
#include "SEETHE.h"



/* Store downloaded data */
u32 dfu_rw_manager_write_buffer(struct dfu_context_struct *dfu_context, const uint8_t* data, uint16_t length, uint16_t block_num) {
	struct dfu_alt_memoryTarget * current_inf = dfu_context->current_inf;



	/* Context and interface pointer */
	if (!dfu_context || !dfu_context->current_inf || !data)
		return XST_FAILURE;

	if(!current_inf->memoryDeviceInstance || !current_inf->memoryDeviceInstance->Write)
		return XST_FAILURE;

	u32 blocksize = dfu_context->current_inf->functionalDescriptor.wTransferSize;
	u32 offset = (uint32_t) block_num * blocksize;

	uint32_t writeLength = length;

	log_debug("Writing block [%d bytes] %d to [%s]: length: %d - offset %d",blocksize, block_num, current_inf->interfaceStringDescription, length, offset);



	uint32_t status = current_inf->memoryDeviceInstance->Write(current_inf->memoryDeviceInstance, offset, writeLength, (uint8_t *) data);
	if (status != XST_SUCCESS)
		return XST_FAILURE;

	if (writeLength != length)
		return XST_FAILURE;

	return XST_SUCCESS;

}

/* Get stored data for upload */
u32 dfu_rw_manager_read_buffer(struct dfu_context_struct *dfu_context, uint8_t* data, uint16_t * blockLength, uint16_t block_num) {
	struct dfu_alt_memoryTarget * current_inf = dfu_context->current_inf;

	/* Context and interface pointer */
	if (!dfu_context || !dfu_context->current_inf || !data)
		return XST_FAILURE;

	if(!current_inf->memoryDeviceInstance || !current_inf->memoryDeviceInstance->Read)
		return XST_FAILURE;

	MemoryTarget * dev = current_inf->memoryDeviceInstance;

	 u32 offset = block_num * (*blockLength);
	    if (offset > dev->PartitionSize)        // beyond end: error
	        return XST_FAILURE;
	    if (offset == dev->PartitionSize) {     // exactly at end: empty
	        *blockLength = 0;
	        return XST_SUCCESS;
	    }

	    u32 remaining = dev->PartitionSize - offset;
	    u32 readLen = (*blockLength > remaining) ? remaining : *blockLength;

	    u32 len = readLen;

	log_debug("Reading block %d to [%s]: length: %d - offset %d", block_num, current_inf->interfaceStringDescription, readLen, offset);

	uint32_t status = current_inf->memoryDeviceInstance->Read(current_inf->memoryDeviceInstance, offset, len, data);

	*blockLength = readLen;

	if (status != XST_SUCCESS)
		return XST_FAILURE;

	if (len != readLen)
		return XST_FAILURE;

	return XST_SUCCESS;
}


#include <stdint.h>

#include <string.h>
#include "USB_DFU_Descriptors.h"

/* ==== Static DFU Download State ==== */
volatile static uint8_t  s_dfu_buffer[DFU_MAX_TRANSFER];  /* Permanently allocated DFU data buffer */
volatile static uint16_t s_dfu_block_num     = 0;
volatile static uint16_t s_dfu_expected_len  = 0;
volatile static uint16_t s_dfu_received_len  = 0;
volatile static bool     s_dfu_active        = false;

/* ================================================================ */
/*  Start a new DFU block transfer                                   */
/* ================================================================ */
void dfu_block_start(uint16_t wBlockNum, uint16_t wLength)
{
    /* Prepare for a new transfer */
    s_dfu_block_num     = wBlockNum;
    s_dfu_expected_len  = wLength;
    s_dfu_received_len  = 0;
    s_dfu_active        = true;

    log_debug("Starting block %d - length: %d", wBlockNum, wLength);
//    /* Optional: clear only the used portion */
//    if (wLength <= DFU_MAX_TRANSFER_SIZE)
//        memset(s_dfu_buffer, 0, wLength);
}

/* ================================================================ */
/*  Append data from EP0 OUT callback                                */
/* ================================================================ */
int dfu_block_append(const uint8_t *data, uint16_t data_len)
{
    if (!s_dfu_active)
        return -1; /* No active block */

    if (!data || data_len == 0)
        return -2; /* Invalid input */

    if ((s_dfu_received_len + data_len) > DFU_MAX_TRANSFER)
        return -3; /* Overflow protection */



    log_debug("Appending to block %d - length: %d", s_dfu_block_num, data_len);
    memcpy((u8 *)&s_dfu_buffer[s_dfu_received_len], data, data_len); //(u8*) cast discards volatile, but acceptable in this context
    s_dfu_received_len += data_len;

    return 0; /* Success */
}

/* ================================================================ */
/*  Check if the current block is complete                           */
/* ================================================================ */
bool dfu_block_is_complete(void)
{
    return (s_dfu_active && (s_dfu_received_len == s_dfu_expected_len));
}

/* ================================================================ */
/*  Finalize and write the complete block                            */
/* ================================================================ */
int dfu_block_finalize(struct dfu_context_struct *dfu_context)
{
    log_debug("Processing block %d - active: %d - Complete: %d", s_dfu_block_num, s_dfu_active, dfu_block_is_complete());
    int status = 0;

    if (!s_dfu_active) return -1; /* No active transfer */

    if (!dfu_block_is_complete())  return -2; /* Not ready */

    // NOTE: the cast discards the volatile qualifier. But the array should not be written written during this time (from a program logic pov).
    if(dfu_context->current_inf->PreBlockWriteHook) dfu_context->current_inf->PreBlockWriteHook(dfu_context->current_inf,(u8*) s_dfu_buffer, s_dfu_received_len, s_dfu_block_num);

    /* Write out via DFU abstraction */

    // NOTE: the cast discards the volatile qualifier. But the array should not be written written during this time (from a program logic pov).
	status = dfu_rw_manager_write_buffer(dfu_context, (u8*) s_dfu_buffer, s_dfu_received_len, s_dfu_block_num);
//	status = XST_SUCCESS;

    /* Deactivate block regardless of result */
    s_dfu_active = false;

    return status;
}

/* ================================================================ */
/*  Abort current DFU block transfer                                 */
/* ================================================================ */
void dfu_block_abort(void)
{
    log_debug("Aborting block %d", s_dfu_block_num);
    s_dfu_active        = false;
    s_dfu_block_num     = 0;
    s_dfu_expected_len  = 0;
    s_dfu_received_len  = 0;


//    /* Optional: clear buffer for safety (comment out if not needed) */
//    memset(s_dfu_buffer, 0, sizeof(s_dfu_buffer));
}

