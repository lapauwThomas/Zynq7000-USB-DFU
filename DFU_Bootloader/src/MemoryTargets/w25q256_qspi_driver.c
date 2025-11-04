
/*
  Generated: 2025-10-23 16:28:06 UTC
  Disclaimer: This code was written using GitHub Copilot; it may have been edited, but the code has been checked.
*/

#include "w25q256_qspi_driver.h"
#include "sleep.h"   /* usleep */
#include <string.h>


/* Geometry */
#define W25Q256_PAGE_SIZE              256u
#define W25Q256_BLOCK32K_SIZE          (32u * 1024u)
#define W25Q256_SIZE          			0x2000000

/* Opcodes (1-1-1) */
#define CMD_WREN                       0x06u
#define CMD_RDSR1                      0x05u
#define CMD_RDSR2                      0x35u
#define CMD_READ_DATA_3B  				0x03
#define CMD_READ_DATA_4B  				0x13
#define CMD_PAGE_PROGRAM_3B            0x02u
#define CMD_PAGE_PROGRAM_4B            0x02u
#define CMD_BLOCK_ERASE_32K_3B         0x52u
#define CMD_BLOCK_ERASE_32K_4B         0x20u
#define CMD_EN4B                       0xB7u
#define CMD_EX4B                       0xE9u

#define CMD_CHIP_ERASE            		0xC7u

#define CMD_EXTADDR_WRITE             0xC5u

#define CMD_RESET_ENABLE               0x66u
#define CMD_RESET_DEVICE               0x99u
/* Status bits */
#define SR1_WIP_MASK                   0x01u
#define SR1_WEL_MASK                   0x02u

#define CMD_JEDEC_ID   0x9Fu
#define CMD_RDSR2      0x35u
#define CMD_RDSR3      0x15u

/* Internal chunking */
#define READ_CHUNK_BYTES               256u   /* small stack footprint */
#define TIMEOUT_WIP_PAGE_US            (500u * 1000u)   /* 500 ms per page */
#define TIMEOUT_WIP_ERASE32K_US        (4000u * 1000u)  /* 4 s per 32K block */
#define TIMEOUT_WIP_CHIP_ERASE        (400*1000u * 1000u)  /* 400 seconds max */

#define TIMEOUT_RESET_US               (100u * 1000u)   /* up to 100 ms */
#define WAIT_AFTER_RESET_US            (200u)           /* settle before polling */

/* Internal helpers */
static inline u32 min_u32(u32 a, u32 b) { return (a < b) ? a : b; }

static u32 qspi_enter_4byte(W25Q256_QSPI_DeviceContext *ctx);
static u32 qspi_write_enable(W25Q256_QSPI_DeviceContext *ctx);

static u32 qspi_wait_wip_clear(W25Q256_QSPI_DeviceContext *ctx, u32 timeout_us);
static u32 build_cmd_addr(u8 *buf, u8 cmd, u32 addr, u8 is4b);

static u32 qspi_read_register(W25Q256_QSPI_DeviceContext *ctx, u8 opcode, u8 *val);
static u32 qspi_write_register(W25Q256_QSPI_DeviceContext *ctx, u8 opcode, u8 val);

static u32 qspi_read_jedec(W25Q256_QSPI_DeviceContext *ctx, u8 id[3]);

static u32 W25Q256_Reset(W25Q256_QSPI_DeviceContext *ctx);
/* Public API */
u32 W25Q256_block_unlock(W25Q256_QSPI_DeviceContext *ctx);

//#define USE_4B_MODE //does not work

u32 W25Q256_Init(W25Q256_QSPI_DeviceContext *ctx)
{
    if (ctx == NULL || ctx->QspiHandle == NULL) return XST_INVALID_PARAM;
    ctx->Is4ByteMode = 0u;


     u32 st;
     st = W25Q256_Reset(ctx);
     if (st != XST_SUCCESS) return st;
     u8 id[3];

     qspi_read_jedec(ctx, id);
     //     xil_printf("JEDEC ID: %02X %02X %02X\n\r", id[0], id[1], id[2]);
	 if (id[0] != 0xEF) {
		 return XST_DEVICE_NOT_FOUND;
	 }

     st = qspi_write_enable(ctx);
     if (st != XST_SUCCESS) return st;

     st =  W25Q256_block_unlock(ctx);
     if(st != XST_SUCCESS) return st;

     /**
      * Could not get 4B mode working after a few hours of debugging. So keeping to 3B mode, with the extended address.
      * So falling back to 3B with ext_addr register. Seems to work.
      */

#ifdef USE_4B_MODE
     st = qspi_enter_4byte(ctx);
     if(st != XST_SUCCESS) return st;
#endif

    return st;
}

