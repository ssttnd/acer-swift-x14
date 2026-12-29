// Fingerprint enrollment in the style of Windows 7: a system Aero Wizard, opened by "Manage your fingerprint data" on the Biometric Devices page.
// Windows 7 had no such program of its own (it came with the reader). Uses the Windows Biometric Framework; the password is typed into
// Windows' own prompt, goes straight to the biometric service and is wiped here.
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <prsht.h>
#include <wincred.h>
#include <sddl.h>
#include <algorithm>
#include <cmath>
using std::max; using std::min;
#include <gdiplus.h>
using namespace Gdiplus;

struct Identity { ULONG Type, Size; BYTE Data[68]; };
#define API(r, n, ...) r(WINAPI* n)(__VA_ARGS__)
API(HRESULT, WinBioEnumBiometricUnits, ULONG, ULONG**, SIZE_T*); API(HRESULT, WinBioOpenSession, ULONG, SIZE_T, ULONG, ULONG*, SIZE_T, GUID*, ULONG*);
API(HRESULT, WinBioCloseSession, ULONG); API(HRESULT, WinBioCancel, ULONG); API(HRESULT, WinBioFree, void*); API(HRESULT, WinBioEnrollBegin, ULONG, BYTE, ULONG);
API(HRESULT, WinBioEnrollCapture, ULONG, ULONG*); API(HRESULT, WinBioEnrollCommit, ULONG, Identity*, BYTE*); API(HRESULT, WinBioEnrollDiscard, ULONG);
API(HRESULT, WinBioEnumEnrollments, ULONG, ULONG, Identity*, BYTE**, SIZE_T*); API(HRESULT, WinBioDeleteTemplate, ULONG, ULONG, Identity*, BYTE);
API(HRESULT, WinBioSetCredential, int, BYTE*, SIZE_T, int); API(HRESULT, WinBioGetCredentialState, Identity, int, int*);
template <class T> void Get(HMODULE m, T& f, const char* n) { f = (T)(void*)GetProcAddress(m, n); }
void LoadApi() {
    HMODULE m = LoadLibraryExW(L"winbio.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
#define G(x) Get(m, x, #x);
    G(WinBioEnumBiometricUnits) G(WinBioOpenSession) G(WinBioCloseSession) G(WinBioCancel) G(WinBioFree) G(WinBioEnrollBegin) G(WinBioEnrollCapture)
    G(WinBioEnrollCommit) G(WinBioEnrollDiscard) G(WinBioEnumEnrollments) G(WinBioDeleteTemplate) G(WinBioSetCredential) G(WinBioGetCredentialState)
}

const wchar_t* kNames[] = {L"", L"right thumb", L"right index finger", L"right middle finger", L"right ring finger", L"right little finger", L"left thumb", L"left index finger", L"left middle finger", L"left ring finger", L"left little finger"};
int g_finger = 2; bool g_have[11]; int g_done; bool g_demo; HFONT g_font;
enum { WM_STEP = WM_APP + 1, WM_BAD, WM_END };
float Dpi() { static float d = [] { HDC h = GetDC(nullptr); float r = GetDeviceCaps(h, LOGPIXELSX) / 96.f; ReleaseDC(nullptr, h); return r; }(); return d; }

Identity Me() { Identity i{3}; HANDLE t; BYTE b[256]; DWORD n; OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t); GetTokenInformation(t, TokenUser, b, sizeof b, &n); CloseHandle(t); PSID s = ((TOKEN_USER*)b)->User.Sid; i.Size = GetLengthSid(s); CopySid(68, i.Data, s); return i; }
ULONG Reader() { ULONG* p = nullptr; SIZE_T n = 0; if (FAILED(WinBioEnumBiometricUnits(8, &p, &n)) || !n) return 0; ULONG u = *p; WinBioFree(p); return u; }
HRESULT Open(ULONG* s) { return WinBioOpenSession(8, 1, 0, nullptr, 0, nullptr, s); }
void ReadFingers() {
    ZeroMemory(g_have, sizeof g_have); if (g_demo) { g_have[7] = g_have[3] = true; return; }
    ULONG s; if (FAILED(Open(&s))) return; auto me = Me(); BYTE* p = nullptr; SIZE_T n = 0;
    if (SUCCEEDED(WinBioEnumEnrollments(s, Reader(), &me, &p, &n))) { for (SIZE_T i = 0; i < n; i++) if (p[i] <= 10) g_have[p[i]] = true; WinBioFree(p); } WinBioCloseSession(s);
}
bool PasswordSaved() { int st = 0; return SUCCEEDED(WinBioGetCredentialState(Me(), 1, &st)) && st == 2; }

