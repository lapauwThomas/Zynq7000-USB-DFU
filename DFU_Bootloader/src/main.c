

#include <stdio.h>
#include "platform.h"
#include "xil_printf.h"
#include "xil_io.h"
#include <xqspips.h>
#include <sleep.h>
#include "USB_DFU_Descriptors.h"
#include "DFU_App.h"

#include "MemoryTargets/MemoryDevice_Initializers.h"
#include "MemoryTargets/eeprom_24lc04.h"
#include "memoryTargetDefinitions.h"


#define LOG_LEVEL LEVEL_INFO
#define DISPLAY_FUNC    0
#define DISPLAY_FILE    0
#define DISPLAY_LINE    0
#define DISPLAY_BORDER  0
#include "SEETHE.h"


#define REG_SLCR_UNLOCK  		0xF8000008
#define REG_SLCR_PSS_RST_CTRL  	0xF8000200
#define SLCR_UNLOCK_KEY  		0x0000DF0D
#define REG_MULTIBOOT  			0xF800702C
#define REG_BOOT_MODE  			0xF800025C
#define REG_BOOT_STATUS    		0xF8000258
#define XDCFG_UNLOCK_DATA		0x757BDF0D  /**< First APB access data*/
#define REG_XDCFG_UNLOCK		0xF8007034
extern XUSBPS_DFU_FUNC_DESC dfu_functionalDescriptor0;
extern XUSBPS_DFU_FUNC_DESC dfu_functionalDescriptor1;
extern XUSBPS_DFU_FUNC_DESC dfu_functionalDescriptor2;

extern XUSBPS_STD_IF_DESC iface_dfu_Alt_descriptor_base;


MemoryDevice eepromDevice;
MemoryDevice virtualMemoryDevice;
MemoryDevice qspiDevice;


MemoryTarget authTarget;
MemoryTarget SysinfoTarget;
MemoryTarget eepromTarget;
MemoryTarget applicationTarget;
MemoryTarget bootloaderTarget;


XIicPs I2Cbus;
#define I2C_DEVICE_ID 		XPAR_PS7_I2C_0_DEVICE_ID
#define I2C_BASEADDR 	XPAR_PS7_I2C_0_BASEADDR
#define I2C_SCLK_RATE 	400000

I2C_device I2C_eeprom = { .BusHandle = &I2Cbus, .Address = 0b1010000 };
#define EEPROM_PARTITION_SIZE EEPROM_24LC04_SIZE


XQspiPs QspiInstance;
XQspiPs * QspiInstancePtr = &QspiInstance;
#define QSPI_DEVICE_ID 		XPAR_XQSPIPS_0_DEVICE_ID

u32 ApplicationManifestation(struct dfu_context_struct* dfu_context);
u32 ApplicationBlockWriteHook(struct dfu_alt_memoryTarget * memorytarget, u8 * blockBuffer, u32 Length, u32 BlockIndex);
u32 ManifestationDemoFunction(struct dfu_context_struct* dfu_context);
u32 dumpContentsOnManifestation(struct dfu_alt_memoryTarget * iface);
u32 Init_Peripherals();

u32 DetachHandler_Reenumerate(struct dfu_context_struct* dfu_context);
u32 DetachHandler_Reboot(struct dfu_context_struct* dfu_context);
u32 DetachHandler_Reboot_Application(struct dfu_context_struct* dfu_context);
u32 DetachHandler_Reboot_Bootloader(struct dfu_context_struct* dfu_context);

//#define SIMULATE_INVALID_FW // will simulate an invalid FW on manifestation via the ApplicationManifestation function
#define DISABLE_DUMP_MANIFESTATION


