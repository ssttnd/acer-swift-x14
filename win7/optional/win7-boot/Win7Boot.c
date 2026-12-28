// Win7Boot.efi: a hardware check screen in the style of old AMI BIOSes, then the Windows 7 boot animation, then the normal Windows
// Boot Manager, unchanged. Any key skips the screens. If anything fails, the program returns and the firmware takes its next boot entry.
// The check screen shows what the firmware really reports (SMBIOS, processor, disks). Memory and disks are really tested.
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64; typedef long long i64; typedef u64 St; typedef u16 C16;
#define ERR(s) ((i64)(s) < 0)

typedef struct { u32 a; u16 b, c; u8 d[8]; } Guid;
typedef struct { u8 type, sub, len[2]; } Path;
typedef struct { u8 b, g, r, x; } Px;
typedef struct { u32 version, w, h, format, mask[4], line; } GopInfo;
typedef struct { u32 max, mode; GopInfo* info; u64 infoSize, fb, fbSize; } GopMode;
typedef struct Gop { void *query, *set; St (*blt)(struct Gop*, Px*, u32 op, u64 sx, u64 sy, u64 dx, u64 dy, u64 w, u64 h, u64 delta); GopMode* mode; } Gop;
typedef struct Input { void* reset; St (*read)(struct Input*, u32* key); void* event; } Input;
typedef struct { u32 id; u8 removable, present, partition, readOnly, cache; u32 block, align; u64 last; } Media;
typedef struct BlockIo { u64 rev; Media* media; void* reset; St (*read)(struct BlockIo*, u32 id, u64 at, u64 size, void* data); } BlockIo;
typedef struct File { u64 rev; St (*open)(struct File*, struct File**, const C16*, u64 mode, u64 attr); St (*close)(struct File*); St (*del)(struct File*); St (*read)(struct File*, u64*, void*); St (*write)(struct File*, u64*, const void*); } File;
typedef struct Fs { u64 rev; St (*open)(struct Fs*, File**); } Fs;
typedef struct { u32 rev; void *parent, *system, *device; Path* path; void* reserved; u32 optSize; void *options, *base; } Loaded;
typedef void (*Notify)(void*, void*);
typedef struct {
    u8 hdr[24]; void *raiseTpl, *restoreTpl; St (*allocPages)(u32 how, u32 type, u64 pages, u64* at); St (*freePages)(u64 at, u64 pages); void* memMap; St (*alloc)(u32, u64, void**); St (*free)(void*);
    St (*createEvent)(u32, u64, Notify, void*, void**); St (*setTimer)(void*, u32, u64); void *wait, *signal; St (*closeEvent)(void*); void *check, *inst, *reinst, *uninst;
    St (*protocol)(void*, const Guid*, void**); void *res, *regNotify; St (*locateHandle)(u32, const Guid*, void*, u64*, void**); void *locatePath, *config;
    St (*load)(u8, void*, Path*, void*, u64, void**); St (*start)(void*, u64*, C16**); void* exit; St (*unload)(void*); void *exitBoot, *count; St (*stall)(u64); St (*watchdog)(u64, u64, u64, C16*);
    void *conn, *disc, *openP, *closeP, *infoP, *perHandle; St (*handles)(u32, const Guid*, void*, u64*, void***); St (*locate)(const Guid*, void*, void**);
} Boot;
typedef struct { u8 hdr[24]; C16* vendor; u32 rev; void* inHandle; Input* in; void *outHandle, *out, *errHandle, *err, *runtime; Boot* boot; u64 tables; struct { Guid id; void* p; }* table; } Sys;

static const Guid kGop = {0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}}, kBlock = {0x964e5b21, 0x6459, 0x11d2, {0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}},
    kFs = {0x964e5b22, 0x6459, 0x11d2, {0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}}, kPath = {0x09576e91, 0x6d3f, 0x11d2, {0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}},
    kLoaded = {0x5b1b31a1, 0x9562, 0x11d2, {0x8e, 0x3f, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b}}, kUsb = {0x2b2f68d6, 0x0cd2, 0x44cf, {0x8e, 0x8b, 0xbb, 0xa2, 0x0b, 0x1b, 0x5b, 0x75}},
    kNvme = {0x52c78312, 0x8edc, 0x4233, {0x98, 0xf2, 0x1a, 0x1a, 0xa5, 0xe3, 0x88, 0xa5}},
    kAcpi = {0x8868e871, 0xe4f1, 0x11d3, {0xbc, 0x22, 0, 0x80, 0xc7, 0x3c, 0x88, 0x81}},
    kSm3 = {0xf2fd1544, 0x9794, 0x4a2c, {0x99, 0x2e, 0xe5, 0xbb, 0xcf, 0x20, 0xe3, 0x94}}, kSm2 = {0xeb9d2d31, 0x2d88, 0x11d3, {0x9a, 0x16, 0, 0x90, 0x27, 0x3f, 0xc1, 0x4d}};

