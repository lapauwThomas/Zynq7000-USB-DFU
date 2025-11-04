# ZYNQ USB DFU Bootloader Demonstrator

This repository contains code for a USB DFU 1.1 implementation. It has been implemented according to the spec and has been somewhat inspired by the [Xilinx USB DFU example for the Xilinx Ultrascale](https://github.com/Xilinx/embeddedsw/blob/master/XilinxProcessorIPLib/drivers/usbpsu/examples/xusb_dfu_example.c). The code has been written for an Alinx AX7Z010B platform on vivado 2022.1. This is only the bootloader itself without any support for detaching or rebooting into an app (or vice-versa).

Maximal compatibility with [dfu-util](https://dfu-util.sourceforge.net/) has been attempted. As such, certain minimal additions slightly out of spec (e.g. extra ZLPs) have been implemented.

A lot of abstraction has been implemented to make porting and tailoring to new platforms and use-cases easier. Support for custom strings, custom memory targets and handlers has been added. The code is farly self explanatory and has comments for the less obvious things.

## Features & Limitations
### Features
* Alternate descriptors: allows for multiple memory targets to be written for a single device
* Abstraction for partitions and memory devices for easy porting to other platforms
* Custom manifestation handler per alternate descriptor
* Pre-write block hook to validate or modify block data before writing. E.g. Partition erasure, boot invalidation until manifestation
* Custom detach handlers (see dfu-util quirks)
* Demo for QSPI chip erase using magic value bin-file ('ERASE') written to application partition
* Support for dynamic serials. e.g. from non-volatile data or from a MAC/Serial IC.
* Colored serial logging, and define based per-file log levels based on a port of [Seethe](https://github.com/jnguyen1098/seethe)

### Limitations
* QSPI Partition size is best kept to a multiple of the Erase sector/block size (now set to 32K, but is chip/driver dependent)
* No manifestation into application (design choice). Can be leveraged via custom detach handler
* Device drivers were prompt-engineered due to time constraints, but were tested and functionally validated.
* Re-enumeration seems broken. Fix for the future (or send a pull request)
* No validation and authentication. This can be done by writing data to the the authentication partition which will be used during the manifestation process.
* System info partition target does not provide data.

### Remarks
* The app is mainly interrupt based. Both imposed by the XUsbPS driver and the requirement of responses to a dfu_getstatus request at any time. Only uploading, block downloads and manifestation are offloaded to the main loop as a task queue.

## Quirks & Limitations of dfu-util

In the development process, a few quirks in dfu-util were noticed. Below is a non-comprehensive list.
* Vendor error strings are unsupported. The option for custom vendor errors is implemented.
* A DFU implementation can provide a *functional descriptor* per alternate mode according to the spec. However, only the first one is seemingly considered by dfu-util. The firmware should still declare one for each alt-mode, as it will use the flags to block upload and download when appropriate, and will reply errors to dfu-util in those unsupported cases. This means that the first *functional descriptor* should be the sum of the flags of the following functional descriptors. In some cases a stub with all flags set may be appropriate. This also forces Block-size to be shared between ALL alternate modes.

* dfu-util does like some extra unnecessary Zero Length Packets (ZLP) that are not covered by the spec to make the process run smoothly. These have been added but may fall outside of spec with other tools.
* dfu-util targets a DFU-DETACH requsts (even in dfu mode) to an alternate mode. This can (and has) been leveraged to support both a re-enumeration and a reboot on different alternate modes.

## Usage
### Firmware steps (abridged)
1. Port the Vivado Hardware design to your platform. You can use `VIVADO_2022.1_BD_EXPORT/AX7Z010B_board.tcl` as a base.
2. Export hardware to Vitis.
3. Configure the app:
    * `main.c` --> Global configuration of the app with the alt mode definitions, memory partitions and devices, hooks and handlers.
    * `DFU_App_Descriptors.h` --> USB headers and strings.
    * `memoryTargetDefinitions.h` --> Constants for partition sizing for this demo. With some macros to check boundaries.
    * `DFU_VENDOR_ERRORS.h` --> Custom vendor error strings (unsupported by dfu-util)
    * `MemoryTargets/*`  --> Drivers, wrappers and abstraction for memory devices. 

The demo has 5 alternate modes configured. With different targets to demonstrate capabilities.
* **Alt 0:** A virtual authentication partition (read and write capable) implemented using virtual memory (Array in Ram)
* **Alt 1:** A virtual read only system info partition implemented using virtual memory (Array in Ram)
* **Alt 2:** A download capable application partition on the QSPI at the beginning. Upload is disabled to demonstrate FW dump 'prevention'.
* **Alt 3:** A read and write EEPROM partition with the I2C chip. The total size is smaller than a block size, but boundaries are checked.
* **Alt 4:** A bootloader QSPI partition at the end of the QSPI. 


### Demo with dfu-util
#### Listing devices
```
.\dfu-util.exe -d 03fd:0500 -l
```
Gives
```
Found DFU: [03fd:0500] ver=0100, devnum=55, cfg=1, intf=0, path="1-4.2", alt=4, name="QPSI - Bootloader", serial="CUSTOM_SERIAL"
Found DFU: [03fd:0500] ver=0100, devnum=55, cfg=1, intf=0, path="1-4.2", alt=3, name="EEPROM", serial="CUSTOM_SERIAL"
Found DFU: [03fd:0500] ver=0100, devnum=55, cfg=1, intf=0, path="1-4.2", alt=2, name="QPSI - Application", serial="CUSTOM_SERIAL"
Found DFU: [03fd:0500] ver=0100, devnum=55, cfg=1, intf=0, path="1-4.2", alt=1, name="System info [Read Only]", serial="CUSTOM_SERIAL"
Found DFU: [03fd:0500] ver=0100, devnum=55, cfg=1, intf=0, path="1-4.2", alt=0, name="Authentication", serial="CUSTOM_SERIAL"
```

#### Detaching
```
.\dfu-util.exe -v -v -d 03fd:0500 -e -a 0
```
Detaching targets leads to the following behavior:
* **Alt 0:** USB Re-enumeration (seems broken)
* **Alt 1:** System reboot (soft reset via SLCR)
* **Alt 2:** Rebooting from the application partition via the multiboot register.
* **Alt 3:** (Nothing)
* **Alt 4:** Rebooting from the bootloader partition via the multiboot register.



#### Downloading application (Host to device)
```
.\dfu-util.exe -v -v -d 03fd:0500 -a 2 -D .\application.bin
```
#### Downloading bootloader (Host to device)
```
.\dfu-util.exe -v -v -d 03fd:0500 -a 3 -D .\bootloader.bin
```

#### Uploading (Device to host)
```
\.\dfu-util.exe -v -v -d 03fd:0500 -a 4 -U .\readback.bin
```


