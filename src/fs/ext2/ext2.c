#include "ext2.h"
#include "utils/disk.h"
#include "utils/vga.h"
#include "utils/string_utils.h"

#define BLOCK_SIZE 1024
#define ROOT_INODE 2

static ext2_superblock_t ext2_sb;
static ext2_block_group_descriptor_t ext2_bgd;
static int ext2_initialized = 0;

static void my_memcpy(void* dest, const void* src, size_t n) {
    char* d = (char*)dest;
    const char* s = (const char*)src;
    while(n--) *d++ = *s++;
}

static void ext2_read_block(uint32_t block, void* buffer) {
    _read_from_disk(block * (BLOCK_SIZE / 512), buffer, BLOCK_SIZE);
}

static void ext2_write_block(uint32_t block, const void* buffer) {
    _write_to_disk(block * (BLOCK_SIZE / 512), buffer, BLOCK_SIZE);
}

void ext2_init(void) {
    if (ext2_initialized) return;

    uint8_t buf[BLOCK_SIZE];
    
    ext2_read_block(1, buf);
    my_memcpy(&ext2_sb, buf, sizeof(ext2_superblock_t));

    ext2_read_block(2, buf);
    my_memcpy(&ext2_bgd, buf, sizeof(ext2_block_group_descriptor_t));

    ext2_initialized = 1;
}

static void ext2_read_inode(uint32_t inode_num, ext2_inode_t* inode) {
    ext2_init();
    
    uint32_t bg_inode_index = (inode_num - 1) % ext2_sb.s_inodes_per_group;
    uint32_t inode_table_block = ext2_bgd.bg_inode_table;
    uint32_t inode_size = ext2_sb.s_inode_size;
    if (inode_size == 0) inode_size = 128;
    
    uint32_t block_index = (bg_inode_index * inode_size) / BLOCK_SIZE;
    uint32_t offset_in_block = (bg_inode_index * inode_size) % BLOCK_SIZE;
    
    uint8_t buf[BLOCK_SIZE];
    ext2_read_block(inode_table_block + block_index, buf);
    my_memcpy(inode, buf + offset_in_block, sizeof(ext2_inode_t));
}

static void ext2_write_inode(uint32_t inode_num, const ext2_inode_t* inode) {
    ext2_init();
    
    uint32_t bg_inode_index = (inode_num - 1) % ext2_sb.s_inodes_per_group;
    uint32_t inode_table_block = ext2_bgd.bg_inode_table;
    uint32_t inode_size = ext2_sb.s_inode_size;
    if (inode_size == 0) inode_size = 128;
    
    uint32_t block_index = (bg_inode_index * inode_size) / BLOCK_SIZE;
    uint32_t offset_in_block = (bg_inode_index * inode_size) % BLOCK_SIZE;
    
    uint8_t buf[BLOCK_SIZE];
    ext2_read_block(inode_table_block + block_index, buf);
    my_memcpy(buf + offset_in_block, inode, sizeof(ext2_inode_t));
    ext2_write_block(inode_table_block + block_index, buf);
}

static uint32_t ext2_allocate_inode(void) {
    ext2_init();
    uint8_t bitmap[BLOCK_SIZE];
    ext2_read_block(ext2_bgd.bg_inode_bitmap, bitmap);
    
    for (uint32_t i = 0; i < ext2_sb.s_inodes_per_group; i++) {
        uint32_t byte_idx = i / 8;
        uint32_t bit_idx = i % 8;
        if ((bitmap[byte_idx] & (1 << bit_idx)) == 0) {
            bitmap[byte_idx] |= (1 << bit_idx);
            ext2_write_block(ext2_bgd.bg_inode_bitmap, bitmap);
            
            ext2_sb.s_free_inodes_count--;
            ext2_bgd.bg_free_inodes_count--;
            
            uint8_t sb_buf[BLOCK_SIZE] = {0};
            ext2_read_block(1, sb_buf);
            my_memcpy(sb_buf, &ext2_sb, sizeof(ext2_superblock_t));
            ext2_write_block(1, sb_buf);
            
            uint8_t bgd_buf[BLOCK_SIZE] = {0};
            ext2_read_block(2, bgd_buf);
            my_memcpy(bgd_buf, &ext2_bgd, sizeof(ext2_block_group_descriptor_t));
            ext2_write_block(2, bgd_buf);
            
            return i + 1;
        }
    }
    return 0;
}

