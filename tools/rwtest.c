/* minimal static arm64 client for rwProcMem33 proc node (no libc, raw syscalls) */

typedef unsigned long u64;
typedef long i64;

#define AT_FDCWD (-100)
#define O_RDONLY 0
#define O_RDWR 2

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
static inline i64 s_open(const char *p, long flags) {
    return sc(56, AT_FDCWD, (long)p, flags, 0, 0, 0);
}
static inline i64 s_read(long fd, void *b, long n) { return sc(63, fd, (long)b, n, 0, 0, 0); }
static inline i64 s_write(long fd, const void *b, long n) { return sc(64, fd, (long)b, n, 0, 0, 0); }
static inline i64 s_close(long fd) { return sc(57, fd, 0, 0, 0, 0, 0); }
static inline i64 s_exit(long c) { return sc(93, c, 0, 0, 0, 0, 0); }
static inline i64 s_getpid(void) { return sc(172, 0, 0, 0, 0, 0, 0); }
static inline i64 s_gettid(void) { return sc(178, 0, 0, 0, 0, 0, 0); }

void *memset(void *p, int c, long n) {
    char *q = (char *)p;
    while (n-- > 0) *q++ = (char)c;
    return p;
}
void *memcpy(void *d, const void *s, long n) {
    char *a = (char *)d;
    const char *b = (const char *)s;
    while (n-- > 0) *a++ = *b++;
    return d;
}

static void puts_(const char *s) {
    long n = 0;
    while (s[n]) n++;
    s_write(1, s, n);
}
static void mark(const char *s) {
    puts_("[mark] ");
    puts_(s);
    puts_("\n");
}
static void put_dec(long v) {
    char t[24];
    int i = 0;
    if (v < 0) { puts_("-"); v = -v; }
    if (v == 0) { puts_("0"); return; }
    while (v > 0 && i < 24) { t[i++] = '0' + (v % 10); v /= 10; }
    while (i > 0) { char c = t[--i]; s_write(1, &c, 1); }
}
static void put_hex(u64 v) {
    int i;
    puts_("0x");
    for (i = 15; i >= 0; i--) {
        int d = (int)((v >> (i * 4)) & 0xf);
        char c = d < 10 ? '0' + d : 'a' + d - 10;
        s_write(1, &c, 1);
    }
}

#define KEY "e84523d7b60d5d341a7c4d1861773ecd"
#define MAP_ENTRY 1044
#define BUFMAX 65536

struct __attribute__((packed)) hdr_t {
    char cmd;
    u64 p1, p2, p3;
    u64 buf_size;
};
struct __attribute__((packed)) init_t {
    int pid;
    int tgid;
    char name[17];
    char auxv[1024];
    int auxv_size;
};

static char buf[BUFMAX + 64] __attribute__((aligned(16)));

static i64 do_cmd(long fd, char cmd, u64 p1, u64 p2, u64 p3, u64 payload) {
    struct hdr_t *h = (struct hdr_t *)buf;
    h->cmd = cmd;
    h->p1 = p1;
    h->p2 = p2;
    h->p3 = p3;
    h->buf_size = payload;
    return s_read(fd, buf, sizeof(struct hdr_t) + payload);
}

static void report(const char *tag, i64 r) {
    puts_(tag);
    puts_(" = ");
    put_dec(r);
    puts_("\n");
}

