#ifndef DFU_BUFFER_MANAGER_H
#define DFU_BUFFER_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "USB_DFU_Descriptors.h"

/* Store downloaded data */
u32 dfu_rw_manager_write_buffer(struct dfu_context_struct *dfu_context, const uint8_t* data, uint16_t length, uint16_t block_num);

/* Get stored data for upload */
u32 dfu_rw_manager_read_buffer(struct dfu_context_struct *dfu_context, uint8_t* data, uint16_t * blockLength, uint16_t block_num);

void dfu_block_start(uint16_t wBlockNum, uint16_t wLength);

int dfu_block_append(const uint8_t *data, uint16_t data_len);

bool dfu_block_is_complete(void);

int dfu_block_finalize(struct dfu_context_struct *dfu_context);

void dfu_block_abort(void);

#endif /* DFU_BUFFER_MANAGER_H */