u32 W25Q256_Read(W25Q256_QSPI_DeviceContext *ctx, u32 Offset, u32 Length, u8 *Buffer)
{
    if (!ctx || !ctx->QspiHandle || !Buffer) return XST_INVALID_PARAM;

    u8 ext_addr =  (Offset>>24) & 0xFF;
	u32 st = qspi_write_register(ctx, CMD_EXTADDR_WRITE, ext_addr);
    if(st != XST_SUCCESS) return st;

    while (Length) {
        u32 chunk = min_u32(Length, READ_CHUNK_BYTES);
        /* TX header + dummy tx for clocks, RX captures header+data */
        u8 tx[1 + 4 + READ_CHUNK_BYTES] = {0};
        u8 rx[sizeof(tx)] = {1};

        memset(rx, 1, sizeof(rx));  // initialize all to 0x01 DEBUGGING

        if(!ctx->Is4ByteMode){
        	u8 ext_addr_new =  (Offset>>24) & 0xFF;
        	if(ext_addr != ext_addr_new){
        		ext_addr = ext_addr_new;
            	u32 st = qspi_write_register(ctx, CMD_EXTADDR_WRITE, ext_addr);
                if(st != XST_SUCCESS) return st;
        	}
        }

        u8 cmd = ctx->Is4ByteMode ? CMD_READ_DATA_4B : CMD_READ_DATA_3B;

        u32 hdr = build_cmd_addr(tx, cmd, Offset, ctx->Is4ByteMode);
        u32 total = hdr + chunk;
        s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, rx, total);
        if (rc != XST_SUCCESS) return XST_FAILURE;

        memcpy(Buffer, &rx[hdr], chunk);

        Buffer += chunk;
        Offset += chunk;
        Length -= chunk;
        usleep(100);

    }

    return XST_SUCCESS;
}

u32 W25Q256_Write(W25Q256_QSPI_DeviceContext *ctx, u32 Offset, u32 Length, const u8 *Buffer)
{
    if (!ctx || !ctx->QspiHandle || !Buffer) return XST_INVALID_PARAM;

    u8 ext_addr =  (Offset>>24) & 0xFF;


    while (Length) {
        u32 page_off = Offset % W25Q256_PAGE_SIZE;
        u32 room_in_page = W25Q256_PAGE_SIZE - page_off;
        u32 chunk = min_u32(Length, room_in_page);

        u32 st = qspi_write_enable(ctx);
        if (st != XST_SUCCESS) return st;

        u8 hdrbuf[1 + 4];

        if(!ctx->Is4ByteMode){
        	u8 ext_addr_new =  (Offset>>24) & 0xFF;
        	if(ext_addr != ext_addr_new){
        		ext_addr = ext_addr_new;
            	u32 st = qspi_write_register(ctx, CMD_EXTADDR_WRITE, ext_addr);
                if(st != XST_SUCCESS) return st;
        	}
        }


        u8 cmd = ctx->Is4ByteMode ? CMD_PAGE_PROGRAM_4B : CMD_PAGE_PROGRAM_3B;
        u32 hdr = build_cmd_addr(hdrbuf, cmd, Offset, ctx->Is4ByteMode);

        /* Assemble one contiguous TX buffer: header + data */
        u8 tx[1 + 4 + W25Q256_PAGE_SIZE];
        memcpy(tx, hdrbuf, hdr);
        memcpy(&tx[hdr], Buffer, chunk);

        s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, NULL, hdr + chunk);
        if (rc != XST_SUCCESS) return XST_FAILURE;

        st = qspi_wait_wip_clear(ctx, TIMEOUT_WIP_PAGE_US);
        if (st != XST_SUCCESS) return st;

        Buffer += chunk;
        Offset += chunk;
        Length -= chunk;


    }

    return XST_SUCCESS;
}

