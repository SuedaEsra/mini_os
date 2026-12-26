# SimpleOS (`mini_os`) — 32-bit x86 İşletim Sistemi Çekirdeği

[🇬🇧 English](README.md) | 🇹🇷 **Türkçe**

**C ve NASM Assembly** ile sıfırdan yazılmış 32-bit x86 (i386) işletim sistemi çekirdeği; 4KB sayfalama (paging), fiziksel bellek çerçeve ayırıcı, önlemeli (preemptive) round-robin çoklu görev zamanlayıcı, donanım kesmeleri ve etkileşimli VGA kabuğu içerir.

![SimpleOS QEMU Boot ve Shell Demosu](assets/demo.gif)

## Ne Yapıyor?
- **Bellek Yönetimi ve Sayfalama:** Çekirdek alanı için birebir eşlemeli 4KB Page Directory/Table yapısı, 32MB (8.192 frame) için bitmap tabanlı çerçeve ayırıcı, `kmalloc` ailesi (`kmalloc`, `kmalloc_a`, `kmalloc_p`, `kmalloc_ap`), 1MB çekirdek yığını (`0x400000`) ve `CR2` okuyabilen Page Fault (ISR 14) işleyicisi.
- **Önlemeli Çoklu Görev (Multitasking):** 100Hz PIT zamanlayıcı kesmesiyle çalışan 200ms dilimli round-robin zamanlayıcı, tam yazmaç bağlam değiştirme (`EAX–ESP`, `EIP`, `EFLAGS`, `CR3`) ve görev başına 4KB yığın.
- **Kesmeler ve Sürücüler:** 256 girdili IDT, CPU istisna rutinleri (ISR 0–31), PIC donanım kesmeleri (IRQ 0–15), PS/2 klavye sürücüsü ve kaydırmalı 80×25 16 renkli VGA metin ekranı.
- **Etkileşimli Kabuk (Shell):** Bellek kullanımını, tahsis edilen çerçeveleri ve çalışan görevlerin yazmaç durumunu gösteren yerleşik komutlar (`help`, `clear`, `ticks`, `mem`, `tasks`, `reboot`).

## Kullanılan Teknolojiler
- **Diller:** C (freestanding `-m32`), x86 Assembly (NASM, Multiboot)
- **Araçlar ve Emülasyon:** GCC (`-m32`), GNU `ld` (`linker.ld`), `grub-mkrescue`, QEMU (`qemu-system-i386`)

## Nasıl Çalıştırılır?

Gerekli araçlar (Ubuntu/Debian/WSL):
```bash
sudo apt install nasm gcc-multilib binutils grub-pc-bin xorriso qemu-system-x86
```

Derleme ve QEMU ile çalıştırma:
```bash
git clone https://github.com/SuedaEsra/mini_os.git
cd mini_os

make run-kernel    # Çekirdeği doğrudan QEMU ile hızlı başlat
# veya GRUB Multiboot ISO oluşturarak başlat:
make run           # myos.iso oluşturur ve QEMU'da açar
```

Diğer hedefler: `make all`, `make iso`, `make debug` (`-s -S` GDB sunucusu), `make clean`.

## Proje Yapısı
- `boot.s` — Multiboot başlığı, başlangıç yığını, GDT/IDT/ISR/IRQ assembly rutinleri ve bağlam değiştirme
- `kernel.c` — VGA sürücüsü, PIC/PIT kurulumu, paging ve frame allocator, `kmalloc`, round-robin zamanlayıcı, PS/2 klavye ve kabuk
- `linker.ld` — `1MB` (`0x100000`) adresinden başlayan ELF32 bellek yerleşimi
- `Makefile` & `grub_config.cfg` — Derleme, ISO oluşturma ve QEMU çalıştırma hedefleri