static uint32_t ext2_allocate_block(void) {
    ext2_init();
    uint8_t bitmap[BLOCK_SIZE];
    ext2_read_block(ext2_bgd.bg_block_bitmap, bitmap);
    
    for (uint32_t i = 0; i < ext2_sb.s_blocks_per_group; i++) {
        uint32_t byte_idx = i / 8;
        uint32_t bit_idx = i % 8;
        if ((bitmap[byte_idx] & (1 << bit_idx)) == 0) {
            uint32_t phys_block = ext2_sb.s_first_data_block + i;
            if (phys_block < ext2_sb.s_blocks_count) {
                bitmap[byte_idx] |= (1 << bit_idx);
                ext2_write_block(ext2_bgd.bg_block_bitmap, bitmap);
                
                ext2_sb.s_free_blocks_count--;
                ext2_bgd.bg_free_blocks_count--;
                
                uint8_t zero_block[BLOCK_SIZE];
                for(int z=0; z<BLOCK_SIZE; z++) zero_block[z] = 0;
                ext2_write_block(phys_block, zero_block);
                
                uint8_t sb_buf[BLOCK_SIZE] = {0};
                ext2_read_block(1, sb_buf);
                my_memcpy(sb_buf, &ext2_sb, sizeof(ext2_superblock_t));
                ext2_write_block(1, sb_buf);
                
                uint8_t bgd_buf[BLOCK_SIZE] = {0};
                ext2_read_block(2, bgd_buf);
                my_memcpy(bgd_buf, &ext2_bgd, sizeof(ext2_block_group_descriptor_t));
                ext2_write_block(2, bgd_buf);
                
                return phys_block;
            }
        }
    }
    return 0;
}

void ext2_get_disk_space(void) {
    ext2_init();
    uint32_t total_blocks = ext2_sb.s_blocks_count;
    uint32_t free_blocks = ext2_sb.s_free_blocks_count;
    uint32_t total_size = total_blocks * BLOCK_SIZE;
    uint32_t free_size = free_blocks * BLOCK_SIZE;
    
    terminal_writestring("\nTotal Disk Space: ");
    terminal_writeint(total_size / 1024);
    terminal_writestring(" KB\nFree Disk Space: ");
    terminal_writeint(free_size / 1024);
    terminal_writestring(" KB\n");
}

int ext2_read_directory(int inode_no) {
    ext2_init();
    ext2_inode_t dir_inode;
    ext2_read_inode(inode_no, &dir_inode);
    
    if ((dir_inode.i_mode & 0x4000) == 0) {
        return -1;
    }
    
    uint8_t block_buf[BLOCK_SIZE];
    for (int i = 0; i < 12; i++) {
        uint32_t block = dir_inode.i_block[i];
        if (block == 0) continue;
        
        ext2_read_block(block, block_buf);
        uint32_t offset = 0;
        
        while (offset < BLOCK_SIZE) {
            ext2_dir_entry_t* dir = (ext2_dir_entry_t*)(block_buf + offset);
            if (dir->rec_len == 0) break;
            
            if (dir->inode != 0) {
                if (dir->name_len > 0) {
                    char name[256];
                    uint32_t namelen = dir->name_len;
                    if (namelen > 255) namelen = 255;
                    my_memcpy(name, dir->name, namelen);
                    name[namelen] = '\0';
                    
                    terminal_writestring(name);
                    if (dir->file_type == 2) {
                        terminal_writestring("/");
                    }
                    terminal_writestring("  ");
                }
            }
            offset += dir->rec_len;
        }
    }
    terminal_writestring("\n");
    return 0;
}

static uint32_t ext2_find_in_dir(uint32_t dir_inode_no, const char* name) {
    ext2_inode_t dir_inode;
    ext2_read_inode(dir_inode_no, &dir_inode);
    
    if ((dir_inode.i_mode & 0x4000) == 0) return 0;
    
    uint8_t block_buf[BLOCK_SIZE];
    for (int i = 0; i < 12; i++) {
        uint32_t block = dir_inode.i_block[i];
        if (block == 0) continue;
        
        ext2_read_block(block, block_buf);
        uint32_t offset = 0;
        
        while (offset < BLOCK_SIZE) {
            ext2_dir_entry_t* dir = (ext2_dir_entry_t*)(block_buf + offset);
            if (dir->rec_len == 0) break;
            
            if (dir->inode != 0) {
                char dname[256];
                uint32_t namelen = dir->name_len;
                if (namelen > 255) namelen = 255;
                my_memcpy(dname, dir->name, namelen);
                dname[namelen] = '\0';
                
                if (strcmp(dname, name) == 0) {
                    return dir->inode;
                }
            }
            offset += dir->rec_len;
        }
    }
    return 0;
}