#define BIN(n) __asm__(".section .rdata,\"dr\"\n.globl " #n "\n.balign 16\n" #n ":\n.incbin \"assets/" #n ".bin\"\n.text\n"); extern const u8 n[]
BIN(font); BIN(logo); BIN(title); BIN(copyright); BIN(orb);

void* memset(void* d, int v, u64 n) { u8* p = d; while (n--) *p++ = (u8)v; return d; }
void* memcpy(void* d, const void* s, u64 n) { u8* p = d; const u8* q = s; while (n--) *p++ = *q++; return d; }
static int Same(const Guid* a, const Guid* b) { const u64 *x = (const u64*)a, *y = (const u64*)b; return x[0] == y[0] && x[1] == y[1]; }

static Sys* S; static Boot* B; static Gop* G; static u32 W, H; static Px* buf; static u32 side; static int skip, second;
static char logText[4096]; static u32 logLen;

// ---- text
static char* Put(char* o, const char* s) { while (*s) *o++ = *s++; *o = 0; return o; }
static char* Num(char* o, u64 v) { char t[24]; int n = 0; do t[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *o++ = t[--n]; *o = 0; return o; }
static char* Hex(char* o, u64 v) { for (int i = 60; i >= 0; i -= 4) *o++ = "0123456789abcdef"[v >> i & 15]; *o = 0; return o; }
static void Log(const char* s, u64 v) { char b[200]; char* o = Hex(Put(Put(b, s), ": "), v); o = Put(o, "\r\n"); for (char* p = b; *p && logLen < sizeof logText; p++) logText[logLen++] = *p; }

static void Fill(u32 x, u32 y, u32 w, u32 h, Px c) { if (x < W && y < H) G->blt(G, &c, 0, 0, 0, x, y, x + w > W ? W - x : w, y + h > H ? H - y : h, 0); }
static u32 kx, ky, row;  // size of a font point
static void Text(u32 col, u32 line, const char* s, Px c) {
    const Px none = {0, 0, 0, 0};
    for (; *s; s++, col++) {
        const u8* g = font + 4 + (u8)*s * 19; u32 w = 8 * kx, h = 19 * ky, x = (col + 1) * w, y = line * h;
        if (x + w > W || y + h > H) return;
        for (u32 j = 0; j < h; j++) for (u32 i = 0; i < w; i++) buf[j * w + i] = g[j / ky] & 128 >> i / kx ? c : none;
        G->blt(G, buf, 2, 0, 0, x, y, w, h, 0);
    }
}
static const Px kGrey = {168, 168, 168, 0}, kWhite = {255, 255, 255, 0};
static void Line(const char* s) { Text(0, row++, s, kGrey); }
static void Wait(u32 ms) { for (; ms && !skip; ms -= ms < 10 ? ms : 10) { u32 k; if (!ERR(S->in->read(S->in, &k))) skip = 1; B->stall(10000); } }

// ---- what the firmware knows
static const u8 *sm, *smEnd;
static const char* SmStr(const u8* e, u8 n) { const char* s = (const char*)e + e[1]; if (!n) return ""; while (--n) { while (*s) s++; s++; if (!*s) return ""; } return s; }
static const u8* SmNext(const u8* e, int type) {
    for (;;) {
        if (!e) e = sm; else { const u8* p = e + e[1]; while (p + 1 < smEnd && (p[0] || p[1])) p++; e = p + 2; }
        if (!e || e + 4 > smEnd || e[1] < 4 || e[0] == 127) return 0;
        if (e[0] == type) return e;
    }
}
static u16 W16(const u8* p) { return (u16)(p[0] | p[1] << 8); }
static u32 W32(const u8* p) { return W16(p) | (u32)W16(p + 2) << 16; }
static void Cpuid(u32 leaf, u32* r) { __asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0)); }
static char* Trim(char* o, const char* s, int max) { while (*s == ' ') s++; char* e = o; while (*s && max--) { *o++ = *s; if (*s++ != ' ') e = o; } *e = 0; return e; }

