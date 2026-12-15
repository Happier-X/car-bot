// Only for the standalone, uncalibrated ARM EABI build without a C runtime.
// The normal CCS/GNU build uses the toolchain's libc and compiler runtime.
#ifdef DIRECT3205_FREESTANDING
#include <stddef.h>
#include <stdint.h>

typedef void (*Init)(void);
extern Init __preinit_array_start[], __preinit_array_end[];
extern Init __init_array_start[], __init_array_end[];
extern void _init(void);

void __libc_init_array(void)
{
    for (Init *p = __preinit_array_start; p < __preinit_array_end; ++p) (*p)();
    _init();
    for (Init *p = __init_array_start; p < __init_array_end; ++p) (*p)();
}

void *memset(void *dst, int value, size_t size)
{
    unsigned char *s = dst;
    while (size--) *s++ = (unsigned char)value;
    return dst;
}

void *memcpy(void *dst, const void *src, size_t size)
{
    unsigned char *out = dst;
    const unsigned char *in = src;
    while (size--) *out++ = *in++;
    return dst;
}

// DriverLib computes the UART divisor at initialization.
uint32_t __aeabi_uidiv(uint32_t n, uint32_t d)
{
    if (!d) __builtin_trap();
    uint32_t q = 0;
    for (int i = 31; i >= 0; --i) {
        if ((n >> i) >= d) {
            n -= d << i;
            q |= UINT32_C(1) << i;
        }
    }
    return q;
}
#endif
