/*
 * syscalls.c - Minimal "operating system" functions for newlib (the C
 * library shipped with arm-none-eabi-gcc).
 *
 * Functions like printf() and malloc() eventually call low-level functions
 * such as _write() and _sbrk(). On a PC the OS provides them; on bare metal
 * we must. Most of them just report "not supported".
 *
 * _write() is declared weak here and discards output. Any module that wants
 * printf() to go somewhere (e.g. a UART) defines its own _write(), which
 * overrides this one at link time - see lesson 04 or platform/board.
 */
#include <errno.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

#undef errno
extern int errno;

/* ---- Heap: used by malloc() ------------------------------------------ */
extern uint8_t end;              /* linker script: first free byte after .bss */
extern uint8_t _estack;          /* linker script: top of RAM / stack          */
extern uint32_t _Min_Stack_Size; /* linker script: reserved stack size         */

void *_sbrk(ptrdiff_t increment)
{
    static uint8_t *heap_end = NULL;
    const uint8_t *limit = &_estack - (uint32_t)&_Min_Stack_Size;

    if (heap_end == NULL) {
        heap_end = &end;
    }
    if (heap_end + increment > limit) {
        errno = ENOMEM;
        return (void *)-1;
    }
    uint8_t *prev = heap_end;
    heap_end += increment;
    return prev;
}

/* ---- Output ---------------------------------------------------------- */
__attribute__((weak)) int _write(int file, char *ptr, int len)
{
    (void)file;
    (void)ptr;
    return len; /* pretend everything was written */
}

/* ---- Stubs ----------------------------------------------------------- */
int _read(int file, char *ptr, int len)
{
    (void)file;
    (void)ptr;
    (void)len;
    return 0; /* EOF */
}

int _close(int file)
{
    (void)file;
    return -1;
}

int _fstat(int file, struct stat *st)
{
    (void)file;
    st->st_mode = S_IFCHR; /* character device: makes stdout unbuffered-friendly */
    return 0;
}

int _isatty(int file)
{
    (void)file;
    return 1;
}

int _lseek(int file, int ptr, int dir)
{
    (void)file;
    (void)ptr;
    (void)dir;
    return 0;
}

int _open(const char *name, int flags, int mode)
{
    (void)name;
    (void)flags;
    (void)mode;
    errno = ENOSYS;
    return -1;
}

int _getpid(void)
{
    return 1;
}

int _kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}

__attribute__((noreturn)) void _exit(int status)
{
    (void)status;
    for (;;) {
    }
}