// ---- pictures: 8-bit coverage or 24-bit frames, scaled with smoothing
static u32 Mix(u32 a, u32 b, u32 c, u32 d, u32 fx, u32 fy) { return ((a * (256 - fx) + b * fx) * (256 - fy) + (c * (256 - fx) + d * fx) * fy) >> 16; }
static void Cover(const u8* t, u32 cy, u32 light) {
    u32 sw = W16(t), sh = W16(t + 2), w = (u32)((u64)sw * H / 1800), h = (u32)((u64)sh * H / 1800); t += 4; if (!w || !h || w > W || w * h > side * side) return;
    for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) {
        u32 fx = (u32)((u64)x * 256 * sw / w), fy = (u32)((u64)y * 256 * sh / h), ix = fx >> 8, iy = fy >> 8, jx = ix + 1 < sw ? ix + 1 : ix, jy = iy + 1 < sh ? iy + 1 : iy;
        u8 v = (u8)(Mix(t[iy * sw + ix], t[iy * sw + jx], t[jy * sw + ix], t[jy * sw + jx], fx & 255, fy & 255) * light / 255); Px p = {v, v, v, 0}; buf[y * w + x] = p;
    }
    G->blt(G, buf, 2, 0, 0, (W - w) / 2, (u32)((u64)cy * H / 768) - h / 2, w, h, 0);
}
static u32 frame, orbSize;
static void Orb(void) {
    const u8* f = orb + frame * 120000; u32 n = orbSize;
    for (u32 y = 0; y < n; y++) {
        u32 fy = y * 199 * 256 / n, iy = fy >> 8; const u8 *a = f + iy * 600, *b = a + 600;
        for (u32 x = 0; x < n; x++) {
            u32 fx = x * 199 * 256 / n, i = (fx >> 8) * 3; u8* o = (u8*)&buf[y * n + x];
            for (int c = 0; c < 3; c++) o[c] = (u8)Mix(a[i + c], a[i + 3 + c], b[i + c], b[i + 3 + c], fx & 255, fy & 255);
        }
    }
    G->blt(G, buf, 2, 0, 0, (W - n) / 2, 290 * H / 768, n, n, 0);
    if (++frame == 105) frame = 60;  // 0-59 once, 60-104 over and over, 15 a second: as in Windows 7
}

static u64 Tsc(void) { u32 a, d; __asm__ volatile("rdtsc" : "=a"(a), "=d"(d)); return (u64)d << 32 | a; }

// Started from GRUB, there is no id of the settings; the installer has left a copy of it in a file.
static void Options(void* device, Loaded* child) {
    static u8 data[1024]; Fs* fs; File *root, *f; u64 n = sizeof data;
    if (ERR(B->protocol(device, &kFs, (void**)&fs)) || ERR(fs->open(fs, &root))) return;
    if (!ERR(root->open(root, &f, u"\\EFI\\Win7Boot\\options.bin", 1, 0))) { if (!ERR(f->read(f, &n, data)) && n) { child->options = data; child->optSize = (u32)n; } f->close(f); }
    root->close(root);
}

// Windows Boot Manager draws the maker's logo, which it takes from the ACPI table BGRT. As HackBGRT does, points the table to a picture of our own,
// here a small black square, so the screen stays black. The table lives in memory: this lasts for one start.
static u32 NoLogo(void) {
    u8 *x = 0, *t = 0, *m; for (u64 i = 0; i < S->tables; i++) if (Same(&S->table[i].id, &kAcpi)) x = *(u8**)((u8*)S->table[i].p + 24);
    if (!x || W32(x) != 0x54445358) return 1;
    for (u32 i = 36; i + 8 <= W32(x + 4); i += 8) { u8* e = (u8*)(W32(x + i) | (u64)W32(x + i + 4) << 32); if (e && W32(e) == 0x54524742) t = e; }
    if (!t || W32(t + 4) < 56) return 2;
    const u32 side = 16, size = 54 + side * side * 3; if (ERR(B->alloc(4, size, (void**)&m))) return 3;
    memset(m, 0, size); m[0] = 'B'; m[1] = 'M'; *(u32*)(m + 2) = size; m[10] = 54; m[14] = 40; m[18] = side; m[22] = side; m[26] = 1; m[28] = 24; *(u32*)(m + 34) = size - 54;
    t[38] = 0; t[39] = 0; *(u64*)(t + 40) = (u64)m; *(u32*)(t + 48) = (W - side) / 2; *(u32*)(t + 52) = (H - side) / 2;
    u8 sum = 0; t[9] = 0; for (u32 i = 0; i < W32(t + 4); i++) sum += t[i]; t[9] = (u8)-sum; return 0;
}

