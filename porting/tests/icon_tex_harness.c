/* Compiled ARM Unicorn regression harness for ms_local_icon_tex_c (Issue #4B). GPL-3.0-or-later. */
#include "icon_tex.c"

uint32_t g_main_base = 0x200000;
void logf(const char *fmt, ...) { (void)fmt; }
void __aeabi_memclr4(void *p, uint32_t n)
{
    volatile uint8_t *out = p;
    while (n--) *out++ = 0;
}

int test_icon_tex(uint32_t *regs, uint32_t size, const uint32_t *hdr)
{
    return ms_local_icon_tex_c(regs, size, hdr);
}