#include "HandArt.h"
// ---- the pictures: blue panel, two hands, a box above every finger ----
// Units: 317 wide, the hands end 157 below the zero line; the right hand is the mirror image of the left one. They are drawn from numbers measured (HandArt.cs) on the hands of AuthenTec TrueSuite 2.0 (2009).
struct Fin { float bx, by, tx, ty, w; }; const Fin kF[5] = {{113.3f, 124.6f, 143.8f, 112.5f, 11.4f}, {96.3f, 90.0f, 122.2f, 56.1f, 13.6f}, {81.9f, 84.7f, 91.5f, 39.8f, 13.6f}, {65.6f, 84.7f, 63.0f, 44.6f, 11.4f}, {51.4f, 86.8f, 39.7f, 60.1f, 10.2f}}; // thumb..little: base, tip, width
const float kBoxY = 9, kBox = 17; float g_pulse = 1;
struct Dir { float x, y, len; }; Dir Along(const Fin& f) { float x = f.tx - f.bx, y = f.ty - f.by, l = sqrtf(x * x + y * y); return {x / l, y / l, l}; }
Bitmap* Win7Icon(int size) { // the fingerprint on glass, from Windows 7's own Biometric Devices page; keeps the transparency
    static Bitmap* kept[2]; static int sizes[2]; int n = size > 128; if (kept[n] && sizes[n] == size) return kept[n]; wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); lstrcpyW(wcsrchr(p, '\\') + 1, L"biocpl-en.dll"); HICON i = nullptr; PrivateExtractIconsW(p, 0, size, size, &i, nullptr, 1, 0);
    BITMAPINFO b{{sizeof(BITMAPINFOHEADER), size, -size, 1, 32}}; void* bits; HDC dc = CreateCompatibleDC(nullptr); HBITMAP d = CreateDIBSection(dc, &b, 0, &bits, nullptr, 0); auto o = SelectObject(dc, d); if (i) DrawIconEx(dc, 0, 0, i, size, size, 0, nullptr, DI_NORMAL); GdiFlush(); SelectObject(dc, o); DeleteDC(dc); DestroyIcon(i);
    delete kept[n]; sizes[n] = size; return kept[n] = new Bitmap(size, size, size * 4, PixelFormat32bppPARGB, (BYTE*)bits); // the picture lives as long as the program
}
float HScale(HWND h) { RECT r; GetClientRect(h, &r); return r.right / 317.f; }
void Side(Graphics& g, bool right, HWND h) { RECT r; GetClientRect(h, &r); float s = HScale(h); g.ResetTransform(); g.ScaleTransform(s, s); g.TranslateTransform(0, r.bottom / s - 157); if (right) { g.TranslateTransform(317, 0); g.ScaleTransform(-1, 1); } }
int FingerId(bool right, int i) { return (right ? 1 : 6) + i; }
void Round(GraphicsPath& p, float x, float y, float w, float h, float r) { p.AddArc(x, y, r, r, 180, 90); p.AddArc(x + w - r, y, r, r, 270, 90); p.AddArc(x + w - r, y + h - r, r, r, 0, 90); p.AddArc(x, y + h - r, r, r, 90, 90); p.CloseFigure(); }
void Panel(Graphics& g, HWND h) {
    RECT r; GetClientRect(h, &r); g.ResetTransform(); float d = Dpi(), w = (float)r.right, z = (float)r.bottom; GraphicsPath e; Round(e, .5f, .5f, w - 1, z - 1, 7 * d); LinearGradientBrush b(PointF(0, -1), PointF(0, z + 1), Color(88, 111, 139), Color(131, 149, 173)); { Color c[] = {Color(89, 112, 138), Color(95, 121, 146), Color(110, 135, 161), Color(131, 151, 174)}; float at[] = {0, .3f, .62f, 1}; b.SetInterpolationColors(c, at, 4); } g.FillPath(&b, &e);
    auto st = g.Save(); g.SetClip(&e); for (float x : {.04f, .5f, .96f}) { GraphicsPath c; c.AddEllipse(w * (x - .2f), z * .55f, w * .4f, z * .85f); PathGradientBrush l(&c); Color out(0, 200, 214, 232); int one = 1; l.SetCenterColor(Color(105, 200, 214, 232)); l.SetSurroundColors(&out, &one); g.FillPath(&l, &c); } g.Restore(st); Pen o(Color(90, 60, 82, 110), 1); g.DrawPath(&o, &e);
}
const Color kGreen(153, 83, 163, 114), kLight(170, 176, 214, 246);
float Lerp(const short* t, int w, int h, float x, float y) { x = min(w - 1.001f, max(0.f, x)); y = min(h - 1.001f, max(0.f, y)); int i = (int)x, j = (int)y; x -= i; y -= j; x = x * x * (3 - 2 * x) * .5f + x * .5f; y = y * y * (3 - 2 * y) * .5f + y * .5f; auto* p = t + j * w + i; return (p[0] * (1 - x) + p[1] * x) * (1 - y) + (p[w] * (1 - x) + p[w + 1] * x) * y; }
struct HandPicture { int w = 0, h = 0; float k = 0; Bitmap* hand = nullptr; Bitmap* light[5] = {}; } g_art;
void MakeHand(float scale) { // draws the hand and the light of every finger once for this size; everything in pixels of the measured picture, k of them in one of ours
    auto& a = g_art; float k = .212f * scale; if (a.k == k) return; a.k = k; a.w = (int)(700 * k); a.h = (int)(583 * k) + 1; PointF pts[ARRAYSIZE(kHandLine) / 2]; int n = ARRAYSIZE(pts); for (int i = 0; i < n; i++) pts[i] = PointF(kHandLine[2 * i] - 897.f, kHandLine[2 * i + 1] - 640.f);
    GraphicsPath p; p.AddClosedCurve(pts, n, .5f); p.Flatten(nullptr, .3f); n = p.GetPointCount(); auto* l = new PointF[n]; p.GetPathPoints(l, n); static const float at[] = {.5f, 1.5f, 2.5f, 4, 6, 8, 11, 15, 20, 26};
    auto make = [&](Bitmap*& b, auto pixel) { delete b; b = new Bitmap(a.w, a.h, PixelFormat32bppARGB); BitmapData d; Rect all(0, 0, a.w, a.h); b->LockBits(&all, ImageLockModeWrite, PixelFormat32bppARGB, &d); for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) ((DWORD*)((BYTE*)d.Scan0 + y * d.Stride))[x] = pixel((x + .5f) / k, (y + .5f) / k); b->UnlockBits(&d); };
    make(a.hand, [&](float x, float y) -> DWORD {
        float best = 1e9f, bx = 0, by = 0; bool in = false; for (int i = 0; i < n; i++) { auto &q = l[i], &r = l[i + 1 < n ? i + 1 : 0]; float ux = r.X - q.X, uy = r.Y - q.Y, z = ux * ux + uy * uy, t = z ? min(1.f, max(0.f, ((x - q.X) * ux + (y - q.Y) * uy) / z)) : 0, vx = x - q.X - ux * t, vy = y - q.Y - uy * t, e = vx * vx + vy * vy; if (e < best) best = e, bx = vx, by = vy; if ((q.Y > y) != (r.Y > y) && x < q.X + (y - q.Y) * ux / uy) in = !in; }
        float d = sqrtf(best), cover = min(1.f, max(0.f, .5f + (in ? d : -d) * k)); if (in) bx = -bx, by = -by; float turn = atan2f(by, bx) / 3.14159265f * 4 + 8; int q = (int)turn; float f = turn - q, z = 0; while (z < 9 && d > at[(int)z]) z++; float s = z ? z - 1 + min(1.f, (d - at[(int)z - 1]) / (at[(int)z] - at[(int)z - 1])) : 0;
        auto edge = [&](const short* t) { auto one = [&](int i) { auto* v = t + (i % 8) * 10; int j = min(8, (int)s); return v[j] + (v[j + 1] - v[j]) * (s - j); }; return one(q) * (1 - f) + one(q + 1) * f; };
        float tone = Lerp(kHandTone, 68, 49, x / 12, y / 12) / 10; if (in && d < 26) tone += edge(kHandEdgeIn) / 10; float out = cover < 1 && d < 26 ? max(0.f, edge(kHandEdgeOut) / 1000 * (d < 4 ? 1.4f : max(1.f, 1.4f - (d - 4) * .1f))) * min(1.f, (26 - d) / 8) : 0; float al = cover + out * (1 - cover); if (al < .003f) return 0;
        float c[] = {tone - 29.7f, tone * .955f + 1.9f, tone * 1.036f + 28.9f}, e[] = {228, 238, 248}; DWORD v = (DWORD)(al * 255 + .5f); for (int i = 0; i < 3; i++) v = v << 8 | (DWORD)min(255.f, max(0.f, (c[i] * cover + e[i] * out * (1 - cover)) / al + .5f)); return v; });
    delete[] l; for (int i = 0; i < 5; i++) { auto& f = kF[i]; Dir d = Along(f); make(a.light[i], [&](float x, float y) -> DWORD { // in the finger's own directions: along it and across
        float u = 158.5f - x * .212f - f.bx, v = 33.8f + y * .212f - f.by, t = (u * d.x + v * d.y) / d.len, q = (u * -d.y + v * d.x) / f.w; if (t < -.3f || t > 1.3f || fabsf(q) > 1) return 0; return (DWORD)(Lerp(kFingerLight, 15, 17, (q + 1) * 7, (t + .3f) * 10) * .255f) << 24 | 0xFFFFFF; }); }
}
void Hand(Graphics& g, bool right, HWND h, int hot, bool all) {
    float s = HScale(h); MakeHand(s); auto& a = g_art; RECT r; GetClientRect(h, &r); g.ResetTransform(); g.TranslateTransform((float)(int)(158.5f * s), (float)(r.bottom - a.h)); if (!right) g.ScaleTransform(-1, 1); g.DrawImage(a.hand, Rect(0, 0, a.w, a.h));
    auto glow = [&](int i, Color c, float k) { ColorMatrix m = {{{0}, {0}, {0}, {0, 0, 0, c.GetA() / 255.f * k, 0}, {c.GetR() / 255.f, c.GetG() / 255.f, c.GetB() / 255.f, 0, 1}}}; ImageAttributes t; t.SetColorMatrix(&m); g.DrawImage(a.light[i], Rect(0, 0, a.w, a.h), 0, 0, a.w, a.h, UnitPixel, &t); };
    for (int i = 0; i < 5; i++) { int id = FingerId(right, i); if (all && g_have[id]) glow(i, kGreen, 1); else if (id == g_finger) glow(i, !all && g_done >= 1000 ? kGreen : kLight, all ? .9f : g_pulse); else if (id == hot) glow(i, kLight, .4f); } Side(g, right, h);
}

