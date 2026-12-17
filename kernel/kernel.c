#include <stdint.h>
#include <stddef.h>
#include "multiboot.h"
#include "terminal.h"
#include "kprintf.h"
#include "gdt.h"
#include "idt.h"
#include "syscall.h"
#include "pmm.h"
#include "paging.h"
#include "kheap.h"
#include "pic.h"
#include "pit.h"
#include "keyboard.h"
#include "floppy.h"
#include "part.h"
#include "vfs.h"
#include "ramfs.h"
#include "devfs.h"
#include "procfs.h"
#include "ext2.h"
#include "proc.h"
#include "io.h"

#define HZ 100

// Provided by the linker script (see below)
extern char _kernel_start[], _etext[], _edata[], _end[];

static void halt(void) {
    for (;;) __asm__ volatile ("cli; hlt");
}

static void panic(const char *msg) {
    __asm__ volatile ("cli");
    kprintf("Kernel panic: %s\n", msg);
    kprintf("In swapper task - not syncing\n");
    halt();
}

// REMOVE IF ISSUES HAPPEN
static inline uint8_t io_inb(uint16_t port) {
    uint8_t ret;
    asm volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void io_outb(uint16_t port, uint8_t val) {
    asm volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

void sleepkrnl(uint32_t ms) {
    // Enable PIT Channel 2 gate (bit 0) and keep PC speaker off (bit 1 = 0)
    io_outb(0x61, (io_inb(0x61) & 0xFD) | 0x01);

    for (uint32_t i = 0; i < ms; i++) {
        // Channel 2, lobyte/hibyte, Mode 0 (OUT goes low immediately)
        io_outb(0x43, 0xB0);

        // 1193182 Hz / 1000 = 1193 ticks (~1 ms)
        io_outb(0x42, 1193 & 0xFF);
        io_outb(0x42, (1193 >> 8) & 0xFF);

        // Wait until Channel 2 OUT (bit 5 of port 0x61) goes high
        while ((io_inb(0x61) & 0x20) == 0) {
            asm volatile("pause");
        }
    }
}
// REMOVE IF ISSUES HAPPEN

// ---------- delay loop calibration (BogoMIPS) ---------- //

static void delay_loop(uint32_t n) {
    while (n--) __asm__ volatile ("");
}

// Returns the number of loop iterations that fit in one timer tick
static uint32_t calibrate_delay(void) {
    uint32_t lpt = 1, t;

    // Coarse: find the first power of two that takes longer than one tick
    while ((lpt <<= 1) != 0) {
        t = pit_ticks();
        while (pit_ticks() == t) ;          // sync to a tick edge
        t = pit_ticks();
        delay_loop(lpt);
        if (pit_ticks() != t) break;
    }

    // Fine: binary-refine the lower bits
    uint32_t res = lpt >> 1, bit = res;
    while ((bit >>= 1) != 0) {
        res |= bit;
        t = pit_ticks();
        while (pit_ticks() == t) ;
        t = pit_ticks();
        delay_loop(res);
        if (pit_ticks() != t) res &= ~bit;
    }
    return res ? res : 1;
}

// ---------- floppy drive types from the CMOS ---------- //

static const char *floppy_type_name(unsigned t) {
    switch (t) {
    case 1: return "360K";
    case 2: return "1.2M";
    case 3: return "720K";
    case 4: return "1.44M";
    case 5: return "2.88M";
    default: return NULL;
    }
}

static void print_floppy_types(void) {
    outb(0x70, 0x10);
    uint8_t v = inb(0x71);
    const char *fd0 = floppy_type_name(v >> 4);
    const char *fd1 = floppy_type_name(v & 0xF);

    kprintf("Floppy drive(s):");
    if (fd0) kprintf(" fd0 is %s", fd0);
    if (fd1) kprintf("%s fd1 is %s", fd0 ? "," : "", fd1);
    if (!fd0 && !fd1) kprintf(" none");
    kprintf("\n");
}

// ---------- console ---------- //

static void print_console(void) {
    // VGA misc output register: bit 0 set = colour (CRTC at 0x3Dx)
    int colour = inb(0x3CC) & 1;
    kprintf("Console: %s VGA+ %dx%d, 1 virtual console\n",
            colour ? "colour" : "monochrome", (int)TERM_COLS, (int)TERM_ROWS);
}

// ---------- serial ports ---------- //

static const struct { uint16_t base; uint8_t irq; } com_ports[] = {
    { 0x3F8, 4 }, { 0x2F8, 3 }, { 0x3E8, 4 }, { 0x2E8, 3 },
};

// Returns the UART type, or NULL when no UART answers at `base`
static const char *uart_type(uint16_t base) {
    // Presence: the line control register must read back what we wrote,
    //   and an empty port floats high (LSR reads 0xFF)
    outb(base + 3, 0x03);
    if (inb(base + 3) != 0x03 || inb(base + 5) == 0xFF) return NULL;

    // FIFO test: IIR bits 7-6 report the FIFO state once it is enabled
    outb(base + 2, 0x01);
    uint8_t id = inb(base + 2) >> 6;
    outb(base + 2, 0x00);
    if (id == 3) return "16550A";
    if (id == 2) return "16550";

    // No FIFO: the 8250 has no scratch register, the 16450 does
    outb(base + 7, 0xA5);
    uint8_t a = inb(base + 7);
    outb(base + 7, 0x5A);
    uint8_t b = inb(base + 7);
    return (a == 0xA5 && b == 0x5A) ? "16450" : "8250";
}

static void probe_serial(void) {
    kprintf("Serial driver version 0.1 with no serial options enabled\n");

    int n = 0;
    for (unsigned i = 0; i < sizeof(com_ports) / sizeof(com_ports[0]); i++) {
        const char *t = uart_type(com_ports[i].base);
        if (!t) continue;
        kprintf("tty%02d at 0x%04x (irq = %d) is a %s\n",
                n++, com_ports[i].base, com_ports[i].irq, t);
    }
}

// ---------- parallel ports ---------- //

static void probe_parallel(void) {
    static const uint16_t lp_ports[] = { 0x3BC, 0x378, 0x278 };
    int n = 0;

    for (unsigned i = 0; i < sizeof(lp_ports) / sizeof(lp_ports[0]); i++) {
        uint16_t b = lp_ports[i];

        // The data latch must hold both test patterns; an empty bus reads 0xFF
        outb(b, 0xAA);
        outb(0x80, 0);                  // short I/O delay
        if (inb(b) != 0xAA) continue;
        outb(b, 0x55);
        outb(0x80, 0);
        if (inb(b) != 0x55) continue;

        kprintf("lp_init: lp%d exists (%u), using polling driver\n", ++n, i);
    }
}

// ---------- the memory line ---------- //

static void print_memory(struct multiboot_info *mbi) {
    uint32_t total = 1024 + mbi->mem_upper;                 // KiB, including the 640K-1M hole
    uint32_t avail = pmm_free_frames() * 4;
    uint32_t code  = (uint32_t)(_etext - _kernel_start) / 1024;
    uint32_t data  = (uint32_t)(_end - _etext) / 1024;
    uint32_t rsvd  = total - avail - code - data;

    kprintf("Memory: %uk/%uk available (%uk kernel code, %uk reserved, %uk data)\n",
            avail, total, code, rsvd, data);
}

void kernel_main(uint32_t magic, struct multiboot_info *mbi) {
    terminal_init();

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        kprintf("Not booted by a Multiboot loader! (magic=%x)\n", magic);
        halt();
    }

    // Core setup runs silently, like the early Linux boot

    terminal_setcolor(VGA_LIGHT_GREEN, VGA_BLACK);
    kprintf("Starting FloppyUX");
    sleepkrnl(100);
    kprintf(".");
    sleepkrnl(100);
    kprintf(".");
    sleepkrnl(100);
    kprintf(".\n");
    terminal_setcolor(VGA_LIGHT_GREY, VGA_BLACK);

    gdt_init();
    idt_init();
    syscall_init();
    pmm_init(mbi);
    paging_init();
    kheap_init();
    pic_remap();
    pit_init(HZ);
    keyboard_init();
    __asm__ volatile ("sti");                   // the delay calibration needs the timer

    print_console();
    probe_serial();
    probe_parallel();

    kprintf("Calibrating delay loop.. ");
    uint32_t lpt = calibrate_delay();
    uint32_t bm  = lpt / 50;                    // lpt * HZ / 500000, in hundredths
    kprintf("ok - %u.%02u BogoMIPS\n", bm / 100, bm % 100);

    print_memory(mbi);

    int ndrives = floppy_init();
    print_floppy_types();
    (void)ndrives;

    kprintf("FloppyUX version %s (%s@%s) #1 %s %s\n",
            OS_RELEASE, BUILD_USER, BUILD_HOST, __DATE__, __TIME__);

    // The root filesystem lives in the first Linux partition of the disk;
    // a disk without a partition table is one bare ext2 filesystem.
    uint32_t root_lba = 0, root_sectors = 0;
    kprintf("Partition check:\n");
    if (part_find_linux(0, &root_lba, &root_sectors) == 0)
        kprintf("  fd0: fd0p1 (%u KiB at sector %u)\n", root_sectors / 2, root_lba);
    else
        kprintf("  fd0: (no partition table)\n");

    vfs_init();
    struct vfs_node *root = ext2_mount(0, root_lba);
    if (!root) panic("VFS: Unable to mount root fs on fd0");

    vfs_mount_type("/", root, "ext2");
    kprintf("VFS: Mounted root (ext2 filesystem).\n");

    hostname_load("/etc/hostname");

    // vfs_mount_type("/tmp", ramfs_create_root(), "ramfs");
    // vfs_mount_type("/dev", devfs_create(), "devfs");
    // vfs_mount_type("/proc", procfs_create(), "proc");

    kprintf("Starting init: /sbin/init\n");
    if (proc_spawn_init("/sbin/init") != 0)
        panic("No init found. Try passing init= option to kernel.");

    proc_start();                               // never returns
}
