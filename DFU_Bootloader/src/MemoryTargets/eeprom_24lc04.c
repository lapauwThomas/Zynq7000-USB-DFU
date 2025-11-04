// DISCLAIMER: This code was generated using GitHub Copilot model.
// The code was inspected, tested, and may have been rewritten in certain areas.
// No warranty given. This code is provided under a copyleft license due to AI-generated content.
#include "eeprom_24lc04.h"

#include "sleep.h"


#define EEPROM_WRITE_CYCLE_US 5000
#define ERASEVALUE 0x00


void Eeprom24LC04_Init(EEPROM_24LC04_Handle *dev, XIicPs *iic, uint8_t address) {
	dev->i2c_deviceHandle.BusHandle = iic;
	dev->i2c_deviceHandle.Address = address;
	dev->page = 0;
}

static uint8_t EepromGetBlockAddress(uint16_t mem_addr, uint8_t base_addr) {
	// 24LC04 has two blocks: 0x00-0xFF (block 0), 0x100-0x1FF (block 1)
	return (mem_addr < 0x100) ? base_addr : (base_addr | 0x01);
}

int Eeprom24LC04_Write(EEPROM_24LC04_Handle *dev, uint16_t mem_addr, const uint8_t *data, uint16_t len) {
	uint16_t to_write = len;
	uint16_t offset = 0;
	int status = XST_SUCCESS;
	while (to_write > 0) {
		uint16_t page_offset = mem_addr % EEPROM_24LC04_PAGE_SIZE;
		uint16_t bytes_this_page = EEPROM_24LC04_PAGE_SIZE - page_offset;
		if (bytes_this_page > to_write)
			bytes_this_page = to_write;

		uint8_t block_addr = EepromGetBlockAddress(mem_addr, dev->i2c_deviceHandle.Address);
		uint8_t write_buf[1 + EEPROM_24LC04_PAGE_SIZE];
		write_buf[0] = mem_addr & 0xFF;

		//consider rewriting with memcpy
		for (int i = 0; i < bytes_this_page; i++)
			write_buf[1 + i] = data[offset + i];

		status = XIicPs_MasterSendPolled(dev->i2c_deviceHandle.BusHandle, write_buf, 1 + bytes_this_page, block_addr);
		if (status != XST_SUCCESS) return status;
		while (XIicPs_BusIsBusy(dev->i2c_deviceHandle.BusHandle));
		usleep(EEPROM_WRITE_CYCLE_US); // EEPROM write cycle time

		mem_addr += bytes_this_page;
		offset   += bytes_this_page;
		to_write -= bytes_this_page;
	}
	return XST_SUCCESS;
}

int Eeprom24LC04_Read(EEPROM_24LC04_Handle *dev, uint16_t mem_addr, uint8_t *data, uint16_t len) {
	uint16_t to_read = len;
	uint16_t offset = 0;
	int status = XST_SUCCESS;
	while (to_read > 0) {
		uint16_t block_remain = 0x100 - (mem_addr % 0x100); // block boundary
		uint16_t bytes_this_block = (to_read < block_remain) ? to_read : block_remain;

		uint8_t block_addr = EepromGetBlockAddress(mem_addr, dev->i2c_deviceHandle.Address);
		uint8_t addr_byte = mem_addr & 0xFF;

		status = XIicPs_MasterSendPolled(dev->i2c_deviceHandle.BusHandle, &addr_byte, 1, block_addr);
		if (status != XST_SUCCESS) return status;
		while (XIicPs_BusIsBusy(dev->i2c_deviceHandle.BusHandle));

		status = XIicPs_MasterRecvPolled(dev->i2c_deviceHandle.BusHandle, &data[offset], bytes_this_block, block_addr);
		if (status != XST_SUCCESS) return status;
		while (XIicPs_BusIsBusy(dev->i2c_deviceHandle.BusHandle));

		mem_addr += bytes_this_block;
		offset   += bytes_this_block;
		to_read  -= bytes_this_block;
	}
	return XST_SUCCESS;
}


int Eeprom24lc04_Erase(EEPROM_24LC04_Handle *dev, uint32_t Offset, uint32_t Length) {
    uint32_t to_erase = Length;
    uint32_t offset = 0;
    int status = XST_SUCCESS;

    while (to_erase > 0) {
        uint16_t mem_addr = Offset + offset;
        uint16_t page_offset = mem_addr % EEPROM_24LC04_PAGE_SIZE;
        uint16_t bytes_this_page = EEPROM_24LC04_PAGE_SIZE - page_offset;
        if (bytes_this_page > to_erase)
            bytes_this_page = to_erase;

        uint8_t block_addr = EepromGetBlockAddress(mem_addr, dev->i2c_deviceHandle.Address);
        uint8_t write_buf[1 + EEPROM_24LC04_PAGE_SIZE];
        write_buf[0] = mem_addr & 0xFF;

		//consider rewriting with memcpy
        for (int i = 0; i < bytes_this_page; i++)
            write_buf[1 + i] = ERASEVALUE; // Erase by writing 0xFF

        status = XIicPs_MasterSendPolled(dev->i2c_deviceHandle.BusHandle, write_buf, 1 + bytes_this_page, block_addr);
        if (status != XST_SUCCESS) return status;
        while (XIicPs_BusIsBusy(dev->i2c_deviceHandle.BusHandle));
        usleep(EEPROM_WRITE_CYCLE_US);

        offset += bytes_this_page;
        to_erase -= bytes_this_page;
    }

    return XST_SUCCESS;

}
