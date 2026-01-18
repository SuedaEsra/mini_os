#include <stdint.h>
#include <stddef.h>
#define VGA_COLOR_YELLOW 14
// ============================================================================
// YAPILAR VE TANIMLAR
// ============================================================================
struct registers {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags, useresp, ss;
};

typedef struct {
    uint32_t eax, ebx, ecx, edx;
    uint32_t esi, edi, ebp, esp;
    uint32_t eip, eflags;
    uint32_t cr3;
    uint32_t kernel_stack;
} __attribute__((packed)) task_regs_t;

// ============================================================================
// PORT I/O & STRING UTILITIES
// ============================================================================
static inline void outb(uint16_t port, uint8_t val) { 
    asm volatile("outb %0, %1" : : "a"(val), "Nd"(port)); 
}

static inline uint8_t inb(uint16_t port) { 
    uint8_t ret; 
    asm volatile("inb %1, %0" : "=a"(ret) : "Nd"(port)); 
    return ret; 
}

static inline void io_wait(void) { outb(0x80, 0); }

size_t strlen(const char* s) { 
    size_t len=0; 
    while(s[len]) len++; 
    return len; 
}

int strcmp(const char* a, const char* b) {
    while(*a && (*a == *b)) {
        a++;
        b++;
    }
    return *(unsigned char*)a - *(unsigned char*)b;
}

void* memset(void* s, int c, size_t n) {
    unsigned char* p = s;
    while(n--) *p++ = (unsigned char)c;
    return s;
}

void* memcpy(void* dest, const void* src, size_t n) {
    unsigned char* d = dest;
    const unsigned char* s = src;
    while(n--) *d++ = *s++;
    return dest;
}

void itoa(uint32_t val, char* buf, int base) {
    if(val == 0) {
        buf[0] = '0';
        buf[1] = 0;
        return;
    }
    int i = 0;
    while(val) {
        int r = val % base;
        buf[i++] = (r > 9) ? (r - 10) + 'a' : r + '0';
        val /= base;
    }
    buf[i] = 0;
    for(int j = 0; j < i/2; j++) {
        char t = buf[j];
        buf[j] = buf[i - j - 1];
        buf[i - j - 1] = t;
    }
}

// ============================================================================
// VGA TEXT MODE
// ============================================================================
#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY 0xB8000

enum vga_color { 
    VGA_COLOR_BLACK=0, VGA_COLOR_BLUE, VGA_COLOR_GREEN, VGA_COLOR_CYAN, 
    VGA_COLOR_RED, VGA_COLOR_MAGENTA, VGA_COLOR_BROWN, VGA_COLOR_LIGHT_GREY,
    VGA_COLOR_DARK_GREY, VGA_COLOR_LIGHT_BLUE, VGA_COLOR_LIGHT_GREEN, 
    VGA_COLOR_LIGHT_CYAN, VGA_COLOR_LIGHT_RED, VGA_COLOR_LIGHT_MAGENTA, 
    VGA_COLOR_LIGHT_BROWN, VGA_COLOR_WHITE 
};

uint8_t vga_color_val; 
uint16_t* vga_buffer; 
size_t vga_row, vga_col;

void vga_set_color(enum vga_color fg, enum vga_color bg) {
    vga_color_val = fg | (bg << 4);
}