static void SaveLog(void* device) {
    Fs* fs; File *root, *f; u64 n = logLen;
    if (ERR(B->protocol(device, &kFs, (void**)&fs)) || ERR(fs->open(fs, &root))) return;
    const C16* name = second ? u"\\EFI\\Win7Boot\\boot2.log" : u"\\EFI\\Win7Boot\\boot.log";
    if (!ERR(root->open(root, &f, name, 3, 0))) f->del(f);
    if (!ERR(root->open(root, &f, name, 0x8000000000000003ull, 0))) { f->write(f, &n, logText); f->close(f); }
    root->close(root);
}

// ---- real tests. They only read the disks; memory is tested where nothing is stored.
static int bad;
static void Result(char* o, int ok, const char* good, const char* wrong) { Put(o, ok ? good : wrong); if (!ok) bad = 1; }
// Every free page: a pattern and its opposite go to the memory chips past the cache, and are read back.
static void Memory(void) {
    char b[160], *o; u64 mb = 0, pages = 0, wrong = 0, chunks = 0; u32 speed = 0, type = 0; static u64 list[1024];
    for (const u8* e = sm ? SmNext(0, 17) : 0; e; e = SmNext(e, 17)) { if (e[1] < 0x15) continue; u32 v = W16(e + 12); if (v == 0x7fff && e[1] > 0x1f) v = W32(e + 0x1c) & 0x7fffffff; else if (v == 0xffff) v = 0; else if (v & 0x8000) v = (v & 0x7fff) / 1024; mb += v; if (v) { type = e[0x12]; if (e[1] > 0x21) speed = W16(e + 0x20); } }
    if (speed) { o = Put(b, type == 0x23 ? "LPDDR5-" : type == 0x22 ? "DDR5-" : type == 0x1e ? "LPDDR4-" : type == 0x1a ? "DDR4-" : "DDR3-"); Put(Num(o, speed), "MHz"); Line(b); }
    const u64 step = 16384;  // 64 MB
    while (chunks < 1024 && !skip) {
        u64 at = 0; if (ERR(B->allocPages(0, 2, step, &at))) break;
        list[chunks++] = at;
        for (u64 p = at; p < at + step * 4096; p += 4096) { volatile u64* q = (u64*)(p + (p >> 6 & 0xfc0)); q[0] = p ^ 0x5555555555555555ull; q[1] = ~(p ^ 0x5555555555555555ull); __asm__ volatile("clflush %0" : : "m"(*q)); }
        __asm__ volatile("mfence");
        for (u64 p = at; p < at + step * 4096; p += 4096) { volatile u64* q = (u64*)(p + (p >> 6 & 0xfc0)); if (q[0] != (p ^ 0x5555555555555555ull) || q[1] != ~(p ^ 0x5555555555555555ull)) wrong++; }
        pages += step; Put(Num(b, pages / 256), "MB"); Text(0, row, b, kGrey); u32 k; if (!ERR(S->in->read(S->in, &k))) skip = 1;
    }
    for (u64 i = 0; i < chunks; i++) B->freePages(list[i], step);
    Log("memory tested, MB", pages / 256); Log("bad pages", wrong);
    o = Put(Num(b, mb ? mb : pages / 256), "MB "); if (wrong) { o = Num(Put(o, "ERROR : bad pages "), wrong); bad = 1; } else o = Put(o, "OK");
    Put(Num(Put(o, "   ("), pages / 256), "MB free, tested)"); Line(b);
}
typedef struct { u64 timeout; void* data; u32 size; void* meta; u32 metaSize; u8 queue; void *cmd, *done; } NvPacket;
typedef struct NvPass { void* mode; St (*pass)(struct NvPass*, u32 ns, NvPacket*, void* event); } NvPass;
static St Nvme(NvPass* n, u32 op, u32 ns, u32 cdw10, void* data, u32 size) {
    struct { u32 op; u8 flags; u32 ns, cdw2, cdw3, cdw10[6]; } c = {op, 4, ns, 0, 0, {cdw10}}; u32 done[4] = {0}; NvPacket p = {20000000, data, size, 0, 0, 0, &c, done}; memset(data, 0, size); return n->pass(n, ns, &p, 0);
}
static void Drives(void) {
    char b[160], *o; u64 n = 0, d = 0, page = 0; void** h = 0; if (ERR(B->allocPages(0, 2, 16, &page))) return; u8* data = (u8*)page;
    if (!ERR(B->handles(2, &kNvme, 0, &n, &h))) {
        for (u64 i = 0; i < n && i < 4 && !skip; i++) {
            NvPass* v; if (ERR(B->protocol(h[i], &kNvme, (void**)&v))) continue;
            Put(Num(Put(b, "Auto-Detecting NVMe PORT "), i), "..IDE Hard Disk"); Line(b); o = Put(Num(Put(b, "NVMe PORT "), i), ": "); St s = Nvme(v, 6, 0, 1, data, 4096); Log("nvme identify", s); if (ERR(s)) continue;
            char model[41]; memcpy(model, data + 24, 40); model[40] = 0; o = Trim(o, model, 40); o = Put(o, "  "); memcpy(model, data + 64, 8); model[8] = 0; Trim(o, model, 8); Line(b);
            s = Nvme(v, 2, 0xffffffff, 2 | 127 << 16, data, 512); Log("nvme health", s); if (ERR(s)) continue;
            Log("nvme warning bits", data[0]); o = Put(b, "             S.M.A.R.T. Capable and Status "); Result(o, !data[0], "OK", "BAD"); while (*o) o++; o = Put(o, ", Used "); o = Put(Num(o, data[5]), "%, "); Put(Num(o, W16(data + 1) > 273 ? W16(data + 1) - 273 : 0), " C"); Line(b);
        }
        B->free(h);
    }
    n = 0; h = 0;
    if (!skip && !ERR(B->handles(2, &kBlock, 0, &n, &h))) {
        for (u64 i = 0; i < n && d < 6; i++) {
            BlockIo* k; if (ERR(B->protocol(h[i], &kBlock, (void**)&k)) || !k->media || k->media->partition || !k->media->present || k->media->last < 2048 || k->media->block > 4096) continue;
            o = Num(Put(b, "Read test of drive "), d++); o = Put(o, k->media->removable ? ": Removable Drive, " : ": Hard Drive, "); o = Put(Num(o, (k->media->last + 1) * k->media->block / 1000000000), " GB, ");
            // 32 places over the whole disk
            u32 fail = 0; for (u64 t = 0; t < 32; t++) if (ERR(k->read(k, k->media->id, k->media->last / 32 * t, 4096, data))) fail++;
            Log("disk read errors", fail); Result(o, !fail, "OK", "FAILED"); Line(b);
        }
        B->free(h);
    }
    B->freePages(page, 16);
}

