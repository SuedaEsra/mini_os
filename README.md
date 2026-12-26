# SimpleOS (`mini_os`) — 32-bit x86 Operating System Kernel

🇬🇧 **English** | [🇹🇷 Türkçe](README.tr.md)

A 32-bit x86 (i386) educational operating system kernel written from scratch in **C and NASM Assembly**, featuring 4KB paging, physical frame allocation, preemptive round-robin multitasking, hardware interrupt handling, and an interactive VGA shell.

![SimpleOS QEMU Boot and Shell Demo](assets/demo.gif)

## What It Does
- **Memory Management & Paging:** 4KB page directory/tables with identity mapping for kernel space, a bitmap physical frame allocator (8,192 frames / 32MB), `kmalloc` family (`kmalloc`, `kmalloc_a`, `kmalloc_p`, `kmalloc_ap`), a 1MB kernel heap (`0x400000`), and a Page Fault handler (ISR 14 reading `CR2`).
- **Preemptive Multitasking:** 100Hz Programmable Interval Timer (PIT) driving a round-robin scheduler with 200ms time slices, full CPU register context switching (`EAX–ESP`, `EIP`, `EFLAGS`, `CR3`), and 4KB per-task kernel stacks.
- **Interrupts & Drivers:** 256-entry IDT, CPU exception ISRs (0–31), PIC hardware IRQs (0–15), PS/2 keyboard driver (US layout), and 80×25 16-color VGA text-mode console with scrolling.
- **Interactive Shell:** Built-in commands (`help`, `clear`, `ticks`, `mem`, `tasks`, `reboot`) to inspect live memory usage, frame counts, and task registers.

## Tech Stack
- **Languages:** C (freestanding `-m32`), x86 Assembly (NASM, Multiboot)
- **Toolchain & Emulation:** GCC (`-m32`), GNU `ld` with custom `linker.ld`, `grub-mkrescue`, QEMU (`qemu-system-i386`)

## How to Run

Install prerequisites (Ubuntu/Debian/WSL):
```bash
sudo apt install nasm gcc-multilib binutils grub-pc-bin xorriso qemu-system-x86
```

Build and boot in QEMU:
```bash
git clone https://github.com/SuedaEsra/mini_os.git
cd mini_os

make run-kernel    # Fast boot directly via QEMU -kernel
# or build a full GRUB Multiboot ISO:
make run           # Builds myos.iso and boots in QEMU
```

Other targets: `make all`, `make iso`, `make debug` (GDB server on `-s -S`), `make clean`.

## Project Structure
- `boot.s` — Multiboot header, bootstrap stack, GDT/IDT/ISR/IRQ assembly stubs, and context switch routines
- `kernel.c` — VGA driver, PIC/PIT setup, paging & frame allocator, `kmalloc`, round-robin scheduler, PS/2 keyboard, and shell
- `linker.ld` — ELF32 kernel memory layout starting at `1MB` (`0x100000`)
- `Makefile` & `grub_config.cfg` — Build, ISO packaging, and QEMU targets