void vga_init() {
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    vga_buffer = (uint16_t*)VGA_MEMORY;
    vga_row = 0;
    vga_col = 0;
    for(size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        vga_buffer[i] = ((uint16_t)vga_color_val << 8) | ' ';
}

void vga_scroll() {
    for(size_t y = 0; y < VGA_HEIGHT - 1; y++)
        for(size_t x = 0; x < VGA_WIDTH; x++)
            vga_buffer[y * VGA_WIDTH + x] = vga_buffer[(y + 1) * VGA_WIDTH + x];
    for(size_t x = 0; x < VGA_WIDTH; x++)
        vga_buffer[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = ((uint16_t)vga_color_val << 8) | ' ';
    vga_row = VGA_HEIGHT - 1;
}

void vga_putchar(char c) {
    if(c == '\n') {
        vga_col = 0;
        if(++vga_row == VGA_HEIGHT) vga_scroll();
    } else if(c == '\b') {
        if(vga_col > 0) {
            vga_col--;
            vga_buffer[vga_row * VGA_WIDTH + vga_col] = ((uint16_t)vga_color_val << 8) | ' ';
        }
    } else {
        vga_buffer[vga_row * VGA_WIDTH + vga_col] = ((uint16_t)vga_color_val << 8) | c;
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
    vga_init();
}

// ============================================================================
// GDT & IDT
// ============================================================================
struct gdt_entry { 
    uint16_t limit_low, base_low; 
    uint8_t base_middle, access, granularity, base_high; 
} __attribute__((packed));

struct gdt_ptr { 
    uint16_t limit; 
    uint32_t base; 
} __attribute__((packed));

struct idt_entry { 
    uint16_t base_low, selector; 
    uint8_t zero, flags; 
    uint16_t base_high; 
} __attribute__((packed));

struct idt_ptr { 
    uint16_t limit; 
    uint32_t base; 
} __attribute__((packed));

struct gdt_entry gdt[5]; 
struct gdt_ptr gdt_ptr;
struct idt_entry idt[256]; 
struct idt_ptr idt_ptr;

extern void gdt_flush(); 
extern void idt_load(); 
extern void isr0(), isr14();
extern void irq0(), irq1();

void gdt_set_gate(int n, uint32_t b, uint32_t l, uint8_t a, uint8_t g) {
    gdt[n].base_low = b & 0xFFFF;
    gdt[n].base_middle = (b >> 16) & 0xFF;
    gdt[n].base_high = (b >> 24) & 0xFF;
    gdt[n].limit_low = l & 0xFFFF;
    gdt[n].granularity = ((l >> 16) & 0x0F) | (g & 0xF0);
    gdt[n].access = a;
}

void gdt_init() {
    gdt_ptr.limit = (sizeof(struct gdt_entry) * 5) - 1; 
    gdt_ptr.base = (uint32_t)&gdt; 
    gdt_set_gate(0, 0, 0, 0, 0); 
    gdt_set_gate(1, 0, 0xFFFFFFFF, 0x9A, 0xCF); 
    gdt_set_gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF); 
    gdt_flush();
}

void idt_set(uint8_t n, uint32_t b, uint16_t s, uint8_t f) {
    idt[n].base_low = b & 0xFFFF;
    idt[n].base_high = (b >> 16) & 0xFFFF;
    idt[n].selector = s;
    idt[n].zero = 0;
    idt[n].flags = f;
}

void idt_init() {
    idt_ptr.limit = (sizeof(struct idt_entry) * 256) - 1; 
    idt_ptr.base = (uint32_t)&idt; 
    memset(&idt, 0, sizeof(struct idt_entry) * 256); 
    
    for(int i = 0; i < 32; i++)
        idt_set(i, (uint32_t)isr0, 0x08, 0x8E); 
    
    idt_set(14, (uint32_t)isr14, 0x08, 0x8E);  // Page fault
    idt_set(32, (uint32_t)irq0, 0x08, 0x8E);   // Timer
    idt_set(33, (uint32_t)irq1, 0x08, 0x8E);   // Keyboard
    
    idt_load();
}

// ============================================================================
// PIC & PIT
// ============================================================================
void pic_init() {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    outb(0x21, 0x00);
    outb(0xA1, 0x00);
}

volatile uint32_t ticks = 0;

void pit_init() {
    uint32_t d = 1193180 / 100; 
    outb(0x43, 0x36); 
    outb(0x40, d & 0xFF); 
    outb(0x40, (d >> 8) & 0xFF);
}

// ============================================================================
// MEMORY & PAGING
// ============================================================================
#define PAGE_SIZE 4096
#define KERNEL_HEAP_START 0x00400000
#define KERNEL_HEAP_SIZE  0x00100000

extern uint32_t end;
uint32_t placement_addr = (uint32_t)&end;

// Basit kmalloc
uint32_t kmalloc_int(uint32_t size, int align, uint32_t *phys) {
    if (align == 1 && (placement_addr & 0xFFFFF000)) {
        placement_addr &= 0xFFFFF000;
        placement_addr += 0x1000;
    }
    
    if (phys) {
        *phys = placement_addr;
    }
    
    uint32_t tmp = placement_addr;
    placement_addr += size;
    return tmp;
}

uint32_t kmalloc(uint32_t size) {
    return kmalloc_int(size, 0, 0);
}

uint32_t kmalloc_a(uint32_t size) {
    return kmalloc_int(size, 1, 0);
}

uint32_t kmalloc_ap(uint32_t size, uint32_t *phys) {
    return kmalloc_int(size, 1, phys);
}

// Paging structures
typedef struct page {
    uint32_t present  : 1;
    uint32_t rw       : 1;
    uint32_t user     : 1;
    uint32_t accessed : 1;
    uint32_t dirty    : 1;
    uint32_t unused   : 7;
    uint32_t frame    : 20;
} page_t;

typedef struct page_table {
    page_t pages[1024];
} page_table_t;

typedef struct page_directory {
    page_table_t *tables[1024];
    uint32_t tablesPhysical[1024];
    uint32_t physicalAddr;
} page_directory_t;

page_directory_t *kernel_directory = 0;
page_directory_t *current_directory = 0;

#define FRAME_COUNT 8192
uint32_t frames[FRAME_COUNT / 32];

static void set_frame(uint32_t frame_addr) {
    uint32_t frame = frame_addr / 0x1000;
    uint32_t idx = frame / 32;
    uint32_t off = frame % 32;
    frames[idx] |= (0x1 << off);
}

static void clear_frame(uint32_t frame_addr) {
    uint32_t frame = frame_addr / 0x1000;
    uint32_t idx = frame / 32;
    uint32_t off = frame % 32;
    frames[idx] &= ~(0x1 << off);
}

static uint32_t first_free_frame() {
    for (uint32_t i = 0; i < FRAME_COUNT / 32; i++) {
        if (frames[i] != 0xFFFFFFFF) {
            for (uint32_t j = 0; j < 32; j++) {
                uint32_t test = 0x1 << j;
                if (!(frames[i] & test)) {
                    return i * 32 + j;
                }
            }
        }
    }
    return (uint32_t)-1;
}

void alloc_frame(page_t *page, int is_kernel, int is_writeable) {
    if (page->frame != 0) return;
    
    uint32_t idx = first_free_frame();
    if (idx == (uint32_t)-1) {
        vga_print("ERROR: No free frames!\n");
        return;
    }
    
    set_frame(idx * 0x1000);
    page->present = 1;
    page->rw = (is_writeable) ? 1 : 0;
    page->user = (is_kernel) ? 0 : 1;
    page->frame = idx;
}

void free_frame(page_t *page) {
    uint32_t frame = page->frame;
    if (!frame) return;
    
    clear_frame(frame * 0x1000);
    page->frame = 0x0;
}

page_t *get_page(uint32_t address, int make, page_directory_t *dir) {
    address /= 0x1000;
    uint32_t table_idx = address / 1024;
    
    if (dir->tables[table_idx]) {
        return &dir->tables[table_idx]->pages[address % 1024];
    } else if (make) {
        uint32_t tmp;
        dir->tables[table_idx] = (page_table_t*)kmalloc_ap(sizeof(page_table_t), &tmp);
        memset(dir->tables[table_idx], 0, 0x1000);
        dir->tablesPhysical[table_idx] = tmp | 0x7;
        return &dir->tables[table_idx]->pages[address % 1024];
    }
    
    return 0;
}

void page_fault_handler(struct registers *r) {
    uint32_t faulting_address;
    asm volatile("mov %%cr2, %0" : "=r" (faulting_address));
    
    vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    vga_print("\n!!! PAGE FAULT !!!\n");
    vga_print("Address: 0x");
    char buf[32];
    itoa(faulting_address, buf, 16);
    vga_print(buf);
    vga_print("\n");
    
    while(1);
}

void paging_init() {
    memset(frames, 0, sizeof(frames));
    
    kernel_directory = (page_directory_t*)kmalloc_a(sizeof(page_directory_t));
    memset(kernel_directory, 0, sizeof(page_directory_t));
    current_directory = kernel_directory;
    
    uint32_t i = 0;
    while (i < placement_addr + 0x1000) {
        alloc_frame(get_page(i, 1, kernel_directory), 0, 0);
        i += 0x1000;
    }
    
    for (i = KERNEL_HEAP_START; i < KERNEL_HEAP_START + KERNEL_HEAP_SIZE; i += 0x1000) {
        get_page(i, 1, kernel_directory);
    }
    
    uint32_t cr0;
    asm volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000;
    asm volatile("mov %0, %%cr3" :: "r"(kernel_directory->tablesPhysical));
    asm volatile("mov %0, %%cr0" :: "r"(cr0));
}

// ============================================================================
// MULTITASKING
// ============================================================================
#define MAX_TASKS 3

typedef struct {
    int id;
    task_regs_t regs;
    uint32_t stack[1024];
    int active;
} task_t;

task_t tasks[MAX_TASKS];
int current_task = 0;
volatile int task_switch_enabled = 0;

extern void switch_task(task_regs_t* old_regs, task_regs_t* new_regs);

void idle_task() {
    while(1) {
        asm volatile("hlt");
    }
}

void task1_func() {
    int count = 0;
    while(1) {
        vga_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
        vga_print("[T1]");
        for(volatile int i = 0; i < 50000000; i++);
        count++;
    }
}

void task2_func() {
    int count = 0;
    while(1) {
        vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
        vga_print("[T2]");
        for(volatile int i = 0; i < 50000000; i++);
        count++;
    }
}

void scheduler_init() {
    memset(tasks, 0, sizeof(tasks));
    
    // Idle task (task 0)
    tasks[0].id = 0;
    tasks[0].active = 1;
    tasks[0].regs.eip = (uint32_t)idle_task;
    tasks[0].regs.esp = (uint32_t)&tasks[0].stack[1023];
    tasks[0].regs.ebp = tasks[0].regs.esp;
    tasks[0].regs.eflags = 0x202;
    tasks[0].regs.cr3 = (uint32_t)kernel_directory->tablesPhysical;
    
    // Task 1
    tasks[1].id = 1;
    tasks[1].active = 1;
    tasks[1].regs.eip = (uint32_t)task1_func;
    tasks[1].regs.esp = (uint32_t)&tasks[1].stack[1023];
    tasks[1].regs.ebp = tasks[1].regs.esp;
    tasks[1].regs.eflags = 0x202;
    tasks[1].regs.cr3 = (uint32_t)kernel_directory->tablesPhysical;
    
    // Task 2
    tasks[2].id = 2;
    tasks[2].active = 1;
    tasks[2].regs.eip = (uint32_t)task2_func;
    tasks[2].regs.esp = (uint32_t)&tasks[2].stack[1023];
    tasks[2].regs.ebp = tasks[2].regs.esp;
    tasks[2].regs.eflags = 0x202;
    tasks[2].regs.cr3 = (uint32_t)kernel_directory->tablesPhysical;
}

void do_task_switch(struct registers *r) {
    if (!task_switch_enabled) return;
    
    // Save current task state
    tasks[current_task].regs.eax = r->eax;
    tasks[current_task].regs.ebx = r->ebx;
    tasks[current_task].regs.ecx = r->ecx;
    tasks[current_task].regs.edx = r->edx;
    tasks[current_task].regs.esi = r->esi;
    tasks[current_task].regs.edi = r->edi;
    tasks[current_task].regs.ebp = r->ebp;
    tasks[current_task].regs.esp = r->useresp;
    tasks[current_task].regs.eip = r->eip;
    tasks[current_task].regs.eflags = r->eflags;
    
    // Find next task
    int next = (current_task + 1) % MAX_TASKS;
    while (!tasks[next].active && next != current_task) {
        next = (next + 1) % MAX_TASKS;
    }
    
    if (next == current_task) return;
    
    current_task = next;
    
    // Restore new task state
    r->eax = tasks[current_task].regs.eax;
    r->ebx = tasks[current_task].regs.ebx;
    r->ecx = tasks[current_task].regs.ecx;
    r->edx = tasks[current_task].regs.edx;
    r->esi = tasks[current_task].regs.esi;
    r->edi = tasks[current_task].regs.edi;
    r->ebp = tasks[current_task].regs.ebp;
    r->useresp = tasks[current_task].regs.esp;
    r->eip = tasks[current_task].regs.eip;
    r->eflags = tasks[current_task].regs.eflags;
}

// ============================================================================
// SHELL
// ============================================================================
char kbd_buffer[256]; 
int kbd_idx = 0;

const char kbd_us[128] = {
    0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
    'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s','d','f','g','h','j','k','l',
    ';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' '
};

void shell_execute(const char* cmd) {
    if(strcmp(cmd, "help") == 0) {
        vga_print("Commands:\n");
        vga_print(" help     : Show this message\n");
        vga_print(" clear    : Clear screen\n");
        vga_print(" ticks    : Show system ticks\n");
        vga_print(" mem      : Show memory info\n");
        vga_print(" tasks    : Show task info\n");
        vga_print(" reboot   : Reboot system\n");
    }
    else if(strcmp(cmd, "clear") == 0) {
        vga_clear();
    }
    else if(strcmp(cmd, "reboot") == 0) {
        outb(0x64, 0xFE);
    }
    else if(strcmp(cmd, "ticks") == 0) {
        char b[32]; 
        itoa(ticks, b, 10); 
        vga_print("Ticks: ");
        vga_print(b); 
        vga_print("\n");
    }
    else if(strcmp(cmd, "mem") == 0) {
        char b[32];
        
        vga_print("=== MEMORY INFO ===\n");
        vga_print("Placement: 0x");
        itoa(placement_addr, b, 16);
        vga_print(b);
        vga_print("\n");
        
        // Count used frames
        uint32_t used = 0;
        for(uint32_t i = 0; i < FRAME_COUNT / 32; i++) {
            for(uint32_t j = 0; j < 32; j++) {
                if(frames[i] & (0x1 << j)) used++;
            }
        }
        
        vga_print("Frames: ");
        itoa(used, b, 10);
        vga_print(b);
        vga_print(" / ");
        itoa(FRAME_COUNT, b, 10);
        vga_print(b);
        vga_print("\n");
        
        vga_print("Memory: ");
        itoa((used * 4), b, 10);
        vga_print(b);
        vga_print(" KB used\n");
    }
    else if(strcmp(cmd, "tasks") == 0) {
        vga_print("=== TASK INFO ===\n");
        char b[32];
        
        for(int i = 0; i < MAX_TASKS; i++) {
            if(tasks[i].active) {
                vga_print("Task ");
                itoa(i, b, 10);
                vga_print(b);
                vga_print(": EIP=0x");
                itoa(tasks[i].regs.eip, b, 16);
                vga_print(b);
                vga_print(" ESP=0x");
                itoa(tasks[i].regs.esp, b, 16);
                vga_print(b);
                
                if(i == current_task) {
                    vga_print(" [RUNNING]");
                }
                vga_print("\n");
            }
        }
    }
    else if(strlen(cmd) > 0) {
        vga_print("Unknown command: ");
        vga_print(cmd);
        vga_print("\n");
    }
}

// ============================================================================
// HANDLERS
// ============================================================================
void irq_handler(struct registers* r) {
    if(r->int_no >= 40) outb(0xA0, 0x20); 
    outb(0x20, 0x20);
    
    if(r->int_no == 32) {
        ticks++;
        if(ticks % 20 == 0) {
            do_task_switch(r);
        }
    }
    else if(r->int_no == 33) {
        uint8_t sc = inb(0x60); 
        if(sc < 128 && kbd_us[sc]) {
            char c = kbd_us[sc]; 
            if(c == '\n') {
                kbd_buffer[kbd_idx] = 0; 
                vga_putchar('\n'); 
                shell_execute(kbd_buffer); 
                kbd_idx = 0; 
                vga_print("> ");
            } else if(c == '\b' && kbd_idx > 0) {
                kbd_idx--;
                vga_putchar('\b');
            } else if(kbd_idx < 255) {
                kbd_buffer[kbd_idx++] = c;
                vga_putchar(c);
            }
        }
    }
}

void isr_handler(struct registers* r) {
    if(r->int_no == 14) {
        page_fault_handler(r);
    } else {
        vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
        vga_print("\nEXCEPTION: ");
        char b[32];
        itoa(r->int_no, b, 10);
        vga_print(b);
        vga_print("\n");
        while(1);
    }
}

// ============================================================================
// KERNEL MAIN
// ============================================================================
void kernel_main(uint32_t magic, uint32_t addr) {
    vga_init();
    
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    vga_print("=================================\n");
    vga_print("  SimpleOS Professional v2.0\n");
    vga_print("=================================\n\n");
    
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    vga_print("[*] Initializing GDT...\n");
    gdt_init();
    
    vga_print("[*] Initializing IDT...\n");
    idt_init();
    
    vga_print("[*] Initializing PIC...\n");
    pic_init();
    
    vga_print("[*] Initializing PIT...\n");
    pit_init();
    
    vga_print("[*] Initializing Paging...\n");
    paging_init();
    
    vga_print("[*] Initializing Scheduler...\n");
    scheduler_init();
    
    vga_set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    vga_print("\n[OK] System ready!\n\n");
    
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    vga_print("Type 'help' for available commands.\n\n");
    vga_print("> ");
    
    asm volatile("sti");
    
    // Wait for timer to start
    while(ticks < 100);
    
    vga_set_color(VGA_COLOR_YELLOW, VGA_COLOR_BLACK);
    vga_print("\n[*] Multitasking enabled!\n> ");
    
    task_switch_enabled = 1;
    
    while(1) asm volatile("hlt");
}