int main()
{

//////////////////////////////////////////////////////////////////////////////////////////////////////
// Basic housekeeping to initialize platform

	u32 Status;
    init_platform();

    xil_printf("\r\n////////////////////////////////////////////////////////////////////////////////////////////\r\n");
    xil_printf("\r\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n");
	log_notice("Hello from DFU Bootloader...");
    xil_printf("\r\n\r\n");



    u32 boot_mode = Xil_In32(REG_BOOT_MODE) & 0x0000000F;
    u32 multiboot_address = Xil_In32(REG_MULTIBOOT) & 0xFFF;
    u32 boot_status = Xil_In32(REG_BOOT_STATUS);

    bool jtagbootflag = false; //flag to indicate plausibility of a JTAG boot despite non-jtag bootmode.

    switch (boot_mode) {
        case 0x0:
        	log_notice("Boot Mode: JTAG");
        	jtagbootflag = true;
        	break;
        case 0x1: log_notice("Boot Mode: QSPI"); break;
        case 0x2: log_notice("Boot Mode: NOR"); break;
        case 0x4: log_notice("Boot Mode: NAND"); break;
        case 0x5: log_notice("Boot Mode: SD Card"); break;
        case 0x6: log_notice("Boot Mode: MMC"); break;
        default:  log_notice("Boot Mode: Unknown (0x%X)", boot_mode); break;
    }

    log_notice("Boot status: 0x%08X", boot_status);
    if(!jtagbootflag && (boot_status & 1<< 20)>0){
    	log_notice("JTAG-boot plausible based on boot status register");
    	jtagbootflag = true;
    }

    if(!jtagbootflag){
    	if((boot_status & 1<< 20)>0) log_notice("Soft reset occurred");
		log_notice("Multiboot Address: 0x%08X", multiboot_address);
		if(multiboot_address == (APP_OFFSET>>15)){
			log_info("Probably running from application partition");
		}else if(multiboot_address == (BOOTLOADER_OFFSET>>15)){
			log_info("Probably running from bootloader partition");
		}else{
			log_info("Unknown multiboot address");
		}
    }

    xil_printf("__________________________________________________________________________________________\r\n\n");
	log_info("Initializing Peripherals & Devices");
	Init_Peripherals();

//////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialize physical memory device
    Status = virtual_memoryDevice_Init(&virtualMemoryDevice, (u8*) &virtualMemoryBuffer, VM_size);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory device: virtualMemory");
		goto cleanup;
	}
    Status = eeprom_memoryDevice_Init(&eepromDevice, &I2C_eeprom);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory device: eeprom");
		goto cleanup;
	}

    Status = w25q256_qspiflash_memoryDevice_Init(&qspiDevice, QspiInstancePtr);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory device: QSPI flash");
		goto cleanup;
	}



//////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialize the DFU targets
	log_info("Initializing Memory targets & partition mapping");
    Status = MemoryTarget_Init(&authTarget, &virtualMemoryDevice, 0, VM_size/2);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory target: Authentication (virtual target)");
		goto cleanup;
	}

    Status = MemoryTarget_Init(&SysinfoTarget, &virtualMemoryDevice, VM_size/2, VM_size/2);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory target: System Info (virtual target)");
		goto cleanup;
	}

    Status = MemoryTarget_Init(&eepromTarget, &eepromDevice, 0, eepromDevice.Size);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory target: EEPROM");
		goto cleanup;
	}

    Status = MemoryTarget_Init(&applicationTarget, &qspiDevice, APP_OFFSET, APP_SIZE);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory target: Application");
		goto cleanup;
	}

    Status = MemoryTarget_Init(&bootloaderTarget, &qspiDevice, BOOTLOADER_OFFSET, BOOTLOADER_SIZE);
	if (Status != XST_SUCCESS) {
		log_error("Failed to initialize memory target: Bootloader");
		goto cleanup;
	}

	const u8 systeminfo[] = "Hello from the systeminfo partition - data will go here, can be plain text, serialized or whatever, the sky is the limit!!!!";
	u32 systeminfoLength = sizeof(systeminfo)/sizeof(systeminfo[0]);
	SysinfoTarget.Write(&SysinfoTarget, 0,systeminfoLength, (u8*)&systeminfo[0]); //    u32 (*Write)(MemoryTarget *self, u32 Offset, u32 Length, const u8 *Buffer);