// ---- the print ----
float Filled(int n) { return n <= 0 ? 0.f : n >= 1000 ? 1.f : 1 - powf(0.86f, (float)n); }
Bitmap* Print(int h, float fill, Color rest, Color full) { // the print of the Windows 7 icon without its glass, at any size; the lower part up to "fill" in the second colour
    const int N = 124, M = 74; static float src[N][M]; static bool read; static struct { int h; float* cov; } kept[2]; int w = h * M / N; auto step = [](float a, float b, float v) { v = min(1.f, max(0.f, (v - a) / (b - a))); return v * v * (3 - 2 * v); };
    if (!read) { read = true; Bitmap b(256, 256, PixelFormat24bppRGB); { Graphics q(&b); q.Clear(Color(255, 255, 255)); q.DrawImage(Win7Icon(256), Rect(0, 0, 256, 256)); }
        for (int y = 0; y < N; y++) for (int x = 0; x < M; x++) { Color c; b.GetPixel(58 + x, 64 + y, &c); float ex = (x - 37) / 35.f, ey = (y - 62) / 60.f; src[y][x] = ex * ex + ey * ey > 1 ? 0 : min(1.f, max(0.f, (222 - (c.GetR() + c.GetG() + c.GetB()) / 3.f) / 110)); } }
    auto& k = kept[h > 100]; if (k.h != h) { // every point is a weighted mean of its surroundings, then cut at the middle: smooth ridges at a large size, soft ones at a small size
        delete[] k.cov; k.h = h; k.cov = new float[w * h]; float z = (float)N / h, r = max(1.15f, z * .5f), soft = min(.5f, max(.05f, z * .28f)); int e = (int)(r * 2.5f) + 1; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float u = (x + .5f) * z - .5f, v = (y + .5f) * z - .5f, s = 0, t = 0; for (int j = (int)v - e; j <= (int)v + e; j++) for (int i = (int)u - e; i <= (int)u + e; i++) { float a = expf(-((i - u) * (i - u) + (j - v) * (j - v)) / (2 * r * r)); t += a; if (i >= 0 && j >= 0 && i < M && j < N) s += a * src[j][i]; } k.cov[y * w + x] = step(.45f - soft, .45f + soft, s / t); } }
    auto* b = new Bitmap(w, h, PixelFormat32bppARGB); BitmapData d; Rect all(0, 0, w, h); b->LockBits(&all, ImageLockModeWrite, PixelFormat32bppARGB, &d); float edge = h * (1 - fill), soft = h * .06f;
    for (int y = 0; y < h; y++) { float f = fill >= 1 ? 1 : fill <= 0 ? 0 : min(1.f, max(0.f, (y - edge) / soft + .5f)); auto mix = [&](BYTE p, BYTE q) { return p + (q - p) * f; }; DWORD c = (DWORD)mix(rest.GetR(), full.GetR()) << 16 | (DWORD)mix(rest.GetG(), full.GetG()) << 8 | (DWORD)mix(rest.GetB(), full.GetB()); auto* o = (DWORD*)((BYTE*)d.Scan0 + y * d.Stride); for (int x = 0; x < w; x++) o[x] = (DWORD)(k.cov[y * w + x] * mix(rest.GetA(), full.GetA())) << 24 | c; }
    b->UnlockBits(&d); return b;
}
void DrawPrint(Graphics& g, float cx, float cy, int h, float fill, Color rest, Color full) { auto* b = Print(h, fill, rest, full); int w = b->GetWidth(); g.ResetTransform(); g.DrawImage(b, Rect((int)(cx - w / 2.f), (int)(cy - h / 2.f), w, h)); delete b; }
void Box(Graphics& g, HWND h, bool right, int i, int hot) { // UPEK-like: a box above the finger, a line down to it, the print inside when it is recorded
    int id = FingerId(right, i); auto& f = kF[i]; bool on = id == g_finger, have = g_have[id]; float x = f.tx - kBox / 2;
    Pen l(on ? Color(230, 225, 242, 255) : Color(130, 205, 225, 250), on ? 1.1f : .8f); g.DrawLine(&l, f.tx, kBoxY + kBox, f.tx, f.ty - 2.5f);
    if (on || id == hot) { GraphicsPath a; Round(a, x - 2, kBoxY - 2, kBox + 4, kBox + 4, 6); SolidBrush s(on ? Color(120, 170, 222, 255) : Color(60, 200, 230, 255)); g.FillPath(&s, &a); }
    GraphicsPath p; Round(p, x, kBoxY, kBox, kBox, 4); LinearGradientBrush b(PointF(0, kBoxY - .5f), PointF(0, kBoxY + kBox + .5f), Color(250, 254, 255), on ? Color(160, 210, 248) : id == hot ? Color(200, 228, 250) : Color(196, 208, 226)); g.FillPath(&b, &p); Pen e(on ? Color(28, 92, 156) : Color(70, 90, 124), .8f); g.DrawPath(&e, &p);
    if (have) { Matrix m; g.GetTransform(&m); PointF c[] = {{f.tx, kBoxY + kBox / 2}}; m.TransformPoints(c, 1); auto st = g.Save(); DrawPrint(g, c[0].X, c[0].Y, (int)(kBox * HScale(h) * .8f), 1, Color(), Color(255, 44, 74, 112)); g.Restore(st); }
}
void Words(Graphics& g, HWND h, const wchar_t* t) { // the heading with a thin frame around the hands
    RECT r; GetClientRect(h, &r); g.ResetTransform(); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); float d = Dpi(), w = (float)r.right, y = 19 * d; Font f(L"Segoe UI", 13 * d, FontStyleBold, UnitPixel); RectF m; g.MeasureString(t, -1, &f, PointF(0, 0), &m); StringFormat s; s.SetAlignment(StringAlignmentCenter); SolidBrush k(Color(110, 20, 36, 60)), b(Color(250, 252, 255)); RectF at(0, y - m.Height / 2, w, m.Height * 1.2f), sh(at); sh.Offset(d, d);
    Pen p(Color(75, 225, 235, 250), 1); float a = w / 2 - m.Width / 2 - 8 * d; PointF q[] = {{14 * d, (float)r.bottom}, {14 * d, y}, {a, y}}, z[] = {{w - 14 * d, (float)r.bottom}, {w - 14 * d, y}, {w - a, y}}; g.DrawLines(&p, q, 3); g.DrawLines(&p, z, 3); g.DrawString(t, -1, &f, sh, &s, &k); g.DrawString(t, -1, &f, at, &s, &b);
}
template <class F> void Buffered(HWND h, F draw) { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); Bitmap bmp(r.right, r.bottom, PixelFormat32bppPARGB); Graphics g(&bmp); g.Clear(Color(255, 255, 255)); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHighQuality); draw(g); Graphics o(dc); o.DrawImage(&bmp, Rect(0, 0, r.right, r.bottom)); EndPaint(h, &ps); }

