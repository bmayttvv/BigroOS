#!/bin/bash
set -e

DISK_IMG="disk.img"
KERNEL_BIN="bin/myos.bin"
GRUB_CFG="grub.cfg"

if [ ! -f "$KERNEL_BIN" ]; then
    echo "Error: $KERNEL_BIN not found!"
    exit 1
fi

echo "Creating bootable image using grub-mkrescue..."
# docker run --platform=linux/amd64 --rm -v "$(pwd)":/workspace ubuntu:22.04 bash -c "
#     apt-get update 
#     apt-get install -y grub-common grub-pc-bin xorriso mtools libisoburn1 e2fsprogs
    
#     cd /workspace
    mkdir -p isodir/boot/grub
    cp $KERNEL_BIN isodir/boot/myos.bin
    cp $GRUB_CFG isodir/boot/grub/grub.cfg
    
    i686-elf-grub-mkrescue -o $DISK_IMG isodir
    
    rm -rf isodir

    # Create a 4MB ext2 filesystem image
    dd if=/dev/zero of=fs.img bs=1M count=4
    mke2fs -b 1024 -F fs.img
# "


echo "Disk image created successfully!"

