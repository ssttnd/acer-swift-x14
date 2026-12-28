// Runs the code of Win7Boot.c as an ordinary Windows program on a pretend firmware and saves pictures: test.exe <folder> [bad | grub | animation]
// The SMBIOS data and the processor are those of this computer; the drives, the USB devices and the amount of free memory are made up.
#include "Win7Boot.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
__declspec(dllimport) void* __stdcall VirtualAlloc(void*, u64, u32, u32); __declspec(dllimport) int __stdcall VirtualFree(void*, u64, u32); __declspec(dllimport) void __stdcall Sleep(u32); __declspec(dllimport) u32 __stdcall GetSystemFirmwareTable(u32, u32, void*, u32);
static Px* fb; static const char* dir; static int withGrub, isBad, chunksLeft = 16, started, reads, frees; static u64 ms; static Notify tick;
static void Save(const char* n) { char p[400]; sprintf(p, "%s\\%s.bmp", dir, n); FILE* f = fopen(p, "wb"); u8 h[54] = {'B', 'M'}; *(u32*)(h + 2) = 54 + W * H * 4; h[10] = 54; h[14] = 40; *(u32*)(h + 18) = W; *(int*)(h + 22) = -(int)H; h[26] = 1; h[28] = 32; fwrite(h, 1, 54, f); fwrite(fb, 4, W * H, f); fclose(f); }
static St Blt(Gop* g, Px* b, u32 op, u64 sx, u64 sy, u64 dx, u64 dy, u64 w, u64 h, u64 delta) { (void)g; (void)sx; (void)sy; (void)delta; if (dx + w > W || dy + h > H) { printf("OUTSIDE THE SCREEN %llu %llu %llu %llu\n", dx, dy, w, h); exit(2); } if (op == 2 && w * h > (u64)side * side) { puts("BUFFER TOO SMALL"); exit(2); } if (op == 1) { for (u64 y = 0; y < h; y++) memcpy(b + y * w, fb + (sy + y) * W + sx, w * 4); return 0; } for (u64 y = 0; y < h; y++) for (u64 x = 0; x < w; x++) fb[(dy + y) * W + dx + x] = op ? b[y * w + x] : *b; return 0; }
static St NoKey(Input* i, u32* k) { (void)i; (void)k; return 1ull << 63 | 6; }
static St Stall(u64 us) { static u64 next; ms += us / 1000; Sleep((u32)(us / 1000)); if (ms >= next) { char n[40]; sprintf(n, "f%06llu", ms); Save(n); next += 400; } return 0; }
static St Alloc(u32 t, u64 n, void** p) { (void)t; *p = malloc(n); return 0; } static St Free(void* p) { free(p); return 0; }
static St Pages(u32 how, u32 t, u64 n, u64* at) { (void)how; (void)t; if (n > 1000 && !chunksLeft--) return 1ull << 63 | 9; *at = (u64)VirtualAlloc(0, n * 4096, 0x3000, 4); return *at ? 0 : 1ull << 63 | 9; }
static St FreeP(u64 at, u64 n) { (void)n; frees++; return VirtualFree((void*)at, 0, 0x8000) ? 0 : 1ull << 63; }
static St Read(BlockIo* k, u32 id, u64 at, u64 size, void* d) { (void)id; (void)d; if (at * k->media->block + size > (k->media->last + 1) * k->media->block) { puts("READ PAST THE END"); exit(2); } reads++; return isBad ? 1ull << 63 | 7 : 0; }
static Media med = {1, 0, 1, 0, 0, 0, 512, 0, 2000409263}; static BlockIo blk = {0, &med, 0, Read};
static St Pass(NvPass* n, u32 ns, NvPacket* p, void* e) { (void)n; (void)ns; (void)e; u8* d = p->data; if (p->size == 4096) { memcpy(d + 24, "SAMSUNG MZVL21T0HCLR-00B07              ", 40); memcpy(d + 64, "GXA7401Q", 8); } else { d[0] = isBad ? 4 : 0; d[1] = 0x3e; d[2] = 1; d[5] = 3; } return 0; }
static NvPass nv = {0, Pass}; static u8 kinds[4][2] = {{3, 1}, {3, 2}, {9, 0}, {9, 0}}; static UsbIo ub[4];
static St Iface(UsbIo* u, u8* d) { d[5] = kinds[u - ub][0]; d[7] = kinds[u - ub][1]; return 0; }
static Gop gop; static GopMode gm; static GopInfo gi; static Loaded me; static Path endp = {0x7f, 0xff, {4, 0}};
static File dirF; static St OpenF(File* d, File** f, const C16* n, u64 m, u64 a) { (void)d; (void)a; if (m != 1 || !withGrub || n[5] != 'u') return 1ull << 63 | 14; *f = &dirF; return 0; } static St CloseF(File* f) { (void)f; return 0; } static St Root(Fs* f, File** r) { (void)f; dirF.open = OpenF; dirF.close = CloseF; *r = &dirF; return 0; } static Fs fsys = {0, Root};
static St Prot(void* h, const Guid* g, void** p) { if (Same(g, &kFs)) { *p = &fsys; return 0; } if (Same(g, &kLoaded)) *p = &me; else if (Same(g, &kPath)) *p = &endp; else if (Same(g, &kBlock) || Same(g, &kNvme) || Same(g, &kUsb)) *p = h; else return 1ull << 63 | 14; return 0; }
static St Handles(u32 t, const Guid* g, void* k, u64* n, void*** h) { (void)t; (void)k; *h = malloc(64); if (Same(g, &kBlock)) { *n = 1; (*h)[0] = &blk; } else if (Same(g, &kNvme)) { *n = 1; (*h)[0] = &nv; } else if (Same(g, &kUsb)) { *n = 4; for (int i = 0; i < 4; i++) { ub[i].iface = Iface; (*h)[i] = &ub[i]; } } else return 1ull << 63 | 14; return 0; }
static St Locate(const Guid* g, void* r, void** p) { (void)g; (void)r; *p = &gop; return 0; }
static St Load(u8 b, void* i, Path* p, void* s, u64 n, void** h) { if (((C16*)((u8*)p + 4))[10] == '7' || ((C16*)((u8*)p + 4))[8] == '7') { if (!withGrub) return 1ull << 63 | 14; puts("loads GRUB"); *h = (void*)1; return 0; } (void)b; (void)i; (void)s; (void)n; printf("loads %ls, path node %d bytes, then type %x\n", (wchar_t*)((u8*)p + 4), W16(p->len), ((u8*)p)[W16(p->len)]); *h = p; return 0; }
static St Event(u32 t, u64 l, Notify f, void* c, void** e) { (void)t; (void)l; (void)c; tick = f; *e = &tick; return 0; } static St Timer(void* e, u32 t, u64 v) { (void)e; (void)t; (void)v; return 0; }
static St Start(void* h, u64* n, C16** x) { if (h == (void*)1) { Save("grub"); puts("starts GRUB"); return 1ull << 63 | 21; } (void)h; (void)n; (void)x; started = 1; Save("handover"); return 0; } static St Close(void* e) { (void)e; return 0; } static St Dog(u64 a, u64 b, u64 c, C16* d) { (void)a; (void)b; (void)c; (void)d; return 0; }
int main(int c, char** v) {
    dir = v[1]; isBad = c > 2 && v[2][0] == 'b'; withGrub = c > 2 && v[2][0] == 'g'; if (c > 2 && v[2][0] == 'a') { me.options = u"animation"; me.optSize = 20; } gi.w = 2880; gi.h = 1800; gm.info = &gi; gop.mode = &gm; gop.blt = Blt; fb = calloc(2880 * 1800, 4);
    u32 n = GetSystemFirmwareTable(0x52534d42, 0, 0, 0); u8* t = malloc(n); GetSystemFirmwareTable(0x52534d42, 0, t, n); static u8 entry[24]; *(u32*)(entry + 12) = n - 8; *(u8**)(entry + 16) = t + 8;
    static Boot b; b.allocPages = Pages; b.freePages = FreeP; b.alloc = Alloc; b.free = Free; b.createEvent = Event; b.setTimer = Timer; b.closeEvent = Close; b.protocol = Prot; b.load = Load; b.start = Start; b.stall = Stall; b.watchdog = Dog; b.handles = Handles; b.locate = Locate;
    static Input in = {0, NoKey, 0}; static struct { Guid id; void* p; } tab[2]; tab[0].id = kSm3; tab[0].p = entry;
    static u8 rsdp[36], xsdt[52] = "XSDT", bgrt[56] = "BGRT"; xsdt[4] = 44; bgrt[4] = 56; *(u8**)(xsdt + 36) = bgrt; *(u8**)(rsdp + 24) = xsdt; tab[1].id = kAcpi; tab[1].p = rsdp; Sys s = {{0}, 0, 0, 0, &in, 0, 0, 0, 0, 0, &b, 2, (void*)tab}; St r = efi_main(0, &s);
    u8 sum = 0; for (int i = 0; i < 56; i++) sum += bgrt[i]; u8* m = *(u8**)(bgrt + 40); char p[400]; sprintf(p, "%s\\logo.bmp", dir); FILE* f = fopen(p, "wb"); fwrite(m, 1, *(u32*)(m + 2), f); fclose(f); printf("logo at %u,%u checksum %u\n", *(u32*)(bgrt + 48), *(u32*)(bgrt + 52), sum);
    printf("result %llx, started %d, block reads %d, chunks freed %d, screens lasted %llu ms\n%.*s", r, started, reads, frees, ms, (int)logLen, logText); return !started;
}