LRESULT CALLBACK HandsProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static int hot; auto tell = [&] { InvalidateRect(h, nullptr, FALSE); SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), BN_CLICKED), (LPARAM)h); };
    auto hit = [&](LPARAM p) { RECT c; GetClientRect(h, &c); float s = HScale(h), x = GET_X_LPARAM(p) / s, y = GET_Y_LPARAM(p) / s - (c.bottom / s - 157); for (int r = 0; r < 2; r++) for (int i = 0; i < 5; i++) { auto& f = kF[i]; Dir d = Along(f); float u = r ? 317 - x : x, a = (u - f.bx) * d.x + (y - f.by) * d.y, b = fabsf((u - f.bx) * d.y - (y - f.by) * d.x);
        if ((fabsf(u - f.tx) < kBox / 2 + 2 && y > kBoxY - 2 && y < kBoxY + kBox + 2) || (a > 2 && a < d.len + 1 && b < f.w / 2 + 1)) return FingerId(r, i); } return 0; };
    switch (m) {
    case WM_GETDLGCODE: return DLGC_WANTARROWS;
    case WM_ERASEBKGND: return 1;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: SetFocus(h); if (int f = hit(l)) { g_finger = f; tell(); } return 0;
    case WM_LBUTTONDBLCLK: if (hit(l) && !g_have[g_finger]) PropSheet_PressButton(GetParent(GetParent(h)), PSBTN_NEXT); return 0;
    case WM_MOUSEMOVE: { int f = hit(l); if (f != hot) { hot = f; InvalidateRect(h, nullptr, FALSE); TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h}; TrackMouseEvent(&t); } SetCursor(LoadCursorW(nullptr, f ? IDC_HAND : IDC_ARROW)); return 0; }
    case WM_MOUSELEAVE: hot = 0; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_KEYDOWN: if (w == VK_LEFT || w == VK_RIGHT) { const int order[] = {10, 9, 8, 7, 6, 1, 2, 3, 4, 5}; int i = 0; while (order[i] != g_finger) i++; g_finger = order[(i + (w == VK_RIGHT ? 1 : 9)) % 10]; tell(); } return 0;
    case WM_PAINT: Buffered(h, [&](Graphics& g) { Panel(g, h); Words(g, h, L"Click a finger to set it up for logging on"); for (int r = 0; r < 2; r++) { Hand(g, r, h, hot, true); for (int i = 0; i < 5; i++) Box(g, h, r, i, hot); }
        if (GetFocus() == h && !(SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) { RECT r; GetClientRect(h, &r); g.ResetTransform(); Pen f(Color(230, 240, 255), 1); f.SetDashStyle(DashStyleDot); g.DrawRectangle(&f, 3, 3, r.right - 7, r.bottom - 7); } }); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
LRESULT CALLBACK PrintProc(HWND h, UINT m, WPARAM w, LPARAM l) { // the chosen hand on its own side, the print that fills up on the other
    if (m == WM_CREATE) SetTimer(h, 1, 50, nullptr);
    if (m == WM_TIMER) { if (IsWindowVisible(h) && g_done < 1000) { g_pulse = .62f + .38f * sinf(GetTickCount() % 1800 / 1800.f * 6.28318f); InvalidateRect(h, nullptr, FALSE); } return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { Buffered(h, [&](Graphics& g) { Panel(g, h); bool right = g_finger < 6; if (g_done >= 1000) g_pulse = 1; Hand(g, right, h, 0, false);
        RECT r; GetClientRect(h, &r); DrawPrint(g, r.right * (right ? .24f : .76f), r.bottom * .5f, (int)(r.bottom * .84f), Filled(g_done), Color(95, 222, 234, 250), Color(250, 134, 236, 140)); }); return 0; }
    return DefWindowProcW(h, m, w, l);
}
LRESULT CALLBACK UserProc(HWND h, UINT m, WPARAM w, LPARAM l) { // the user's picture and name
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { Buffered(h, [&](Graphics& g) { RECT r; GetClientRect(h, &r); static Bitmap* pic = [] { wchar_t p[MAX_PATH] = L""; auto f = (HRESULT(WINAPI*)(LPCWSTR, DWORD, LPWSTR, UINT))(void*)GetProcAddress(LoadLibraryW(L"shell32.dll"), MAKEINTRESOURCEA(261)); if (!f || FAILED(f(nullptr, 0x80000000, p, MAX_PATH))) ExpandEnvironmentStringsW(L"%ProgramData%\\Microsoft\\User Account Pictures\\user.bmp", p, MAX_PATH); return new Bitmap(p); }();
        float z = (float)r.bottom, d = Dpi(); g.SetInterpolationMode(InterpolationModeHighQualityBicubic); { GraphicsPath p; Round(p, .5f, .5f, z - 1, z - 1, 6 * d); LinearGradientBrush b(PointF(0, 0), PointF(0, z), Color(240, 246, 252), Color(176, 194, 216)); g.FillPath(&b, &p); Pen e(Color(110, 130, 156), 1); g.DrawPath(&e, &p); } if (pic->GetLastStatus() == Ok) g.DrawImage(pic, RectF(4 * d, 4 * d, z - 8 * d, z - 8 * d));
        wchar_t n[128]; DWORD c = 128; GetUserNameW(n, &c); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit); Font a(L"Segoe UI", 15 * d, FontStyleRegular, UnitPixel), b(L"Segoe UI", 12 * d, FontStyleRegular, UnitPixel); SolidBrush k(Color(0, 51, 153)), q(Color(90, 90, 90)); g.DrawString(n, -1, &a, PointF(z + 6 * d, z / 2 - 20 * d), &k);
        g.DrawString(g_demo || PasswordSaved() ? L"Logging on with a fingerprint is on" : L"Logging on with a fingerprint is not set up yet", -1, &b, PointF(z + 7 * d, z / 2 + 1 * d), &q); }); return 0; }
    return DefWindowProcW(h, m, w, l);
}

// ---- recording ----
struct Job { HWND page; BYTE finger; }; volatile ULONG g_session; volatile bool g_stop; HANDLE g_thread;
DWORD WINAPI Record(void* v) {
    Job j = *(Job*)v; delete (Job*)v; ULONG s, why; HRESULT hr = Open(&s); if (FAILED(hr)) { PostMessageW(j.page, WM_END, 0, hr); return 0; }
    g_session = s; hr = WinBioEnrollBegin(s, j.finger, Reader());
    while (SUCCEEDED(hr)) {
        hr = WinBioEnrollCapture(s, &why); if (g_stop) { hr = E_ABORT; break; }
        if (hr == S_OK) break; if (hr == 0x00090001) PostMessageW(j.page, WM_STEP, 0, 0); else if (hr == (HRESULT)0x80098008) { PostMessageW(j.page, WM_BAD, why, 0); hr = S_OK; }
    }
    if (hr == S_OK) { Identity id; BYTE isNew; hr = WinBioEnrollCommit(s, &id, &isNew); } if (FAILED(hr)) WinBioEnrollDiscard(s);
    g_session = 0; WinBioCloseSession(s); if (!g_stop) PostMessageW(j.page, WM_END, 0, hr); return 0;
}
void StopRecord() { if (!g_thread) return; g_stop = true; if (g_session) WinBioCancel(g_session); WaitForSingleObject(g_thread, 5000); CloseHandle(g_thread); g_thread = nullptr; }
void StartRecord(HWND page) { StopRecord(); g_stop = false; g_done = 0; if (!g_demo) g_thread = CreateThread(nullptr, 0, Record, new Job{page, (BYTE)g_finger}, 0, nullptr); }

void Text(HWND h, int id, const wchar_t* f, const wchar_t* a = L"", unsigned n = 0) { wchar_t b[400]; wsprintfW(b, f, a, n); SetDlgItemTextW(h, id, b); }
void Go(HWND h, int page) { PostMessageW(GetParent(h), PSM_SETCURSEL, page, 0); }
void Choice(HWND h) {
    wchar_t b[80]; lstrcpyW(b, kNames[g_finger]); b[0] = towupper(b[0]); bool have = g_have[g_finger]; Text(h, 11, have ? L"%s: recorded" : L"%s: not recorded. Click Next to record it.", b);
    ShowWindow(GetDlgItem(h, 12), have ? SW_SHOW : SW_HIDE); PropSheet_SetWizButtons(GetParent(h), have ? 0 : PSWIZB_NEXT);
}
INT_PTR CALLBACK Page1(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == 10) Choice(h);
    if (m == WM_NOTIFY) { auto n = (NMHDR*)l;
        if (n->code == PSN_SETACTIVE) { ReadFingers(); if (g_have[g_finger]) for (int f : {2, 7, 1, 6, 3, 8}) if (!g_have[f]) { g_finger = f; break; } InvalidateRect(GetDlgItem(h, 10), nullptr, FALSE); Choice(h); if (!g_demo && !Reader()) { Text(h, 11, L"No fingerprint reader was found on this computer."); PropSheet_SetWizButtons(GetParent(h), 0); } return TRUE; }
        if (n->idFrom == 12 && (n->code == NM_CLICK || n->code == NM_RETURN)) { int b = 0; wchar_t t[120]; wsprintfW(t, L"Delete the recorded %s?", kNames[g_finger]); TaskDialog(GetParent(h), nullptr, L"Fingerprint Enrollment", t, L"You will no longer be able to log on with this finger.", TDCBF_YES_BUTTON | TDCBF_NO_BUTTON, nullptr, &b);
            if (b == IDYES) { ULONG s; auto me = Me(); HRESULT hr = Open(&s); if (SUCCEEDED(hr)) { hr = WinBioDeleteTemplate(s, Reader(), &me, (BYTE)g_finger); WinBioCloseSession(s); } ReadFingers(); InvalidateRect(GetDlgItem(h, 10), nullptr, FALSE); Choice(h); if (FAILED(hr)) Text(h, 11, L"The fingerprint could not be deleted.%s (0x%08X)", L"", hr); } return TRUE; } }
    return FALSE;
}
void Progress(HWND h) { SendDlgItemMessageW(h, 14, PBM_SETPOS, (int)(Filled(g_done) * 100), 0); InvalidateRect(GetDlgItem(h, 10), nullptr, FALSE); }
INT_PTR CALLBACK Page2(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_NOTIFY: switch (((NMHDR*)l)->code) {
        case PSN_SETACTIVE: Text(h, 11, L"Touch the fingerprint reader with your %s. Lift the finger and touch again, a little differently each time, until the print is complete. If the reader is in the power button, do not press it.", kNames[g_finger]); Text(h, 13, L"Waiting for your finger"); StartRecord(h); if (g_demo) { g_done = 6; Text(h, 13, L"Good. Lift the finger and touch again"); } Progress(h); PropSheet_SetWizButtons(GetParent(h), PSWIZB_BACK); return TRUE;
        case PSN_WIZBACK: case PSN_QUERYCANCEL: StopRecord(); SetWindowLongPtrW(h, DWLP_MSGRESULT, 0); return TRUE; } break;
    case WM_STEP: g_done++; Text(h, 13, L"Good. Lift the finger and touch again"); Progress(h); return TRUE;
    case WM_BAD: { const wchar_t* why[] = {L"", L"Touch a little lower", L"Touch a little higher", L"Touch more to the right", L"Touch more to the left", L"Touch more slowly", L"Touch a little longer", L"That did not read well. Touch again", L"Hold the finger straight", L"Hold the finger longer", L"The images did not match. Touch again"}; Text(h, 13, w >= 1 && w <= 10 ? why[w] : why[7]); return TRUE; }
    case WM_END: if (g_thread) { WaitForSingleObject(g_thread, 2000); CloseHandle(g_thread); g_thread = nullptr; }
        if (l == S_OK) { g_done = 1000; Progress(h); Text(h, 13, L"Your fingerprint is complete"); SetTimer(h, 1, 1100, nullptr); } else if (l == (LPARAM)(HRESULT)0x8009801C) Text(h, 13, L"This finger is already recorded. Click the Back button and choose another"); else Text(h, 13, L"The fingerprint could not be recorded.%s (0x%08X)", L"", (unsigned)l);
        return TRUE;
    case WM_TIMER: KillTimer(h, 1); Go(h, PasswordSaved() ? 3 : 2); return TRUE; }
    return FALSE;
}
INT_PTR CALLBACK Page3(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) { SendDlgItemMessageW(h, 15, BCM_SETNOTE, 0, (LPARAM)L"Your finger will replace typing the password."); SendDlgItemMessageW(h, 16, BCM_SETNOTE, 0, (LPARAM)L"Only programs that support fingerprints will use it."); }
    if (m == WM_NOTIFY && ((NMHDR*)l)->code == PSN_SETACTIVE) { Text(h, 13, L""); PropSheet_SetWizButtons(GetParent(h), 0); return TRUE; }
    if (m == WM_COMMAND && LOWORD(w) == 16) Go(h, 3);
    if (m == WM_COMMAND && LOWORD(w) == 15) {
        CREDUI_INFOW ui{sizeof ui, GetParent(h), L"Type your Windows password to use it with your fingerprint.", L"Fingerprint Enrollment"}; ULONG pkg = 0, size = 0; void* buf = nullptr; BOOL save = FALSE;
        DWORD e = CredUIPromptForWindowsCredentialsW(&ui, 0, &pkg, nullptr, 0, &buf, &size, &save, CREDUIWIN_ENUMERATE_CURRENT_USER); if (e) { if (e != ERROR_CANCELLED) Text(h, 13, L"The password window could not be opened.%s (%u)", L"", e); return TRUE; }
        HRESULT hr = WinBioSetCredential(1, (BYTE*)buf, size, 2); SecureZeroMemory(buf, size); CoTaskMemFree(buf);
        if (SUCCEEDED(hr)) Go(h, 3); else Text(h, 13, L"Windows did not accept the password. Try again.%s (0x%08X)", L"", hr); return TRUE; }
    return FALSE;
}
INT_PTR CALLBACK Page4(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_INITDIALOG) SendDlgItemMessageW(h, 15, BCM_SETNOTE, 0, (LPARAM)L"It is best to have two or more recorded.");
    if (m == WM_NOTIFY && ((NMHDR*)l)->code == PSN_SETACTIVE) { Text(h, 11, g_demo || PasswordSaved() ? L"Your %s is recorded. The next time you log on to Windows, touch the reader instead of typing the password." : L"Your %s is recorded.", kNames[g_finger]); PropSheet_SetWizButtons(GetParent(h), PSWIZB_FINISH); return TRUE; }
    if (m == WM_COMMAND && LOWORD(w) == 15) Go(h, 0);
    return FALSE;
}