/*
  Erases a byte range using 32 KiB block erase (0x52).
  Requirements (no clamping performed):
  - Offset must be a multiple of 32 KiB
  - Length must be a multiple of 32 KiB
*/
u32 W25Q256_Erase(W25Q256_QSPI_DeviceContext *ctx, u32 Offset, u32 Length)
{
    if (!ctx || !ctx->QspiHandle) return XST_INVALID_PARAM;
    if (Length == 0u) return XST_SUCCESS;

    if ((Offset % W25Q256_BLOCK32K_SIZE) != 0u) return XST_INVALID_PARAM;
    if ((Length % W25Q256_BLOCK32K_SIZE) != 0u) return XST_INVALID_PARAM;

    if(Offset == 0 && Length == W25Q256_SIZE){
        u32 st = qspi_write_enable(ctx);
        if (st != XST_SUCCESS) return st;

        u8 tx[] = {CMD_CHIP_ERASE};
        s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, NULL, 1);
        if (rc != XST_SUCCESS) return XST_FAILURE;

        st = qspi_wait_wip_clear(ctx, TIMEOUT_WIP_CHIP_ERASE);
        return st;


    }

    u32 blocks = Length / W25Q256_BLOCK32K_SIZE;

    u8 ext_addr =  (Offset>>24) & 0xFF;
	u32 st = qspi_write_register(ctx, CMD_EXTADDR_WRITE, ext_addr);
    if(st != XST_SUCCESS) return st;

    for (u32 i = 0; i < blocks; ++i) {
        u32 addr = Offset + i * W25Q256_BLOCK32K_SIZE;

        u32 st = qspi_write_enable(ctx);
        if (st != XST_SUCCESS) return st;

        if(!ctx->Is4ByteMode){
        	u8 ext_addr_new =  (addr>>24) & 0xFF;
        	if(ext_addr != ext_addr_new){
        		ext_addr = ext_addr_new;
            	u32 st = qspi_write_register(ctx, CMD_EXTADDR_WRITE, ext_addr);
                if(st != XST_SUCCESS) return st;
        	}
        }


        u8 cmd = ctx->Is4ByteMode ? CMD_BLOCK_ERASE_32K_4B : CMD_BLOCK_ERASE_32K_3B;

        u8 tx[1 + 4];
        u32 hdr = build_cmd_addr(tx, cmd, addr, ctx->Is4ByteMode);
        s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, NULL, hdr);
        if (rc != XST_SUCCESS) return XST_FAILURE;

        st = qspi_wait_wip_clear(ctx, TIMEOUT_WIP_ERASE32K_US);
        if (st != XST_SUCCESS) return st;

    }

    return XST_SUCCESS;
}




/* Internal helpers */
//mar
static u32 __attribute__((unused)) qspi_enter_4byte(W25Q256_QSPI_DeviceContext *ctx)
{


    u8 tx = CMD_EN4B;
    s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, &tx, NULL, 1);
    if (rc != XST_SUCCESS) return XST_FAILURE;

    /* Verify SR3 (or the appropriate status/reg) indicates 4-byte mode */
    u8 sr3 = 0;
    u32 st = qspi_read_register(ctx, CMD_RDSR3, &sr3);
    if (st != XST_SUCCESS){
    	return st;
    }

    ctx->Is4ByteMode = 1u;
    return XST_SUCCESS;
}

static u32 qspi_write_enable(W25Q256_QSPI_DeviceContext *ctx)
{
    u8 tx = CMD_WREN;
    s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, &tx, NULL, 1);
    if (rc != XST_SUCCESS) return XST_FAILURE;

    /* Confirm WEL */
    for (u32 i = 0; i < 1000u; ++i) {
        u8 sr1 = 0;
        u32 st = qspi_read_register(ctx, CMD_RDSR1, &sr1);
        if (st != XST_SUCCESS) return st;
        if (sr1 & SR1_WEL_MASK) return XST_SUCCESS;
        usleep(50);
    }
    return XST_FAILURE;
}

//static u32 qspi_read_sr1(W25Q256_QSPI_DeviceContext *ctx, u8 *sr1)
//{
//    u8 tx[2] = { CMD_RDSR1, 0x00 };
//    u8 rx[2] = { 0, 0 };
//    s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, rx, sizeof(tx));
//    if (rc != XST_SUCCESS) return XST_FAILURE;
//    *sr1 = rx[1];
//    return XST_SUCCESS;
//}