typedef struct UsbIo { void* f[8]; St (*iface)(struct UsbIo*, u8*); } UsbIo;
static void Usb(void) {
    static const char* const names[] = {" Keyboard", " Mouse", " Hub", " Storage Device"}; static const char* const many[] = {" Keyboards", " Mice", " Hubs", " Storage Devices"};
    u32 c[4] = {0}; u64 n = 0; void** h = 0; char b[160], *o = Put(b, "USB Device(s): "); int any = 0;
    if (!ERR(B->handles(2, &kUsb, 0, &n, &h))) {
        for (u64 i = 0; i < n; i++) { UsbIo* u; u8 d[16] = {0}; if (ERR(B->protocol(h[i], &kUsb, (void**)&u)) || ERR(u->iface(u, d))) continue; if (d[5] == 3 && d[7] == 1) c[0]++; if (d[5] == 3 && d[7] == 2) c[1]++; if (d[5] == 9) c[2]++; if (d[5] == 8) c[3]++; }
        B->free(h);
    }
    for (int i = 0; i < 4; i++) if (c[i]) { if (any++) o = Put(o, ", "); o = Put(Num(o, c[i]), c[i] == 1 ? names[i] : many[i]); }
    if (!any) Put(o, "None");
    Line(b);
}

static void Check(void) {
    char b[200], *o; u32 name[13] = {0}; const u8* e;
    for (u64 i = 0; i < S->tables; i++) {
        const u8* p = S->table[i].p;
        if (Same(&S->table[i].id, &kSm3)) { sm = *(const u8* const*)(p + 16); smEnd = sm + W32(p + 12); break; }
        if (Same(&S->table[i].id, &kSm2)) { sm = (const u8*)(u64)W32(p + 24); smEnd = sm + W16(p + 22); }
    }
    // the BIOS's own emblem: 16 colours of 6 bits at 0x20, then 258x76 points, two in a byte
    for (u32 y = 0; y < 76 * kx; y++) for (u32 x = 0; x < 258 * kx; x++) {
        u32 i = y / kx * 258 + x / kx, v = logo[0x56 + i / 2]; const u8* c = logo + 0x20 + (i & 1 ? v & 15 : v >> 4) * 3; buf[y * 258 * kx + x] = (Px){(u8)(c[2] * 255 / 63), (u8)(c[1] * 255 / 63), (u8)(c[0] * 255 / 63), 0};
    }
    G->blt(G, buf, 2, 0, 0, 8 * kx, 4 * ky, 258 * kx, 76 * ky, 0);
    u32 last = H / (19 * ky) - 1; row = 5; Line("AMIBIOS(C)2009 American Megatrends, Inc.");
    o = b; e = sm ? SmNext(0, 1) : 0; if (e && e[1] > 5) { o = Trim(o, SmStr(e, e[4]), 20); o = Put(o, " "); o = Trim(o, SmStr(e, e[5]), 30); }
    e = sm ? SmNext(0, 0) : 0; if (e && e[1] > 8) { o = Put(o, " ACPI BIOS Revision "); o = Trim(o, SmStr(e, e[5]), 16); } *o = 0; Line(b);
    for (u32 i = 0; i < 3; i++) Cpuid(0x80000002 + i, name + i * 4);
    Trim(Put(b, "CPU : "), (const char*)name, 48); Line(b);
    e = sm ? SmNext(0, 4) : 0; if (e && e[1] > 0x25) { u32 v = W16(e + 0x16); if (!v) v = W16(e + 0x14); o = Num(Put(b, " Speed : "), v / 1000); *o++ = '.'; *o++ = (char)('0' + v / 100 % 10); *o++ = (char)('0' + v / 10 % 10); o = Put(o, " GHz     Count : "); Num(o, e[0x25] == 255 && e[1] > 0x2f ? W16(e + 0x2e) : e[0x25]); Line(b); }
    row++; Line("Press any key to skip");
    Text(0, last, "64-0100-000001-00101111-122809-Win7Boot", kGrey);
    Memory(); if (skip) return;
    Line("Initializing USB Controllers .. Done."); Usb(); Wait(150); Drives(); if (skip) return;
    row++; if (bad) { Text(0, row++, "Hardware problem found, see above. Press any key to continue....", kWhite); Wait(15000); } else Wait(900);
}

