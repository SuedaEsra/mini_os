#include <stdint.h>
#include <stddef.h>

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
} __attribute__((packed)) registers_t;

typedef struct {
    int id;
    registers_t regs;
    uint32_t kernel_stack[2048];
} task_t;

// ============================================================================
// PORT I/O & STRING UTILITIES
// ============================================================================
static inline void outb(uint16_t port, uint8_t val) { asm volatile("outb %0, %1" : : "a"(val), "Nd"(port)); }
static inline uint8_t inb(uint16_t port) { uint8_t ret; asm volatile("inb %1, %0" : "=a"(ret) : "Nd"(port)); return ret; }
static inline void io_wait(void) { outb(0x80, 0); }

size_t strlen(const char* s) { size_t len=0; while(s[len]) len++; return len; }
int strcmp(const char* a,const char* b){while(*a&&(*a==*b)){a++;b++;}return*(unsigned char*)a-*(unsigned char*)b;}
void* memset(void* s,int c,size_t n){unsigned char* p=s;while(n--)*p++=(unsigned char)c;return s;}
void itoa(uint32_t val,char* buf,int base){if(val==0){buf[0]='0';buf[1]=0;return;}int i=0;while(val){int r=val%base;buf[i++]=(r>9)?(r-10)+'a':r+'0';val/=base;}buf[i]=0;for(int j=0;j<i/2;j++){char t=buf[j];buf[j]=buf[i-j-1];buf[i-j-1]=t;}}

// ============================================================================
// VGA TEXT MODE
// ============================================================================
#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY 0xB8000

enum vga_color { VGA_COLOR_BLACK=0, VGA_COLOR_BLUE, VGA_COLOR_GREEN, VGA_COLOR_CYAN, VGA_COLOR_RED,
VGA_COLOR_MAGENTA,VGA_COLOR_BROWN,VGA_COLOR_LIGHT_GREY,VGA_COLOR_DARK_GREY,VGA_COLOR_LIGHT_BLUE,
VGA_COLOR_LIGHT_GREEN,VGA_COLOR_LIGHT_CYAN,VGA_COLOR_LIGHT_RED,VGA_COLOR_LIGHT_MAGENTA,VGA_COLOR_LIGHT_BROWN,
VGA_COLOR_WHITE };

uint8_t vga_color_val; uint16_t* vga_buffer; size_t vga_row, vga_col;

void vga_set_color(enum vga_color fg,enum vga_color bg){vga_color_val=fg|(bg<<4);}
void vga_init(){vga_set_color(VGA_COLOR_LIGHT_GREY,VGA_COLOR_BLACK);vga_buffer=(uint16_t*)VGA_MEMORY;vga_row=0;vga_col=0;for(size_t i=0;i<VGA_WIDTH*VGA_HEIGHT;i++)vga_buffer[i]=((uint16_t)vga_color_val<<8)|' ';}
void vga_scroll(){for(size_t y=0;y<VGA_HEIGHT-1;y++)for(size_t x=0;x<VGA_WIDTH;x++)vga_buffer[y*VGA_WIDTH+x]=vga_buffer[(y+1)*VGA_WIDTH+x];for(size_t x=0;x<VGA_WIDTH;x++)vga_buffer[(VGA_HEIGHT-1)*VGA_WIDTH+x]=((uint16_t)vga_color_val<<8)|' ';vga_row=VGA_HEIGHT-1;}
void vga_putchar(char c){if(c=='\n'){vga_col=0;if(++vga_row==VGA_HEIGHT)vga_scroll();}else if(c=='\b'){if(vga_col>0){vga_col--;vga_buffer[vga_row*VGA_WIDTH+vga_col]=((uint16_t)vga_color_val<<8)|' ';}}else{vga_buffer[vga_row*VGA_WIDTH+vga_col]=((uint16_t)vga_color_val<<8)|c;if(++vga_col==VGA_WIDTH){vga_col=0;if(++vga_row==VGA_HEIGHT)vga_scroll();}}}
void vga_print(const char* s){while(*s)vga_putchar(*s++);}
void vga_clear(){vga_init();}

// ============================================================================
// GDT & IDT
// ============================================================================
struct gdt_entry { uint16_t limit_low, base_low; uint8_t base_middle, access, granularity, base_high; } __attribute__((packed));
struct gdt_ptr { uint16_t limit; uint32_t base; } __attribute__((packed));
struct idt_entry { uint16_t base_low, selector; uint8_t zero, flags; uint16_t base_high; } __attribute__((packed));
struct idt_ptr { uint16_t limit; uint32_t base; } __attribute__((packed));

struct gdt_entry gdt[5]; struct gdt_ptr gdt_ptr;
struct idt_entry idt[256]; struct idt_ptr idt_ptr;

extern void gdt_flush(); extern void idt_load(); extern void isr0(), irq0(), irq1();

void gdt_set_gate(int n,uint32_t b,uint32_t l,uint8_t a,uint8_t g){gdt[n].base_low=b&0xFFFF;gdt[n].base_middle=(b>>16)&0xFF;gdt[n].base_high=(b>>24)&0xFF;gdt[n].limit_low=l&0xFFFF;gdt[n].granularity=((l>>16)&0x0F)|(g&0xF0);gdt[n].access=a;}
void gdt_init(){gdt_ptr.limit=(sizeof(struct gdt_entry)*5)-1; gdt_ptr.base=(uint32_t)&gdt; gdt_set_gate(0,0,0,0,0); gdt_set_gate(1,0,0xFFFFFFFF,0x9A,0xCF); gdt_set_gate(2,0,0xFFFFFFFF,0x92,0xCF); gdt_flush();}