static u32 qspi_wait_wip_clear(W25Q256_QSPI_DeviceContext *ctx, u32 timeout_us)
{
    u32 elapsed = 0;
    while (elapsed < timeout_us) {
//        xil_printf(".");
        u8 sr1 = 0;
        u32 st = qspi_read_register(ctx, CMD_RDSR1, &sr1);
        if (st != XST_SUCCESS) return st;
        if ((sr1 & SR1_WIP_MASK) == 0u){
//        	 xil_printf("WAIT DONE \r\n");
        	return XST_SUCCESS;
        }
        usleep(50);
        elapsed += 50;

    }
    return XST_FAILURE;
}

static u32 build_cmd_addr(u8 *buf, u8 cmd, u32 addr, u8 is4b)
{
    buf[0] = cmd;
    if (is4b) {
        buf[1] = (u8)((addr >> 24) & 0xFFu);
        buf[2] = (u8)((addr >> 16) & 0xFFu);
        buf[3] = (u8)((addr >> 8)  & 0xFFu);
        buf[4] = (u8)((addr >> 0)  & 0xFFu);
        return 1u + 4u;
    } else {
        buf[1] = (u8)((addr >> 16) & 0xFFu);
        buf[2] = (u8)((addr >> 8)  & 0xFFu);
        buf[3] = (u8)((addr >> 0)  & 0xFFu);
        return 1u + 3u;
    }
}
u32 W25Q256_Reset(W25Q256_QSPI_DeviceContext *ctx)
{
    if (!ctx || !ctx->QspiHandle) return XST_INVALID_PARAM;

    /* Send Reset Enable then Reset */
    u8 tx = CMD_RESET_ENABLE;
    s32 rc = XQspiPs_PolledTransfer(ctx->QspiHandle, &tx, NULL, 1);
    if (rc != XST_SUCCESS) return XST_FAILURE;

    tx = CMD_RESET_DEVICE;
    rc = XQspiPs_PolledTransfer(ctx->QspiHandle, &tx, NULL, 1);
    if (rc != XST_SUCCESS) return XST_FAILURE;

    /* Give the device time to restart its internal state machines */
    usleep(WAIT_AFTER_RESET_US);

    /* Poll until device responds and WIP clears */
    u32 waited = 0;
    while (waited < TIMEOUT_RESET_US) {
        u8 sr1 = 0;
        u32 st = qspi_read_register(ctx, CMD_RDSR1, &sr1);
        if (st == XST_SUCCESS && (sr1 & SR1_WIP_MASK) == 0u) {
            /* After reset, device is back to 3-byte addressing */
            ctx->Is4ByteMode = 0u;
            return XST_SUCCESS;
        }
        usleep(50);
        waited += 50;
    }

    return XST_FAILURE;
}

u32 W25Q256_block_unlock(W25Q256_QSPI_DeviceContext *ctx)
{
    if (!ctx || !ctx->QspiHandle) return XST_INVALID_PARAM;

    /* Send Reset Enable then Reset */
    u8 tx = 0x98;
    u32 st = XQspiPs_PolledTransfer(ctx->QspiHandle, &tx, NULL, 1);
    return st;

}


static u32 qspi_read_register(W25Q256_QSPI_DeviceContext *ctx, u8 opcode, u8 *val)
{
    u8 tx[2] = { opcode, 0x00 };
    u8 rx[2] = {0};
    u32 st = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, rx, sizeof(tx));
    if (st != XST_SUCCESS) return XST_FAILURE;
    *val = rx[1];
    return XST_SUCCESS;
}
static u32 qspi_write_register(W25Q256_QSPI_DeviceContext *ctx, u8 opcode, u8 val)
{
    u32 st = qspi_write_enable(ctx);
    if (st != XST_SUCCESS) return st;


    u8 tx[2] = { opcode, val };

    st = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, NULL, sizeof(tx));
    if (st != XST_SUCCESS) return XST_FAILURE;

    return XST_SUCCESS;
}

static u32 qspi_read_jedec(W25Q256_QSPI_DeviceContext *ctx, u8 id[3])
{
    u8 tx[4] = { CMD_JEDEC_ID, 0x00, 0x00, 0x00 };
    u8 rx[4] = {0};
    u32 st = XQspiPs_PolledTransfer(ctx->QspiHandle, tx, rx, sizeof(tx));
    if (st != XST_SUCCESS) return XST_FAILURE;
    id[0] = rx[1]; id[1] = rx[2]; id[2] = rx[3];
    return XST_SUCCESS;
}
