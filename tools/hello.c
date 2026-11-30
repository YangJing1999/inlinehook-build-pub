/* tinv static arm64 probe: write + exit only */
typedef long i64;

static inline i64 sc(long n, long a, long b, long c) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a;
    register long x1 __asm__("x1") = b;
    register long x2 __asm__("x2") = c;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory");
    return x0;
}

void _start(void) {
    sc(64, 1, (long)"hi from rwtest probe\n", 21);
    sc(93, 0, 0, 0);
}