//////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialize the alt modes with the relevant DFU targets

	log_info("Creating DFU alt modes");
	struct dfu_alt_memoryTarget authentication_Target = {
			.inferfaceDescriptor = iface_dfu_Alt_descriptor_base,
			//first alt interface MUST include functional Descriptor. NEEDS TO BE UP AND DOWNLOAD for DFU UTIL TO WORK
			.functionalDescriptor = dfu_functionalDescriptor0, //uses common functional descriptor. can be changed
			.interfaceStringDescription = "Authentication",
			.memoryDeviceInstance = &authTarget,
			.ManifestationFunction = ManifestationDemoFunction,
			.PreBlockWriteHook = NULL,
			.current_polling_delay = 100,
			.default_polling_delay = 100,
			.DetachHandler = DetachHandler_Reenumerate};

	struct dfu_alt_memoryTarget systemInfo_Target = {
			.inferfaceDescriptor = iface_dfu_Alt_descriptor_base,
			 //DFU-util only considers first functional descriptor, but multiple is within spec.
			// MUST to be configured for each alt mode, as this dfu application uses the bmAttributes flags on device side to allow download or upload.
			// does not need to be unique if capabilities are common.
			.functionalDescriptor = dfu_functionalDescriptor1,
			.interfaceStringDescription = "System info [Read Only]",
			.memoryDeviceInstance = &SysinfoTarget,
			.ManifestationFunction = ManifestationDemoFunction,
			.PreBlockWriteHook = NULL,
			.current_polling_delay = 100,
			.default_polling_delay = 100,
			.DetachHandler = DetachHandler_Reboot};

	struct dfu_alt_memoryTarget eeprom_Target = {
			.inferfaceDescriptor = iface_dfu_Alt_descriptor_base,
			.functionalDescriptor = dfu_functionalDescriptor0,
			.interfaceStringDescription = "EEPROM",
			.memoryDeviceInstance = &eepromTarget,
			.ManifestationFunction = ManifestationDemoFunction,
			.PreBlockWriteHook = NULL,
			.current_polling_delay = 200,
			.default_polling_delay = 200,
			.DetachHandler = NULL};

	struct dfu_alt_memoryTarget qspi_App_Target = {
			.inferfaceDescriptor = iface_dfu_Alt_descriptor_base,
			.functionalDescriptor = dfu_functionalDescriptor2,
			.interfaceStringDescription = "QPSI - Application",
			.memoryDeviceInstance = &applicationTarget,
			.ManifestationFunction = ApplicationManifestation,
			.PreBlockWriteHook = ApplicationBlockWriteHook,
			.current_polling_delay = 400,
			.default_polling_delay = 400,
			.DetachHandler = DetachHandler_Reboot_Application  };

	struct dfu_alt_memoryTarget qspi_Bootloader_Target = {
			.inferfaceDescriptor = iface_dfu_Alt_descriptor_base,
			.functionalDescriptor = dfu_functionalDescriptor0,
			.interfaceStringDescription = "QPSI - Bootloader",
			.memoryDeviceInstance = &bootloaderTarget,
			.ManifestationFunction = ApplicationManifestation,
			.PreBlockWriteHook = ApplicationBlockWriteHook,
			.current_polling_delay = 400,
			.default_polling_delay = 400,
			.DetachHandler = DetachHandler_Reboot_Bootloader};


	// create the list in order they need to be shown.
	struct dfu_alt_memoryTarget * InterfaceObjectlist[] = {
			&authentication_Target,
			&systemInfo_Target,
			&qspi_App_Target,
			&eeprom_Target,
			&qspi_Bootloader_Target,
			NULL }; // MUST BE NULL TERMINATED



