/*
 * USV_DFU_VENDOR_ERRORS.h
 *
 *  Created on: 9 okt. 2025
 *      Author: Thomas
 */

#ifndef SRC_DFU_VENDOR_ERRORS_H_
#define SRC_DFU_VENDOR_ERRORS_H_



// Length limited to 32 strings due to the way mask is implemented
const char * const USB_DFU_ERROR_VENDOR_stringlist[] = {
		"UNDEFINED VENDOR DFU ERROR", //INDEX ZERO --> WLANGID - included for easy indexing.
		"Download not allowed",
		"Upload not allowed",
};




#endif /* SRC_DFU_VENDOR_ERRORS_H_ */