// Is there a Linux next to Windows? Only then GRUB and its menu are needed.
static int Others(void* device) {
    static const C16* const names[] = {u"\\EFI\\ubuntu\\grubx64.efi", u"\\EFI\\debian\\grubx64.efi", u"\\EFI\\fedora\\grubx64.efi", u"\\EFI\\opensuse\\grubx64.efi", u"\\EFI\\arch\\grubx64.efi", u"\\EFI\\linuxmint\\grubx64.efi", u"\\EFI\\manjaro\\grubx64.efi"};
    Fs* fs; File *root, *f; int found = 0; if (ERR(B->protocol(device, &kFs, (void**)&fs)) || ERR(fs->open(fs, &root))) return 0;
    for (int i = 0; i < 7 && !found; i++) if (!ERR(root->open(root, &f, names[i], 1, 0))) { f->close(f); found = 1; }
    root->close(root); return found;
}
// Loads a program of the same EFI partition by its full path.
static St Program(void* image, void* device, const C16* file, u32 size, void** out) {
    Path* dir; St s = B->protocol(device, &kPath, (void**)&dir); if (ERR(s)) return s;
    u64 n = 0; for (Path* p = dir; p->type != 0x7f; p = (Path*)((u8*)p + W16(p->len))) { if (W16(p->len) < 4) return 0x8000000000000002ull; n += W16(p->len); }
    u8* full; s = B->alloc(2, n + 4 + size + 4, (void**)&full); if (ERR(s)) return s;
    memcpy(full, dir, n); Path node = {4, 4, {(4 + size) & 255, (4 + size) >> 8}}, end = {0x7f, 0xff, {4, 0}}; memcpy(full + n, &node, 4); memcpy(full + n + 4, file, size); memcpy(full + n + 4 + size, &end, 4);
    s = B->load(0, image, (Path*)full, 0, 0, out); B->free(full); return s;
}