//////////////////////////////////////////////////////////////////////////////////////////////////////
// Initialize the USB phy and application

	log_info("Initializing USB PHY");
	Status = DFU_App_initUSB(XPAR_SCUGIC_SINGLE_DEVICE_ID, XPAR_XUSBPS_0_DEVICE_ID, XPAR_XUSBPS_0_INTR);
	if (Status != XST_SUCCESS){
		log_error("Failed to initialize USB");
		goto cleanup;
	}

	log_info("Initializing DFU Application");
	Status = DFU_InitApplication(&InterfaceObjectlist[0]);
	if (Status != XST_SUCCESS){
		log_error("Failed to initialize DFU APP");
		goto cleanup;
	}


	log_info("Running DFU application");
    DFU_RunApplication();

cleanup:
	log_critical("DFU APP critical failure - cleaning up");

    cleanup_platform();
    return 0;
}
u32 ManifestationDemoFunction(struct dfu_context_struct* dfu_context){
	struct dfu_alt_memoryTarget * memorytarget = dfu_context->current_inf;
	return dumpContentsOnManifestation(memorytarget);

}
u32 dumpContentsOnManifestation(struct dfu_alt_memoryTarget * iface) {
#ifdef DISABLE_DUMP_MANIFESTATION
	return XST_SUCCESS;
#endif

	MemoryTarget * dev = iface->memoryDeviceInstance;

	if (!dev->Initialized || !dev->Read) {
		return XST_FAILURE;
	}

	log_notice("Dumping contents as manifestation from device [%s]...\r\n", iface->interfaceStringDescription);

	u8 tempBuffer[64];
	u32 offset = 0;
	u32 targetSize = dev->PartitionSize;

	while (offset < targetSize) {
		u32 length = (targetSize - offset >= 64) ? 64 : (targetSize - offset);
		u32 actualLength = length;

		if (dev->Read(dev, offset, actualLength, tempBuffer) != XST_SUCCESS) {
			break;
		}

		for (u32 i = 0; i < actualLength; i++) {
			u8 ch = tempBuffer[i];
			if (ch == 0x00) {
				printf("_");
			} else if (ch < 32 || ch == 127) {
				printf(".");
			} else {
				printf("%c", ch);
			}
		}

		printf("\r\n");
		offset += actualLength;
	}

	fflush(stdout);
	log_notice("END OF MEMORY DUMP\n");

	return XST_SUCCESS;
}


u32 Init_Peripherals(){

	// REMARK: USB PHY initialization is part of DFU_App due to the initialization complexity.

	u32 status;

	XIicPs_Config *I2C_Config;
	I2C_Config = XIicPs_LookupConfig(I2C_DEVICE_ID);

	status = XIicPs_CfgInitialize(&I2Cbus, I2C_Config, I2C_Config->BaseAddress);
	if(status != XST_SUCCESS) return XST_FAILURE;
	XIicPs_SetSClk(&I2Cbus, I2C_SCLK_RATE);
	if(status != XST_SUCCESS) return XST_FAILURE;

	XQspiPs_Config *QspiConfig;
	QspiConfig = XQspiPs_LookupConfig(QSPI_DEVICE_ID);

	status = XQspiPs_CfgInitialize(QspiInstancePtr, QspiConfig,	QspiConfig->BaseAddress);
	if(status != XST_SUCCESS) return XST_FAILURE;

	/**
	 * other QSPI options are in MemoryDevice_QSPI_Init since they may be device dependent
	 */


	return XST_SUCCESS;
}



 bool QSPI_ERASE_ON_MANIFESTATION = false;