int ext2_create_file(const char* name) {
    ext2_init();
    if (ext2_find_in_dir(ROOT_INODE, name) != 0) {
        return -1;
    }
    
    uint32_t new_inode_no = ext2_allocate_inode();
    if (new_inode_no == 0) return -1;
    
    ext2_inode_t new_inode;
    for(int i=0; i<(int)sizeof(ext2_inode_t); i++) ((uint8_t*)&new_inode)[i] = 0;
    
    new_inode.i_mode = 0x81A4;
    new_inode.i_size = 0;
    new_inode.i_links_count = 1;
    new_inode.i_blocks = 0;
    ext2_write_inode(new_inode_no, &new_inode);
    
    ext2_inode_t root_inode;
    ext2_read_inode(ROOT_INODE, &root_inode);
    
    uint8_t block_buf[BLOCK_SIZE];
    int added = 0;
    uint32_t name_len = strlen(name);
    if (name_len > 255) name_len = 255;
    
    uint32_t req_rec_len = ((8 + name_len + 3) & ~3);
    
    for (int i = 0; i < 12 && !added; i++) {
        uint32_t block = root_inode.i_block[i];
        if (block == 0) continue;
        
        ext2_read_block(block, block_buf);
        uint32_t offset = 0;
        
        while (offset < BLOCK_SIZE) {
            ext2_dir_entry_t* dir = (ext2_dir_entry_t*)(block_buf + offset);
            if (dir->rec_len == 0) break;
            
            uint32_t real_rec_len = ((8 + dir->name_len + 3) & ~3);
            if (dir->inode == 0) {
                if (dir->rec_len >= req_rec_len) {
                    dir->inode = new_inode_no;
                    dir->name_len = name_len;
                    dir->file_type = 1;
                    my_memcpy(dir->name, name, name_len);
                    ext2_write_block(block, block_buf);
                    added = 1;
                    break;
                }
            } else {
                uint32_t free_space = dir->rec_len - real_rec_len;
                if (free_space >= req_rec_len) {
                    dir->rec_len = real_rec_len;
                    ext2_dir_entry_t* new_dir = (ext2_dir_entry_t*)(block_buf + offset + real_rec_len);
                    new_dir->inode = new_inode_no;
                    new_dir->rec_len = free_space;
                    new_dir->name_len = name_len;
                    new_dir->file_type = 1;
                    my_memcpy(new_dir->name, name, name_len);
                    ext2_write_block(block, block_buf);
                    added = 1;
                    break;
                }
            }
            offset += dir->rec_len;
        }
    }
    
    if (!added) return -1;
    return 0;
}

int ext2_write_file(const char* filename, const char* data, uint32_t data_len) {
    ext2_init();
    uint32_t inode_no = ext2_find_in_dir(ROOT_INODE, filename);
    if (inode_no == 0) {
        if (ext2_create_file(filename) != 0) return -1;
        inode_no = ext2_find_in_dir(ROOT_INODE, filename);
        if (inode_no == 0) return -1;
    }
    
    ext2_inode_t inode;
    ext2_read_inode(inode_no, &inode);
    
    if ((inode.i_mode & 0x8000) == 0) return -1;
    
    if (data_len > 12 * BLOCK_SIZE) data_len = 12 * BLOCK_SIZE;
    
    uint32_t remaining = data_len;
    uint32_t offset = 0;
    uint8_t write_buf[BLOCK_SIZE];
    
    for (int i = 0; i < 12 && remaining > 0; i++) {
        if (inode.i_block[i] == 0) {
            uint32_t new_block = ext2_allocate_block();
            if (new_block == 0) break;
            inode.i_block[i] = new_block;
            inode.i_blocks += (BLOCK_SIZE / 512);
        }
        
        uint32_t to_write = remaining;
        if (to_write > BLOCK_SIZE) to_write = BLOCK_SIZE;
        
        for(int z=0; z<BLOCK_SIZE; z++) write_buf[z] = 0;
        my_memcpy(write_buf, data + offset, to_write);
        
        ext2_write_block(inode.i_block[i], write_buf);
        
        remaining -= to_write;
        offset += to_write;
    }
    
    inode.i_size = offset;
    ext2_write_inode(inode_no, &inode);
    
    return (offset > 0 || data_len == 0) ? 0 : -1;
}

int ext2_read_file(const char* filename, char* buffer, uint32_t max_len) {
    ext2_init();
    uint32_t inode_no = ext2_find_in_dir(ROOT_INODE, filename);
    if (inode_no == 0) return -1;
    
    ext2_inode_t inode;
    ext2_read_inode(inode_no, &inode);
    
    if ((inode.i_mode & 0x8000) == 0) return -1;
    
    uint32_t size = inode.i_size;
    if (size > max_len) size = max_len;
    
    uint32_t remaining = size;
    uint32_t offset = 0;
    uint8_t read_buf[BLOCK_SIZE];
    
    for (int i = 0; i < 12 && remaining > 0; i++) {
        uint32_t to_read = remaining;
        if (to_read > BLOCK_SIZE) to_read = BLOCK_SIZE;
        
        uint32_t block = inode.i_block[i];
        if (block == 0) {
            for (uint32_t j = 0; j < to_read; j++) {
                buffer[offset + j] = 0;
            }
        } else {
            ext2_read_block(block, read_buf);
            my_memcpy(buffer + offset, read_buf, to_read);
        }
        
        remaining -= to_read;
        offset += to_read;
    }
    
    return offset;
}