// Runs twice. From the BIOS boot menu: the check screen, then GRUB. From GRUB, with the word "animation": the animation, then Windows.
// Without GRUB it does everything itself.
St efi_main(void* image, Sys* sys) {
    S = sys; B = sys->boot; Loaded* self; St s = B->protocol(image, &kLoaded, (void**)&self); if (ERR(s)) return s;
    const C16* word = self->options; second = word && self->optSize >= 4 && word[0] == 'a' && word[1] == 'n';
    // find the way to Windows first: without it there is nothing to show
    static const C16 windows[] = u"\\EFI\\Microsoft\\Boot\\bootmgfw.efi", grub[] = u"\\EFI\\Win7Grub\\grubx64.efi";
    void *next = 0, *menu = 0; s = Program(image, self->device, windows, sizeof windows, &next); Log("load Windows Boot Manager", s);
    if (ERR(s)) { SaveLog(self->device); return s; }
    if (!second && Others(self->device)) { s = Program(image, self->device, grub, sizeof grub, &menu); if (ERR(s)) menu = 0; Log("another system found, load GRUB", s); }

    // our line of the boot menu carries the id of its own boot settings ("BCDOBJECT={...}"): with it Windows starts by them and not by the usual ones
    Loaded* child; if (!ERR(B->protocol(next, &kLoaded, (void**)&child))) { child->optSize = second ? 0 : self->optSize; child->options = second ? 0 : self->options; if (!child->optSize) Options(self->device, child); Log("size of the settings id", child->optSize); }
    if (!ERR(B->locate(&kGop, 0, (void**)&G))) {
        W = G->mode->info->w; H = G->mode->info->h; Log("screen", (u64)W << 32 | H); kx = ky = H / 480 ? H / 480 : 1; orbSize = 200 * H / 768; side = orbSize > 200 * kx ? orbSize : 200 * kx;
        if (H >= 480 && !ERR(B->alloc(4, (u64)side * side * 4, (void**)&buf))) {
            const Px black = {0, 0, 0, 0}; u32 k; while (!ERR(S->in->read(S->in, &k))) {} Fill(0, 0, W, H, black);
            if (!second) { Check(); Log("check done, skipped", skip); skip = 0; Fill(0, 0, W, H, black); }
            if (menu) { SaveLog(self->device); s = B->start(menu, 0, 0); Log("GRUB returned", s); Fill(0, 0, W, H, black); }
            Cover(title, 536, 255); Cover(copyright, 727, 127);
            u64 t = Tsc(); B->stall(10000); u64 perMs = (Tsc() - t) / 10 + 1;
            for (u32 i = 0; i < 60 + 68 && !skip; i++) {  // the flag appears (60 frames) and glows one and a half times (68)
                t = Tsc(); Orb(); u64 ms = (Tsc() - t) / perMs; if (ms < 67) Wait(67 - (u32)ms); }
            Log("animation frame", frame);
            Fill(0, 0, W, H, black);  // nothing but black until Windows shows its sign-in screen
            Log("maker's logo hidden, 0 is good", NoLogo());
        }
    }
    SaveLog(self->device); B->watchdog(300, 0, 0, 0);
    s = B->start(next, 0, 0);  // comes back only if Windows did not start
    Log("Windows Boot Manager returned", s); SaveLog(self->device); return s;
}
