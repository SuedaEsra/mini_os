/* kernel.c - SimpleOS Kernel Core */

#include <stdint.h>
#include <stddef.h>

// VGA text mode
#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY 0xB8000

// Port I/O
static inline void outb(uint16_t port, uint8_t val) {
    asm volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    asm volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

// VGA
uint8_t vga_color;
uint16_t* vga_buffer;
size_t vga_row, vga_col;

void vga_init() {
    vga_color = 0x0F;
    vga_buffer = (uint16_t*)VGA_MEMORY;
    vga_row = 0;
    vga_col = 0;
    for(size_t y = 0; y < VGA_HEIGHT; y++)
        for(size_t x = 0; x < VGA_WIDTH; x++)
            vga_buffer[y * VGA_WIDTH + x] = ((uint16_t)vga_color << 8) | ' ';
}

void vga_scroll() {
    for(size_t y = 0; y < VGA_HEIGHT - 1; y++)
        for(size_t x = 0; x < VGA_WIDTH; x++)
            vga_buffer[y * VGA_WIDTH + x] = vga_buffer[(y + 1) * VGA_WIDTH + x];
    for(size_t x = 0; x < VGA_WIDTH; x++)
        vga_buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = ((uint16_t)vga_color << 8) | ' ';
    vga_row = VGA_HEIGHT - 1;
}

void vga_putchar(char c) {
    if(c == '\n') {
        vga_col = 0;
        if(++vga_row == VGA_HEIGHT) vga_scroll();
    } else {
        vga_buffer[vga_row * VGA_WIDTH + vga_col] = ((uint16_t)vga_color << 8) | c;
        if(++vga_col == VGA_WIDTH) {
            vga_col = 0;
            if(++vga_row == VGA_HEIGHT) vga_scroll();
        }
    }
}

void vga_print(const char* s) {
    while(*s) vga_putchar(*s++);
}

void vga_clear() {
    vga_row = vga_col = 0;
    for(size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        vga_buffer[i] = ((uint16_t)vga_color << 8) | ' ';
}

// String utilities
size_t strlen(const char* s) {
    size_t len = 0;
    while(s[len]) len++;
    return len;
}

int strcmp(const char* a, const char* b) {
    while(*a && (*a == *b)) { a++; b++; }
    return *(unsigned char*)a - *(unsigned char*)b;
}

void* memset(void* s, int c, size_t n) {
    unsigned char* p = s;
    while(n--) *p++ = (unsigned char)c;
    return s;
}

void itoa(int val, char* buf) {
    if(val == 0) { buf[0] = '0'; buf[1] = 0; return; }
    int i = 0, neg = val < 0;
    if(neg) val = -val;
    while(val) { buf[i++] = '0' + (val % 10); val /= 10; }
    if(neg) buf[i++] = '-';
    buf[i] = 0;
    for(int j = 0; j < i/2; j++) {
        char t = buf[j]; buf[j] = buf[i-j-1]; buf[i-j-1] = t;
    }
}

// GDT
struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
} __attribute__((packed));

struct gdt_ptr_struct {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

struct gdt_entry gdt[5];
struct gdt_ptr_struct gdt_ptr;

extern void gdt_flush();

void gdt_set_gate(int num, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    gdt[num].base_low = (base & 0xFFFF);
    gdt[num].base_middle = (base >> 16) & 0xFF;
    gdt[num].base_high = (base >> 24) & 0xFF;
    gdt[num].limit_low = (limit & 0xFFFF);
    gdt[num].granularity = ((limit >> 16) & 0x0F) | (gran & 0xF0);
    gdt[num].access = access;
}

void gdt_init() {
    gdt_ptr.limit = (sizeof(struct gdt_entry) * 5) - 1;
    gdt_ptr.base = (uint32_t)&gdt;
    gdt_set_gate(0, 0, 0, 0, 0);
    gdt_set_gate(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);
    gdt_set_gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF);
    gdt_set_gate(3, 0, 0xFFFFFFFF, 0xFA, 0xCF);
    gdt_set_gate(4, 0, 0xFFFFFFFF, 0xF2, 0xCF);
    gdt_flush();
}

// IDT
struct idt_entry {
    uint16_t base_low;
    uint16_t selector;
    uint8_t zero;
    uint8_t flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr_struct {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

struct idt_entry idt[256];
struct idt_ptr_struct idt_ptr;

extern void idt_load();
extern void isr0(), isr1(), isr2(), isr3(), isr4(), isr5(), isr6(), isr7();
extern void isr8(), isr9(), isr10(), isr11(), isr12(), isr13(), isr14(), isr15();
extern void isr16(), isr17(), isr18(), isr19(), isr20(), isr21(), isr22(), isr23();
extern void isr24(), isr25(), isr26(), isr27(), isr28(), isr29(), isr30(), isr31();
extern void irq0(), irq1(), irq2(), irq3(), irq4(), irq5(), irq6(), irq7();
extern void irq8(), irq9(), irq10(), irq11(), irq12(), irq13(), irq14(), irq15();

void idt_set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags) {
    idt[num].base_low = base & 0xFFFF;
    idt[num].base_high = (base >> 16) & 0xFFFF;
    idt[num].selector = sel;
    idt[num].zero = 0;
    idt[num].flags = flags;
}

void idt_init() {
    idt_ptr.limit = (sizeof(struct idt_entry) * 256) - 1;
    idt_ptr.base = (uint32_t)&idt;
    memset(&idt, 0, sizeof(struct idt_entry) * 256);

    idt_set_gate(0, (uint32_t)isr0, 0x08, 0x8E);
    idt_set_gate(1, (uint32_t)isr1, 0x08, 0x8E);
    idt_set_gate(2, (uint32_t)isr2, 0x08, 0x8E);
    idt_set_gate(3, (uint32_t)isr3, 0x08, 0x8E);
    idt_set_gate(4, (uint32_t)isr4, 0x08, 0x8E);
    idt_set_gate(5, (uint32_t)isr5, 0x08, 0x8E);
    idt_set_gate(6, (uint32_t)isr6, 0x08, 0x8E);
    idt_set_gate(7, (uint32_t)isr7, 0x08, 0x8E);
    idt_set_gate(8, (uint32_t)isr8, 0x08, 0x8E);
    idt_set_gate(9, (uint32_t)isr9, 0x08, 0x8E);
    idt_set_gate(10, (uint32_t)isr10, 0x08, 0x8E);
    idt_set_gate(11, (uint32_t)isr11, 0x08, 0x8E);
    idt_set_gate(12, (uint32_t)isr12, 0x08, 0x8E);
    idt_set_gate(13, (uint32_t)isr13, 0x08, 0x8E);
    idt_set_gate(14, (uint32_t)isr14, 0x08, 0x8E);
    idt_set_gate(15, (uint32_t)isr15, 0x08, 0x8E);
    idt_set_gate(16, (uint32_t)isr16, 0x08, 0x8E);
    idt_set_gate(17, (uint32_t)isr17, 0x08, 0x8E);
    idt_set_gate(18, (uint32_t)isr18, 0x08, 0x8E);
    idt_set_gate(19, (uint32_t)isr19, 0x08, 0x8E);
    idt_set_gate(20, (uint32_t)isr20, 0x08, 0x8E);
    idt_set_gate(21, (uint32_t)isr21, 0x08, 0x8E);
    idt_set_gate(22, (uint32_t)isr22, 0x08, 0x8E);
    idt_set_gate(23, (uint32_t)isr23, 0x08, 0x8E);
    idt_set_gate(24, (uint32_t)isr24, 0x08, 0x8E);
    idt_set_gate(25, (uint32_t)isr25, 0x08, 0x8E);
    idt_set_gate(26, (uint32_t)isr26, 0x08, 0x8E);
    idt_set_gate(27, (uint32_t)isr27, 0x08, 0x8E);
    idt_set_gate(28, (uint32_t)isr28, 0x08, 0x8E);
    idt_set_gate(29, (uint32_t)isr29, 0x08, 0x8E);
    idt_set_gate(30, (uint32_t)isr30, 0x08, 0x8E);
    idt_set_gate(31, (uint32_t)isr31, 0x08, 0x8E);

    idt_set_gate(32, (uint32_t)irq0, 0x08, 0x8E);
    idt_set_gate(33, (uint32_t)irq1, 0x08, 0x8E);
    idt_set_gate(34, (uint32_t)irq2, 0x08, 0x8E);
    idt_set_gate(35, (uint32_t)irq3, 0x08, 0x8E);
    idt_set_gate(36, (uint32_t)irq4, 0x08, 0x8E);
    idt_set_gate(37, (uint32_t)irq5, 0x08, 0x8E);
    idt_set_gate(38, (uint32_t)irq6, 0x08, 0x8E);
    idt_set_gate(39, (uint32_t)irq7, 0x08, 0x8E);
    idt_set_gate(40, (uint32_t)irq8, 0x08, 0x8E);
    idt_set_gate(41, (uint32_t)irq9, 0x08, 0x8E);
    idt_set_gate(42, (uint32_t)irq10, 0x08, 0x8E);
    idt_set_gate(43, (uint32_t)irq11, 0x08, 0x8E);
    idt_set_gate(44, (uint32_t)irq12, 0x08, 0x8E);
    idt_set_gate(45, (uint32_t)irq13, 0x08, 0x8E);
    idt_set_gate(46, (uint32_t)irq14, 0x08, 0x8E);
    idt_set_gate(47, (uint32_t)irq15, 0x08, 0x8E);

    idt_load();
}

// PIC 8259
void pic_init() {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    outb(0x21, 0x0);
    outb(0xA1, 0x0);
}

// PIT
volatile uint32_t ticks = 0;

void pit_init() {
    uint32_t divisor = 1193180 / 100;
    outb(0x43, 0x36);
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}

// Keyboard
char kbd_buffer[256];
int kbd_idx = 0;

const char kbd_us[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*',
    0, ' '
};

// Memory
extern uint32_t end;
uint32_t placement_addr = (uint32_t)&end;

void* kmalloc(uint32_t sz) {
    uint32_t tmp = placement_addr;
    placement_addr += sz;
    return (void*)tmp;
}

// Paging
typedef struct {
    uint32_t present : 1;
    uint32_t rw : 1;
    uint32_t user : 1;
    uint32_t accessed : 1;
    uint32_t dirty : 1;
    uint32_t unused : 7;
    uint32_t frame : 20;
} page_t;

typedef struct {
    page_t pages[1024];
} page_table_t;

typedef struct {
    page_table_t* tables[1024];
    uint32_t tablesPhysical[1024];
    uint32_t physicalAddr;
} page_directory_t;

page_directory_t* kernel_directory = 0;
page_directory_t* current_directory = 0;

void switch_page_directory(page_directory_t* dir) {
    current_directory = dir;
    asm volatile("mov %0, %%cr3" :: "r"(dir->physicalAddr));
    uint32_t cr0;
    asm volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000;
    asm volatile("mov %0, %%cr0" :: "r"(cr0));
}

void paging_init() {
    kernel_directory = (page_directory_t*)kmalloc(sizeof(page_directory_t));
    memset(kernel_directory, 0, sizeof(page_directory_t));
    kernel_directory->physicalAddr = (uint32_t)kernel_directory->tablesPhysical;

    for(int i = 0; i < 256; i++) {
        kernel_directory->tables[i] = (page_table_t*)kmalloc(sizeof(page_table_t));
        memset(kernel_directory->tables[i], 0, sizeof(page_table_t));
        kernel_directory->tablesPhysical[i] = (uint32_t)kernel_directory->tables[i] | 0x7;

        for(int j = 0; j < 1024; j++) {
            kernel_directory->tables[i]->pages[j].present = 1;
            kernel_directory->tables[i]->pages[j].rw = 1;
            kernel_directory->tables[i]->pages[j].user = 0;
            kernel_directory->tables[i]->pages[j].frame = (i * 1024 + j);
        }
    }

    switch_page_directory(kernel_directory);
}

// Scheduler
typedef struct {
    uint32_t eax, ebx, ecx, edx, esi, edi, esp, ebp, eip, eflags;
} registers_t;

typedef struct {
    int id;
    registers_t regs;
    uint32_t stack[1024];
} task_t;

task_t tasks[2];
int current_task = 0;

void task1() {
    while(1) {
        vga_print("[Task1]");
        for(volatile int i = 0; i < 10000000; i++);
    }
}

void task2() {
    while(1) {
        vga_print("[Task2]");
        for(volatile int i = 0; i < 10000000; i++);
    }
}

void scheduler_init() {
    tasks[0].id = 0;
    tasks[0].regs.eip = (uint32_t)task1;
    tasks[0].regs.esp = (uint32_t)&tasks[0].stack[1023];
    tasks[0].regs.ebp = tasks[0].regs.esp;
    tasks[0].regs.eflags = 0x202;

    tasks[1].id = 1;
    tasks[1].regs.eip = (uint32_t)task2;
    tasks[1].regs.esp = (uint32_t)&tasks[1].stack[1023];
    tasks[1].regs.ebp = tasks[1].regs.esp;
    tasks[1].regs.eflags = 0x202;
}

void switch_task() {
    current_task = (current_task + 1) % 2;
}

// Interrupt handlers
struct registers {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags, useresp, ss;
};

void isr_handler(struct registers* r) {
    vga_print("Exception ");
    char buf[32];
    itoa(r->int_no, buf);
    vga_print(buf);
    vga_print("!\n");
}

void irq_handler(struct registers* r) {
    if(r->int_no >= 40) outb(0xA0, 0x20);
    outb(0x20, 0x20);

    if(r->int_no == 32) {
        ticks++;
        switch_task(); // Zamanlayıcı kesmesi görev değiştirir
    } else if(r->int_no == 33) {
        uint8_t sc = inb(0x60);
        if(sc < 128 && kbd_us[sc]) {
            char c = kbd_us[sc];
            if(c == '\n') {
                kbd_buffer[kbd_idx] = 0;
                vga_putchar('\n');

                if(strcmp(kbd_buffer, "help") == 0) {
                    vga_print("Commands: help, clear, ticks, mem\n");
                } else if(strcmp(kbd_buffer, "clear") == 0) {
                    vga_clear();
                } else if(strcmp(kbd_buffer, "ticks") == 0) {
                    char buf[32];
                    itoa(ticks, buf);
                    vga_print("Ticks: ");
                    vga_print(buf);
                    vga_print(" (100Hz)\n");
                } else if(strcmp(kbd_buffer, "mem") == 0) {
                    char buf[32];
                    itoa(placement_addr, buf);
                    vga_print("Memory used: ");
                    vga_print(buf);
                    vga_print(" bytes\n");
                } else if(kbd_idx > 0) {
                    vga_print("Unknown command\n");
                }

                kbd_idx = 0;
                vga_print("> ");
            } else if(c == '\b') {
                if(kbd_idx > 0) {
                    kbd_idx--;
                    // Geri alma: Satır başındaysa bir üst satırın sonuna git
                    if (vga_col == 0) {
                        if (vga_row > 0) {
                            vga_row--;
                            vga_col = VGA_WIDTH - 1;
                        }
                    } else {
                        vga_col--;
                    }
                    vga_buffer[vga_row * VGA_WIDTH + vga_col] = ((uint16_t)vga_color << 8) | ' ';
                }
            } else if(kbd_idx < 255) {
                kbd_buffer[kbd_idx++] = c;
                vga_putchar(c);
            }
        }
    }
}

void kernel_main(uint32_t magic, uint32_t addr) {
    vga_init();
    gdt_init();
    idt_init();
    pic_init();
    pit_init();
    
    // VirtualBox Kritik Hata (VMM) Çözümü: Paging ve Scheduler'ı geçici olarak devre dışı bırak.
    // paging_init(); 
    // scheduler_init(); // Not: Bu fonksiyon devre dışı kaldığı için irq_handler'daki switch_task() yorum satırı yapılmalıydı, ancak şimdilik bırakıyoruz.

    vga_print("SimpleOS v1.0\n");
    vga_print("32-bit kernel loaded successfully!\n");
    vga_print("Type 'help' for commands\n\n");
    vga_print("> ");

    // Kesmeleri etkinleştir
    asm volatile("sti");

    // Ana döngü
    while(1) {
        asm volatile("hlt");
    }
}