void idt_set(uint8_t n,uint32_t b,uint16_t s,uint8_t f){idt[n].base_low=b&0xFFFF;idt[n].base_high=(b>>16)&0xFFFF;idt[n].selector=s;idt[n].zero=0;idt[n].flags=f;}
void idt_init(){idt_ptr.limit=(sizeof(struct idt_entry)*256)-1; idt_ptr.base=(uint32_t)&idt; memset(&idt,0,sizeof(struct idt_entry)*256); for(int i=0;i<32;i++)idt_set(i,(uint32_t)isr0,0x08,0x8E); idt_set(32,(uint32_t)irq0,0x08,0x8E); idt_set(33,(uint32_t)irq1,0x08,0x8E); idt_load();}

// ============================================================================
// PIC & PIT
// ============================================================================
void pic_init(){outb(0x20,0x11);outb(0xA0,0x11);outb(0x21,0x20);outb(0xA1,0x28);outb(0x21,0x04);outb(0xA1,0x02);outb(0x21,0x01);outb(0xA1,0x01);outb(0x21,0x00);outb(0xA1,0x00);}
volatile uint32_t ticks=0;
void pit_init(){uint32_t d=1193180/100; outb(0x43,0x36); outb(0x40,d&0xFF); outb(0x40,(d>>8)&0xFF);}

// ============================================================================
// MEMORY & PAGING
// ============================================================================
extern uint32_t end; uint32_t placement_addr=(uint32_t)&end;
uint32_t page_dir[1024] __attribute__((aligned(4096)));
uint32_t page_tab[1024] __attribute__((aligned(4096)));
void paging_init(){for(int i=0;i<1024;i++){page_tab[i]=(i*4096)|3; page_dir[i]=2;} page_dir[0]=(uint32_t)page_tab|3; asm volatile("mov %0, %%cr3"::"r"(page_dir)); uint32_t cr0; asm volatile("mov %%cr0,%0":"=r"(cr0)); cr0|=0x80000000; asm volatile("mov %0, %%cr0"::"r"(cr0));}

// ============================================================================
// MULTITASKING & SHELL
// ============================================================================
task_t tasks[2]; int current_task=0; volatile int task_switch_enabled=0;
char kbd_buffer[256]; int kbd_idx=0;
const char kbd_us[128]={0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s','d','f','g','h','j','k','l',
';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' '};

void task1_func(){while(1){vga_set_color(VGA_COLOR_LIGHT_GREEN,VGA_COLOR_BLACK);vga_print(" [T1] ");for(volatile int i=0;i<200000000;i++);}}
void task2_func(){while(1){vga_set_color(VGA_COLOR_LIGHT_CYAN,VGA_COLOR_BLACK);vga_print(" [T2] ");for(volatile int i=0;i<200000000;i++);}}

void scheduler_init(){tasks[0].regs.eip=(uint32_t)task1_func; tasks[0].regs.esp=(uint32_t)&tasks[0].kernel_stack[2047];
tasks[1].regs.eip=(uint32_t)task2_func; tasks[1].regs.esp=(uint32_t)&tasks[1].kernel_stack[2047];
for(int i=0;i<2;i++){tasks[i].regs.eflags=0x202; tasks[i].regs.cr3=(uint32_t)page_dir;}}

void shell_execute(const char* cmd){
    if(strcmp(cmd,"help")==0){vga_print("Cmds:\n");vga_print(" help   : Show this message\n");vga_print(" clear  : Clear screen\n");vga_print(" ticks  : Show ticks\n");vga_print(" mem    : Show memory usage\n");vga_print(" reboot : Reboot machine\n");}
    else if(strcmp(cmd,"clear")==0)vga_clear();
    else if(strcmp(cmd,"reboot")==0)outb(0x64,0xFE);
    else if(strcmp(cmd,"ticks")==0){char b[32]; itoa(ticks,b,10); vga_print(b); vga_print("\n");}
    else if(strcmp(cmd,"mem")==0){char b[32]; itoa(placement_addr,b,10); vga_print(b); vga_print(" bytes used\n");}
}

// ============================================================================
// HANDLERS
// ============================================================================
void irq_handler(struct registers* r){
    if(r->int_no>=40) outb(0xA0,0x20); outb(0x20,0x20);
    if(r->int_no==32){ticks++; if(task_switch_enabled && ticks%20==0){current_task=!current_task; r->eip=tasks[current_task].regs.eip; r->useresp=tasks[current_task].regs.esp;}}
    else if(r->int_no==33){uint8_t sc=inb(0x60); if(sc<128 && kbd_us[sc]){char c=kbd_us[sc]; if(c=='\n'){kbd_buffer[kbd_idx]=0; vga_putchar('\n'); shell_execute(kbd_buffer); kbd_idx=0; vga_print("> ");} else if(c=='\b'&&kbd_idx>0){kbd_idx--;vga_putchar('\b');} else if(kbd_idx<255){kbd_buffer[kbd_idx++]=c;vga_putchar(c);}}}
}

void isr_handler(struct registers* r){vga_print("EXCEPTION!");while(1);}

// ============================================================================
// KERNEL MAIN
// ============================================================================
void kernel_main(uint32_t magic,uint32_t addr){
    vga_init();
    vga_print("Hello! My OS is booting...\n");
    gdt_init();
    idt_init();
    pic_init();
    pit_init();
    paging_init();
    scheduler_init();

    vga_set_color(VGA_COLOR_LIGHT_CYAN,VGA_COLOR_BLACK);
    vga_print("SimpleOS Professional v1.0\nType 'help' for commands.\n\n> ");

    asm volatile("sti");
    while(ticks<300);
    task_switch_enabled=1;

    while(1) asm volatile("hlt");
}