// ---- page layouts, in dialog units (there is no resource compiler in Windhawk's toolset) ----
struct Tpl { WORD b[2048]; int n = 0, count = 0;
    void W(WORD v) { b[n++] = v; } void D(DWORD v) { W(LOWORD(v)); W(HIWORD(v)); } void S(const wchar_t* s) { do W(*s); while (*s++); }
    Tpl() { W(1); W(0xFFFF); D(0); D(0); D(DS_SETFONT | DS_FIXEDSYS | WS_CHILD | WS_CAPTION | WS_DISABLED); W(0); W(0); W(0); W(317); W(193); W(0); W(0); S(L"Fingerprint Enrollment"); W(9); W(FW_NORMAL); W(DEFAULT_CHARSET << 8); S(L"Segoe UI"); }
    Tpl& Add(const wchar_t* cls, const wchar_t* text, int id, DWORD style, int x, int y, int w, int h) { if (n & 1) W(0); D(0); D(0); D(style | WS_CHILD | WS_VISIBLE); W(x); W(y); W(w); W(h); D(id); S(cls); S(text); W(0); b[8] = ++count; return *this; }
};
const DLGTEMPLATE* Layout(int i) {
    static Tpl t[4]; const DWORD link = BS_COMMANDLINK | WS_TABSTOP;
    if (i == 0) t[0].Add(L"W7User", L"", 17, 0, 0, 0, 317, 26).Add(L"W7Hands", L"Fingers", 10, WS_TABSTOP, 0, 31, 317, 144)
        .Add(L"Static", L"", 11, 0, 0, 181, 210, 11).Add(L"SysLink", L"<a>Delete this fingerprint</a>", 12, WS_TABSTOP, 232, 181, 85, 11);
    if (i == 1) t[1].Add(L"Static", L"", 11, 0, 0, 0, 317, 30).Add(L"W7Print", L"", 10, 0, 0, 34, 317, 126).Add(L"Static", L"", 13, SS_CENTER, 0, 166, 317, 11).Add(PROGRESS_CLASSW, L"", 14, 0, 58, 181, 200, 9);
    if (i == 2) t[2].Add(L"Static", L"To log you on, Windows needs to keep your password together with your fingerprint. You type the password in a Windows security window, and it is protected by Windows.", -1, 0, 0, 0, 317, 28)
        .Add(L"Button", L"Save my &password", 15, link, 0, 38, 317, 36).Add(L"Button", L"&Do not use the fingerprint to log on", 16, link, 0, 78, 317, 36).Add(L"Static", L"", 13, 0, 0, 126, 317, 28);
    if (i == 3) t[3].Add(L"Static", L"", 11, 0, 0, 0, 317, 30).Add(L"Button", L"&Record another finger", 15, link, 0, 40, 317, 36).Add(L"Static", L"To close this wizard, click Finish.", -1, 0, 0, 178, 317, 10);
    return (DLGTEMPLATE*)t[i].b;
}