void _start(void) {
    char comm[32];
    int i, n;
    long fd;
    i64 r;
    struct init_t *ini;
    long mypid;
    long mytid;

    mark("m-0 enter");
    mypid = s_getpid();
    mytid = s_gettid();
    mark("m-1 gotpid");

    comm[0] = 0;
    fd = s_open("/proc/self/comm", O_RDONLY);
    if (fd >= 0) {
        n = (int)s_read(fd, comm, 31);
        if (n > 0) {
            while (n > 0 && (comm[n - 1] == '\n' || comm[n - 1] == '\r')) comm[--n] = 0;
        }
        s_close(fd);
    }
    mark("m-2 gotcomm");
    puts_("mypid="); put_dec(mypid); puts_(" tgid="); put_dec(mytid);
    puts_(" comm="); puts_(comm); puts_("\n");

    fd = s_open("/proc/" KEY "/" KEY, O_RDWR);
    puts_("opennode = "); put_dec(fd); puts_("\n");
    if (fd < 0) s_exit(1);
    mark("m-3 opened node");

    ini = (struct init_t *)(buf + sizeof(struct hdr_t));
    memset(ini, 0, sizeof(struct init_t));
    ini->pid = (int)mypid;
    ini->tgid = (int)mytid;
    for (i = 0; i < 16 && comm[i]; i++) ini->name[i] = comm[i];
    ini->auxv_size = 0;
    fd = s_open("/proc/self/auxv", O_RDONLY);
    if (fd >= 0) {
        n = (int)s_read(fd, ini->auxv, 1024);
        ini->auxv_size = n > 0 ? n : 0;
        s_close(fd);
    }
    puts_("auxv_size="); put_dec(ini->auxv_size); puts_("\n");
    fd = s_open("/proc/" KEY "/" KEY, O_RDWR);
    mark("m-4 calling init");
    r = do_cmd(fd, 1, 0, 0, 0, sizeof(struct init_t));
    report("CMD_INIT_DEVICE_INFO", r);
    mark("m-5 init done");

    r = do_cmd(fd, 9, 0, 0, 0, 0);
    report("CMD_GET_PID_LIST(count)", r);
    mark("m-6 pidlist done");

    long target = 1;
    {
        long tf = s_open("/proc/1", O_RDONLY);
        if (tf < 0) target = mypid;
        else s_close(tf);
    }
    r = do_cmd(fd, 2, (u64)target, 0, 0, 8);
    report("CMD_OPEN_PROCESS", r);
    if (r < 0) { puts_("stop: open failed\n"); s_exit(2); }
    u64 handle = *(u64 *)(buf + sizeof(struct hdr_t));
    puts_("handle="); put_hex(handle); puts_("\n");
    mark("m-7 opened process");

    r = do_cmd(fd, 6, handle, 0, 0, 0);
    report("CMD_MAPS_COUNT", r);
    long cnt = r;
    mark("m-8 maps count done");

    if (cnt > 0) {
        long lim = cnt > 60 ? 60 : cnt;
        r = do_cmd(fd, 7, handle, 0, 0, (u64)(lim * MAP_ENTRY + 1));
        report("CMD_MAPS_LIST", r);

        long got = r;
        long k;
        puts_("first maps:\n");
        for (k = 0; k < got && k < 5; k++) {
            char *e = buf + sizeof(struct hdr_t) + k * MAP_ENTRY;
            u64 st = *(u64 *)e, en = *(u64 *)(e + 8);
            puts_("  "); put_hex(st); puts_("-"); put_hex(en);
            puts_(" r="); put_dec(e[16]); puts_(" w="); put_dec(e[17]);
            puts_(" x="); put_dec(e[18]); puts_(" path="); puts_(e + 20); puts_("\n");
        }
        mark("m-9 maps list done");
        long idx = -1;
        for (k = 0; k < got; k++) {
            char *e = buf + sizeof(struct hdr_t) + k * MAP_ENTRY;
            if (e[16] == 1 && e[18] == 1) { idx = k; break; }
        }
        if (idx < 0)
            for (k = 0; k < got; k++) {
                char *e = buf + sizeof(struct hdr_t) + k * MAP_ENTRY;
                if (e[16] == 1) { idx = k; break; }
            }
        if (idx >= 0) {
            u64 addr = *(u64 *)(buf + sizeof(struct hdr_t) + idx * MAP_ENTRY);
            puts_("read addr="); put_hex(addr); puts_("\n");
            r = do_cmd(fd, 8, handle, addr, 0, 0);
            report("CMD_CHECK_PHY", r);

            r = do_cmd(fd, 3, handle, addr, 0, 8);
            report("CMD_READ_MEMORY", r);
            if (r > 0) {
                char *d = buf + sizeof(struct hdr_t);
                puts_("bytes:");
                for (k = 0; k < r && k < 8; k++) { puts_(" "); put_hex((u64)(unsigned char)d[k]); }
                puts_("\n");
            }
            mark("m-10 read done");
        }
    }

    r = do_cmd(fd, 10, handle, 0, 0, 8);
    report("CMD_RSS", r);
    if (r >= 0) { puts_("rss_bytes="); put_dec(*(i64 *)(buf + sizeof(struct hdr_t))); puts_("\n"); }

    r = do_cmd(fd, 5, handle, 0, 0, 0);
    report("CMD_CLOSE_PROCESS", r);

    s_close(fd);
    puts_("done\n");
    s_exit(0);
}
