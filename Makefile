# Makefile for SimpleOS

# Toolchain
AS = nasm
CC = gcc
LD = ld
GRUB_MKRESCUE = grub-mkrescue

# Flags
ASFLAGS = -f elf32
CFLAGS = -m32 -c -ffreestanding -O2 -Wall -Wextra -fno-pie -fno-stack-protector
LDFLAGS = -m elf_i386 -T linker.ld -nostdlib

# Directories
BUILD_DIR = build
ISO_DIR = isodir

# Files
KERNEL = myos.bin
ISO = myos.iso
BOOT_ASM = boot.s
KERNEL_C = kernel.c
LINKER_SCRIPT = linker.ld

BOOT_OBJ = $(BUILD_DIR)/boot.o
KERNEL_OBJ = $(BUILD_DIR)/kernel.o

.PHONY: all clean run iso

all: $(BUILD_DIR)/$(KERNEL)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BOOT_OBJ): $(BOOT_ASM) | $(BUILD_DIR)
	$(AS) $(ASFLAGS) $(BOOT_ASM) -o $(BOOT_OBJ)

$(KERNEL_OBJ): $(KERNEL_C) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(KERNEL_C) -o $(KERNEL_OBJ)

$(BUILD_DIR)/$(KERNEL): $(BOOT_OBJ) $(KERNEL_OBJ) $(LINKER_SCRIPT)
	$(LD) $(LDFLAGS) $(BOOT_OBJ) $(KERNEL_OBJ) -o $(BUILD_DIR)/$(KERNEL)

iso: $(BUILD_DIR)/$(KERNEL)
	mkdir -p $(ISO_DIR)/boot/grub
	cp $(BUILD_DIR)/$(KERNEL) $(ISO_DIR)/boot/$(KERNEL)
	echo 'menuentry "SimpleOS" {' > $(ISO_DIR)/boot/grub/grub.cfg
	echo '    multiboot /boot/$(KERNEL)' >> $(ISO_DIR)/boot/grub/grub.cfg
	echo '    boot' >> $(ISO_DIR)/boot/grub/grub.cfg
	echo '}' >> $(ISO_DIR)/boot/grub/grub.cfg
	$(GRUB_MKRESCUE) -o $(ISO) $(ISO_DIR)
	@echo "ISO created: $(ISO)"

run: iso
	qemu-system-i386 -cdrom $(ISO)

run-kernel: $(BUILD_DIR)/$(KERNEL)
	qemu-system-i386 -kernel $(BUILD_DIR)/$(KERNEL)

clean:
	rm -rf $(BUILD_DIR) $(ISO_DIR) $(ISO)

help:
	@echo "SimpleOS Build System"
	@echo "====================="
	@echo "Targets:"
	@echo "  all         - Build kernel binary (default)"
	@echo "  iso         - Create bootable ISO image"
	@echo "  run         - Build ISO and run in QEMU"
	@echo "  run-kernel  - Run kernel directly in QEMU (faster)"
	@echo "  clean       - Remove all build artifacts"
	@echo "  help        - Show this help message"
	@echo ""
	@echo "Requirements:"
	@echo "  - nasm (assembler)"
	@echo "  - gcc (cross-compiler for i686-elf or -m32 support)"
	@echo "  - ld (linker)"
	@echo "  - grub-mkrescue (for ISO creation)"
	@echo "  - qemu-system-i386 (for testing)"