int WINAPI wWinMain
(HINSTANCE hi, HINSTANCE, PWSTR args, int) {
    if (HWND o = FindWindowW(nullptr, L"Fingerprint Enrollment")) { SetForegroundWindow(o); return 0; }
    LoadApi(); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); GdiplusStartupInput gi; ULONG_PTR gt; GdiplusStartup(&gt, &gi, nullptr); INITCOMMONCONTROLSEX ic{sizeof ic, ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS | ICC_LINK_CLASS}; InitCommonControlsEx(&ic);
    WNDCLASSW c{}; c.style = CS_DBLCLKS; c.hInstance = hi; c.lpfnWndProc = HandsProc; c.lpszClassName = L"W7Hands"; RegisterClassW(&c); c.lpfnWndProc = PrintProc; c.lpszClassName = L"W7Print"; RegisterClassW(&c); c.lpfnWndProc = UserProc; c.lpszClassName = L"W7User"; RegisterClassW(&c);
    int start = 0; if (auto p = wcsstr(args, L"/demo")) { g_demo = true; start = _wtoi(p + 5); } // shows a page without the reader, for checking the looks
    struct { DLGPROC f; const wchar_t* t; } pg[] = {{Page1, L"Which finger do you want to use?"}, {Page2, L"Record your fingerprint"}, {Page3, L"Do you want to log on to Windows with your fingerprint?"}, {Page4, L"Your fingerprint is ready to use"}}; HPROPSHEETPAGE hp[4];
    for (int i = 0; i < 4; i++) { PROPSHEETPAGEW p{sizeof p}; p.dwFlags = PSP_USEHEADERTITLE | PSP_USETITLE | PSP_DLGINDIRECT; p.pszTitle = L"Fingerprint Enrollment"; p.hInstance = hi; p.pResource = Layout(i); p.pfnDlgProc = pg[i].f; p.pszHeaderTitle = pg[i].t; hp[i] = CreatePropertySheetPageW(&p); }
    HICON ico = nullptr; wchar_t me[MAX_PATH]; GetModuleFileNameW(nullptr, me, MAX_PATH); lstrcpyW(wcsrchr(me, '\\') + 1, L"biocpl-en.dll"); int sz = GetSystemMetrics(SM_CXSMICON); PrivateExtractIconsW(me, 0, sz, sz, &ico, nullptr, 1, 0);
    PROPSHEETHEADERW s{sizeof s}; s.dwFlags = 0x00004000 /* PSH_AEROWIZARD */ | PSH_WIZARD | (ico ? PSH_USEHICON : 0); s.hInstance = hi; s.hIcon = ico; s.pszCaption = L"Fingerprint Enrollment"; s.nPages = 4; s.nStartPage = start; s.phpage = hp; PropertySheetW(&s); StopRecord(); return 0;
}
