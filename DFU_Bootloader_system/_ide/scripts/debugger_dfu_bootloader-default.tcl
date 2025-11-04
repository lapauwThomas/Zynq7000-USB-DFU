# Usage with Vitis IDE:
# In Vitis IDE create a Single Application Debug launch configuration,
# change the debug type to 'Attach to running target' and provide this 
# tcl script in 'Execute Script' option.
# Path of this script: C:\WorkingDir\ZYNQ_DFU\ZYNQ_USB_DFU_FW\DFU_Bootloader_system\_ide\scripts\debugger_dfu_bootloader-default.tcl
# 
# 
# Usage with xsct:
# To debug using xsct, launch xsct and run below command
# source C:\WorkingDir\ZYNQ_DFU\ZYNQ_USB_DFU_FW\DFU_Bootloader_system\_ide\scripts\debugger_dfu_bootloader-default.tcl
# 
connect -url tcp:127.0.0.1:3121
targets -set -nocase -filter {name =~"APU*"}
rst -system
after 3000
targets -set -filter {jtag_cable_name =~ "Digilent JTAG-HS1 210512180081" && level==0 && jtag_device_ctx=="jsn-JTAG-HS1-210512180081-13722093-0"}
fpga -file C:/WorkingDir/ZYNQ_DFU/ZYNQ_USB_DFU_FW/DFU_Bootloader/_ide/bitstream/AX7Z010B_board_wrapper.bit
targets -set -nocase -filter {name =~"APU*"}
loadhw -hw C:/WorkingDir/ZYNQ_DFU/ZYNQ_USB_DFU_FW/AX7Z010B_board_wrapper/hw/AX7Z010B_board_wrapper.xsa -mem-ranges [list {0x40000000 0xbfffffff}] -regs
configparams force-mem-access 1
targets -set -nocase -filter {name =~"APU*"}
source C:/WorkingDir/ZYNQ_DFU/ZYNQ_USB_DFU_FW/DFU_Bootloader/_ide/psinit/ps7_init.tcl
ps7_init
ps7_post_config
targets -set -nocase -filter {name =~ "*A9*#0"}
dow C:/WorkingDir/ZYNQ_DFU/ZYNQ_USB_DFU_FW/DFU_Bootloader/Debug/DFU_Bootloader.elf
configparams force-mem-access 0
bpadd -addr &main
