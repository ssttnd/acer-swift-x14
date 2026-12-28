using System;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;

// A WPF window has no background of its own: while it is being maximized Windows shows black and a second copy of
// the old picture until the first new frame. This gives it a white background and wipes that copy.
static class CleanResize
{
    [StructLayout(LayoutKind.Sequential)] struct R { public int l, t, r, b; }
    [StructLayout(LayoutKind.Sequential)] struct P { public int x, y; }
    [DllImport("user32.dll", EntryPoint = "SetClassLongPtrW")] static extern IntPtr SetClassLongPtr(IntPtr h, int i, IntPtr v);
    [DllImport("user32.dll")] static extern IntPtr GetSysColorBrush(int i);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref P p);
    [DllImport("user32.dll")] static extern IntPtr GetDCEx(IntPtr h, IntPtr rgn, uint f);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr CreateRectRgn(int l, int t, int r, int b);
    [DllImport("gdi32.dll")] static extern int CombineRgn(IntPtr d, IntPtr a, IntPtr b, int m);
    [DllImport("gdi32.dll")] static extern bool FillRgn(IntPtr dc, IntPtr rgn, IntPtr brush);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("gdi32.dll")] static extern bool GdiFlush();

    static void Wipe(IntPtr h, IntPtr brush, R old, R oldClient, R now)
    {
        R c; GetClientRect(h, out c); var o = new P(); ClientToScreen(h, ref o); int x = old.l - now.l, y = old.t - now.t, cx = o.x - now.l, cy = o.y - now.t;
        IntPtr rest = CreateRectRgn(x, y, x + old.r - old.l, y + old.b - old.t), keep = CreateRectRgn(cx, cy, cx + oldClient.r, cy + oldClient.b), area = CreateRectRgn(cx, cy, cx + c.r, cy + c.b), dc = GetDCEx(h, IntPtr.Zero, 3);
        CombineRgn(rest, rest, keep, 4); CombineRgn(rest, rest, area, 1); FillRgn(dc, rest, brush); GdiFlush();
        ReleaseDC(h, dc); DeleteObject(rest); DeleteObject(keep); DeleteObject(area);
    }
    public static void Attach(Window w)
    {
        var h = new WindowInteropHelper(w).Handle; IntPtr white = GetSysColorBrush(5); bool wait = false; R old = new R(), oldClient = new R();
        SetClassLongPtr(h, -10, white);
        GetWindowRect(h, out old); Wipe(h, white, new R(), new R(), old); // nothing to wipe yet, only makes the first real call fast
        HwndSource.FromHwnd(h).AddHook((IntPtr hwnd, int m, IntPtr wp, IntPtr lp, ref bool handled) =>
        {
            if (m == 0x46) { if (!wait) { GetWindowRect(hwnd, out old); GetClientRect(hwnd, out oldClient); wait = true; } }   // WM_WINDOWPOSCHANGING
            else if (wait && (m == 0x85 || m == 0x14 || m == 0x47))                                      // NCPAINT, ERASEBKGND, WINDOWPOSCHANGED
            {
                R now; GetWindowRect(hwnd, out now);
                bool big = now.r - now.l - old.r + old.l >= 200 || now.b - now.t - old.b + old.t >= 200;
                if (big && (now.l != old.l || now.t != old.t)) Wipe(hwnd, white, old, oldClient, now);
                if (m == 0x47) wait = false;
            }
            return IntPtr.Zero;
        });
    }
}
