#include "disk.h"

#include "utils/util.h"
#include "vga.h"

// Wait for the disk to be ready
static void ata_wait_bsy()
{
    while (inportb(0x1F7) & 0x80)
        ;
}

static void ata_wait_drq()
{
    while (!(inportb(0x1F7) & 0x08))
        ;
}

int _read_from_disk(uint32_t sector, void* buffer, uint32_t size)
{
    uint32_t sector_count = (size + 511) / 512;

    ata_wait_bsy();
    outportb(0x1F6, (sector >> 24) | 0xE0);
    outportb(0x1F2, sector_count);
    outportb(0x1F3, (uint8_t) sector);
    outportb(0x1F4, (uint8_t) (sector >> 8));
    outportb(0x1F5, (uint8_t) (sector >> 16));
    outportb(0x1F7, 0x20); // Read with retry

    uint16_t* ptr = (uint16_t*) buffer;
    for (uint32_t i = 0; i < sector_count; i++)
    {
        ata_wait_bsy();
        ata_wait_drq();
        for (int j = 0; j < 256; j++)
        {
            *ptr++ = inports(0x1F0);
        }
    }
    return 0;
}

int _write_to_disk(uint32_t sector, const void* buffer, uint32_t size)
{
    uint32_t sector_count = (size + 511) / 512;

    ata_wait_bsy();
    outportb(0x1F6, (sector >> 24) | 0xE0);
    outportb(0x1F2, sector_count);
    outportb(0x1F3, (uint8_t) sector);
    outportb(0x1F4, (uint8_t) (sector >> 8));
    outportb(0x1F5, (uint8_t) (sector >> 16));
    outportb(0x1F7, 0x30); // Write with retry

    uint16_t* ptr = (uint16_t*) buffer;
    for (uint32_t i = 0; i < sector_count; i++)
    {
        ata_wait_bsy();
        ata_wait_drq();
        for (int j = 0; j < 256; j++)
        {
            outports(0x1F0, *ptr++);
        }
    }
    
    // Wait for write to complete and flush cache
    ata_wait_bsy();
    
    // Send cache flush command (0xE7)
    outportb(0x1F7, 0xE7);
    ata_wait_bsy();
    
    return 0;
}