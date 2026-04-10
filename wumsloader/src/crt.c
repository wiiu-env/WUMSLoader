#include <coreinit/debug.h>
#include <coreinit/thread.h>

void __init_wut_malloc();

void __init_wut_newlib();

void __init_wut_thread();

void __init_wut_devoptab();

void __attribute__((weak)) __init_wut_socket();

void __fini_wut_malloc();

void __fini_wut_newlib();

void __fini_wut_devoptab();

void __attribute__((weak)) __fini_wut_socket();

void __attribute__((weak))
init_wut() {
    __init_wut_thread();
    __init_wut_malloc();
    __init_wut_newlib();
    __init_wut_devoptab();
    if (&__init_wut_socket) __init_wut_socket();
}

void __attribute__((weak))
fini_wut() {
    __fini_wut_devoptab();
    __fini_wut_newlib();
    __fini_wut_malloc();
}

struct _reent *__getreent(void) {
    return _GLOBAL_REENT;
}
