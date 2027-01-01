/*
 * Copyright (c) 2026-2027 Shivambiomed (Shivam Singh Bhardwaj / Shivam Kumar)
 * Official Repository: https://github.com/shivambiomed/TB7305X-Shivambiomed-Kernel-Research
 * License: All Rights Reserved. Unauthorized re-upload without attribution prohibited.
 */

typedef unsigned long u64;
typedef unsigned int u32;

static long sc3(long n, long a, long b, long c)
{
    register long x0 __asm__("x0") = a;
    register long x1 __asm__("x1") = b;
    register long x2 __asm__("x2") = c;
    register long x3 __asm__("x3") = 0;
    register long x8 __asm__("x8") = n;
    __asm__ volatile("svc 0"
        : "+r"(x0)
        : "r"(x1), "r"(x2), "r"(x3), "r"(x8)
        : "memory");
    return x0;
}

static void out(const char *s, long n)
{
    sc3(64, 1, (long)s, n);
}

static void hex(u32 v)
{
    char b[] = "0x00000000\n";
    const char h[] = "0123456789abcdef";
    for (int i = 0; i < 8; i++)
        b[9-i] = h[(v >> (i*4)) & 15];
    out(b, 11);
}

void _start(void)
{
    long fd = sc3(56, -100, (long)"/dev/devmap", 0);
    if (fd < 0) {
        out("OPEN_FAILED\n", 12);
        hex((u32)fd);
        sc3(93, 1, 0, 0);
    }

    const u32 cmd = 0x80046401;
    u32 index = 30;
    out("EFUSE_30: ", 10);
    long r = sc3(29, fd, cmd, (long)&index);
    if (r < 0) out("IOCTL_FAILED\n", 13);
    else hex(index);

    index = 29;
    out("EFUSE_29: ", 10);
    r = sc3(29, fd, cmd, (long)&index);
    if (r < 0) out("IOCTL_FAILED\n", 13);
    else hex(index);

    sc3(57, fd, 0, 0);
    sc3(93, 0, 0, 0);
}