//this hook allows for block modification before writing. can be leveraged for verification or invalidating partitions
// NOTE this is block write and manifestation is done from a task in main.
u32 ApplicationBlockWriteHook(struct dfu_alt_memoryTarget * memorytarget, u8 * blockBuffer, u32 Length, u32 BlockIndex) {
	log_debug("Application pre-write hook for block %d for target [%s]", BlockIndex, memorytarget->interfaceStringDescription);


	// IMPLEMENTED A FULL QSPI CHIP ERASE BY SENDING A BIN of length 5 with 'ERASE' to this hook.
	// Slightly hacky solution but avoids implementing any additional alt modes or vendor commands.
	if(BlockIndex == 0 && Length == 5){
		bool erase =  memcmp(blockBuffer, "ERASE", 5) == 0; //memcmp returns '0' when equal
		if(erase){
			log_notice("Setting full QSPI Erase flag");
			QSPI_ERASE_ON_MANIFESTATION = true;
		}
		// currently no way to skip the write itself with return args for this code path. it will still overwrite the 5 bytes. But since a full erase follows that is OK.
		return XST_SUCCESS;
	}


	// Block zero is special for the QSPI, we will erase the full partition here. Depending on your driver and erase, it makes sense to make sure your partition is block aligned.
	if (BlockIndex == 0) {
		u32 erasureTimeEstimate = 100*APP_SIZE_32K_BLOCKS;
		log_notice("Handling housekeeping before writing new firmware");
		log_info("Invalidating current partition");

		u32  PartitionMagicValue = 0; // set all to zero
		memorytarget->memoryDeviceInstance->Write(memorytarget->memoryDeviceInstance, 0x24, 4, (u8 *)&PartitionMagicValue ); //    u32 (*Write)(MemoryDevice *self, u32 Offset, u32 Length, const u8 *Buffer);


		log_notice("Erasing partition - This may take up to 1-2 minutes"); //can be made dynamic for better reporting

		u32 PartitionLength = memorytarget->memoryDeviceInstance->PartitionSize;
		u32 PartitionOffset = memorytarget->memoryDeviceInstance->PartitionOffset;

		// long running operation, so set that to a lower polling frequency. GetStatus is ISR based.
		// First poll will be short due to the default being used when block sync is triggered.
		memorytarget->current_polling_delay = erasureTimeEstimate/5;

		u32 Result = memorytarget->memoryDeviceInstance->memoryDevice->Erase(memorytarget->memoryDeviceInstance->memoryDevice, PartitionOffset, PartitionLength);

		// Set back to default
		memorytarget->current_polling_delay = memorytarget->default_polling_delay;

		if(Result != XST_SUCCESS){
			log_warning("Error erasing");
			return XST_FAILURE;
		}

		// Block zero for an application partition will contain the Bootrom magic value. On block 0 we invalidate it so we can set it back to the magic value on manifestation
		// This is the most basic incomplete firmware prevention. Only on the manifestation where we supposedly validate the image do we write it to the magic value.

		log_warning("Invalidating Xilinx Partition Header before write");
		*(uint32_t *)(blockBuffer + 0x24) = 0xFFFFFFFF; //set to all 1, so flash write can be done without sector erase (bit 1 -> 0 is ok without erase);

		return XST_SUCCESS;
	}


	return XST_SUCCESS;
}

