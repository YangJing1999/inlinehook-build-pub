/* probe: 6-argument syscall wrapper test */
typedef long i64;

static inline i64 sc(long n, long a, long b, long c, long d, long e, long f) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a;
    register long x1 __asm__("x1") = b;
    register long x2 __asm__("x2") = c;
    register long x3 __asm__("x3") = d;
    register long x4 __asm__("x4") = e;
    register long x5 __asm__("x5") = f;
    __asm__ volatile("svc #0"
                     : "+r"(x0)
                     : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
                     : "memory");
    return x0;
}
static void puts6(const char *s) {
    long n = 0;
    while (s[n]) n++;
    sc(64, 1, (long)s, n, 0, 0, 0);
}

void _start(void) {
    puts6("h6a wrapper ok\n");
    long fd = sc(56, -100, (long)"/proc/self/comm", 0, 0, 0, 0);
    puts6("h6b open ok\n");
    char b[32];
    long n = sc(63, fd, (long)b, 31, 0, 0, 0);
    puts6("h6c read ok\n");
    if (n > 0) sc(64, 1, (long)b, n, 0, 0, 0);
    sc(57, fd, 0, 0, 0, 0, 0);
    sc(172, 0, 0, 0, 0, 0, 0);
    puts6("h6d getpid ok\n");
    sc(93, 0, 0, 0, 0, 0, 0);
}