u32 ApplicationManifestation(struct dfu_context_struct* dfu_context){

	struct dfu_alt_memoryTarget * memorytarget = dfu_context->current_inf;

	// Handle chip erasure triggered by magic BIN file
	if (QSPI_ERASE_ON_MANIFESTATION) {
		QSPI_ERASE_ON_MANIFESTATION = false;

		// long running operation, so set that to a lower polling frequency. GetStatus is ISR based.
		memorytarget->current_polling_delay = 10000;

		log_warning("Erasing full QSPI - Typically takes up to 80 seconds (max 400 seconds)");
		//leveraging the erase function. It contains a check for Offset = 0 and Length = Chip size to trigger a chip erase.
		memorytarget->memoryDeviceInstance->memoryDevice->Erase(memorytarget->memoryDeviceInstance->memoryDevice, 0,
				memorytarget->memoryDeviceInstance->memoryDevice->Size);

		log_notice("Erasing chip done");
		memorytarget->current_polling_delay = memorytarget->default_polling_delay;
		return XST_SUCCESS;

	}

	memorytarget->current_polling_delay = 3000; // set polling time for manifestation. First may be the default due to only setting it when it is running.

	log_notice("Validating partition [emulation] - time est. 5s");
	bool image_valid = true; //validation logic here
#ifdef SIMULATE_INVALID_FW
	image_valid = false;
#endif

	usleep(5*1000*1000);
	if(!image_valid){
		DFU_assert_error(dfu_context, DFU_STATUS_ERROR_VERIFY, 0); //we can throw an error here if we want to.
		// if no error is set, the layer will use XST_FAILURE for to go into error.
		return XST_FAILURE;
	}


	log_notice("Writing magic word to partition header");
	u32  PartitionMagicValue = 0x584C4E58; // 'XNLX'
	memorytarget->memoryDeviceInstance->Write(memorytarget->memoryDeviceInstance, 0x24, 4, (u8 *)&PartitionMagicValue); //    u32 (*Write)(MemoryDevice *self, u32 Offset, u32 Length, const u8 *Buffer);
	memorytarget->current_polling_delay = memorytarget->default_polling_delay;



	// we supposedly validate it by dumping contents on serial --> nice for debugging with plain text files
	dumpContentsOnManifestation(memorytarget);

	log_notice("Manifestation done");
	return XST_SUCCESS;
}

void Reboot_now(){
	// Unlock SLCR
	Xil_Out32(REG_SLCR_UNLOCK, SLCR_UNLOCK_KEY);

	// Trigger soft reset
	Xil_Out32(REG_SLCR_PSS_RST_CTRL, 0x1);
}



u32 DetachHandler_Reboot(struct dfu_context_struct* dfu_context){
	log_critical("Rebooting system in 3 seconds\n");
	usleep(3*1000*1000);
	log_critical("Rebooting now");

	XUsbPs_Stop(dfu_context->InstancePtr);
	usleep(10000);

	Reboot_now();
	return XST_SUCCESS;
}
u32 DetachHandler_Reboot_Application(struct dfu_context_struct* dfu_context){
	log_critical("Rebooting into application in 3 seconds");

	log_info("Setting multiboot to 0x%08X", (APP_OFFSET >>15)); // needs >>15 for 32K stride
	Xil_Out32(REG_XDCFG_UNLOCK, XDCFG_UNLOCK_DATA);
	usleep(100);
	Xil_Out32(REG_MULTIBOOT, APP_OFFSET >> 15);


	usleep(2*1000*1000);
    u32 multiboot_address = Xil_In32(REG_MULTIBOOT) & 0xFFF;
	log_critical("Attempting reboot from 0x%08X", multiboot_address);
	usleep(1*1000*1000);


	XUsbPs_Stop(dfu_context->InstancePtr);
	usleep(10000);

	Reboot_now();
	return XST_SUCCESS;
}

u32 DetachHandler_Reboot_Bootloader(struct dfu_context_struct* dfu_context){
	log_critical("Rebooting into Bootloader in 3 seconds");
	log_info("Setting multiboot to 0x%08X", (BOOTLOADER_OFFSET >>15));

	Xil_Out32(REG_XDCFG_UNLOCK, XDCFG_UNLOCK_DATA); //unlock XDCFG
	usleep(100);
	Xil_Out32(REG_MULTIBOOT, BOOTLOADER_OFFSET >> 15);

	usleep(2*1000*1000);
    u32 multiboot_address = Xil_In32(REG_MULTIBOOT) & 0xFFF;
	log_critical("Attempting reboot from 0x%08X", multiboot_address);
	usleep(1*1000*1000);

	XUsbPs_Stop(dfu_context->InstancePtr);
	usleep(10000);

	Reboot_now();

	return XST_SUCCESS;
}

u32 DetachHandler_Reenumerate(struct dfu_context_struct* dfu_context) {
	log_notice("Re-enumerating from detach handler");

	DFU_Reenumerate(dfu_context);
	return XST_SUCCESS;
}

