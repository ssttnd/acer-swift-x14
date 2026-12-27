// Win+Shift+S -> snip of the frozen screen, in the look of the Windows 7 Snipping Tool.
// The Windows 10 screen-clip overlay can't start on this system (UWP activation fails with 0x87b20c15).
// The screen is copied the moment the hotkey arrives, before anything takes the focus, so open menus
// (Start, context menus) are in the picture. The selected area goes to the clipboard.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

static class SnipHotkey
{
    const int WH_KEYBOARD_LL = 13, WM_KEYDOWN = 0x100, WM_SYSKEYDOWN = 0x104, WM_HOTKEY = 0x312;
    const int VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12, VK_LWIN = 0x5B, VK_RWIN = 0x5C, VK_S = 0x53;
    const int VK_MASK = 0xE8; // unassigned: pressing it stops the Win key-up from opening Start

    delegate IntPtr HookProc(int code, IntPtr wParam, IntPtr lParam);
    [StructLayout(LayoutKind.Sequential)] struct INPUT { public uint type; public KEYBDINPUT ki; public long pad; }
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr extra; }

    [DllImport("user32.dll", SetLastError = true)] static extern bool RegisterHotKey(IntPtr h, int id, uint mods, uint vk);
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SetWindowsHookEx(int id, HookProc fn, IntPtr mod, uint thread);
    [DllImport("user32.dll")] static extern bool UnhookWindowsHookEx(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr CallNextHookEx(IntPtr h, int code, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern short GetAsyncKeyState(int vk);
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] inputs, int size);
    [DllImport("user32.dll")] static extern bool PostThreadMessage(uint thread, int msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("kernel32.dll")] static extern IntPtr GetModuleHandle(string name);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();

    static IntPtr hook;
    static HookProc proc = Hook; // keep the delegate alive
    static bool swallowUp, busy;
    static uint mainThread;

    static bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    static void Key(int vk, bool up)
    {
        var i = new INPUT { type = 1, ki = new KEYBDINPUT { wVk = (ushort)vk, dwFlags = up ? 2u : 0u } };
        SendInput(1, new[] { i }, Marshal.SizeOf(typeof(INPUT)));
    }

    static IntPtr Hook(int code, IntPtr wParam, IntPtr lParam)
    {
        if (code >= 0 && Marshal.ReadInt32(lParam) == VK_S)
        {
            int msg = (int)wParam; bool isDown = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
            if (isDown && (Down(VK_LWIN) || Down(VK_RWIN)) && Down(VK_SHIFT) && !Down(VK_CONTROL) && !Down(VK_MENU))
            {
                if (!swallowUp) PostThreadMessage(mainThread, WM_HOTKEY, IntPtr.Zero, IntPtr.Zero);
                swallowUp = true;
                return (IntPtr)1;
            }
            if (!isDown && swallowUp) { swallowUp = false; return (IntPtr)1; }
        }
        return CallNextHookEx(IntPtr.Zero, code, wParam, lParam);
    }

    class HotkeyFilter : IMessageFilter
    {
        public bool PreFilterMessage(ref Message m)
        {
            if (m.Msg != WM_HOTKEY) return false;
            if (busy) return true;
            busy = true;
            try { Snip(); } catch (Exception e) { try { System.IO.File.AppendAllText(System.IO.Path.Combine(System.IO.Path.GetTempPath(), "SnipHotkey.log"), DateTime.Now + " " + e + "\r\n"); } catch { } } finally { busy = false; }
            return true;
        }
    }

    static void Snip()
    {
        Rectangle all = SystemInformation.VirtualScreen;
        using (var shot = new Bitmap(all.Width, all.Height, PixelFormat.Format32bppRgb))
        {
            using (var g = Graphics.FromImage(shot)) g.CopyFromScreen(all.Location, Point.Empty, all.Size);
            Key(VK_MASK, false); Key(VK_MASK, true);
            Rectangle r;
            using (var f = new Overlay(shot, all)) { if (f.ShowDialog() != DialogResult.OK) return; r = f.Area; }
            using (var part = shot.Clone(r, PixelFormat.Format24bppRgb))
                Clipboard.SetDataObject(new DataObject(DataFormats.Bitmap, part), true, 10, 100);
        }
    }

    // The frozen screen under a white veil; the selected area is clear with a red border.
    class Overlay : Form
    {
        readonly Bitmap shot, veiled;
        readonly Rectangle bounds;
        Point from;
        bool drag;
        public Rectangle Area;

        public Overlay(Bitmap s, Rectangle b)
        {
            shot = s; bounds = b;
            veiled = new Bitmap(s.Width, s.Height, PixelFormat.Format32bppPArgb);
            using (var g = Graphics.FromImage(veiled)) { g.DrawImageUnscaled(s, 0, 0); using (var w = new SolidBrush(Color.FromArgb(110, Color.White))) g.FillRectangle(w, 0, 0, s.Width, s.Height); }
            AutoScaleMode = AutoScaleMode.None; FormBorderStyle = FormBorderStyle.None; StartPosition = FormStartPosition.Manual; Bounds = b;
            TopMost = true; ShowInTaskbar = false; KeyPreview = true; Cursor = Cursors.Cross; Text = "Snipping Tool";
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.Opaque, true);
        }

        protected override void Dispose(bool d) { if (d) veiled.Dispose(); base.Dispose(d); }
        protected override void OnShown(EventArgs e) { base.OnShown(e); Bounds = bounds; SetForegroundWindow(Handle); Activate(); }
        protected override void OnKeyDown(KeyEventArgs e) { if (e.KeyCode == Keys.Escape) DialogResult = DialogResult.Cancel; base.OnKeyDown(e); }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            if (e.Button != MouseButtons.Left) { DialogResult = DialogResult.Cancel; return; }
            from = e.Location; drag = true; Area = Rectangle.Empty;
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            if (!drag) return;
            Rectangle old = Area;
            Area = Rectangle.Intersect(Rectangle.FromLTRB(Math.Min(from.X, e.X), Math.Min(from.Y, e.Y), Math.Max(from.X, e.X), Math.Max(from.Y, e.Y)), new Rectangle(Point.Empty, shot.Size));
            old.Inflate(5, 5); Rectangle now = Area; now.Inflate(5, 5);
            Invalidate(old); Invalidate(now);
        }

        protected override void OnMouseUp(MouseEventArgs e)
        {
            if (!drag || e.Button != MouseButtons.Left) return;
            drag = false;
            if (Area.Width > 3 && Area.Height > 3) DialogResult = DialogResult.OK;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            e.Graphics.CompositingMode = CompositingMode.SourceCopy; e.Graphics.InterpolationMode = InterpolationMode.NearestNeighbor;
            e.Graphics.DrawImage(veiled, e.ClipRectangle, e.ClipRectangle, GraphicsUnit.Pixel);
            if (Area.Width < 1 || Area.Height < 1) return;
            e.Graphics.DrawImage(shot, Area, Area, GraphicsUnit.Pixel);
            using (var p = new Pen(Color.Red, 3)) e.Graphics.DrawRectangle(p, Area.X - 2, Area.Y - 2, Area.Width + 3, Area.Height + 3);
        }
    }

    [STAThread]
    static void Main()
    {
        bool first;
        using (new Mutex(true, @"Local\Win7Tools.SnipHotkey", out first))
        {
            if (!first) return;
            SetProcessDPIAware();
            mainThread = GetCurrentThreadId();
            Application.AddMessageFilter(new HotkeyFilter());
            // The Windows 7 explorer leaves Win+Shift+S unregistered, so a normal hotkey works and can't be dropped.
            if (!RegisterHotKey(IntPtr.Zero, 1, 0x400C /* Win+Shift, no repeat */, VK_S))
            {
                // Taken (Windows 10 explorer): use a keyboard hook. Windows silently drops a slow one, so renew it every 30 s.
                hook = SetWindowsHookEx(WH_KEYBOARD_LL, proc, GetModuleHandle(null), 0);
                if (hook == IntPtr.Zero) return;
                var t = new System.Windows.Forms.Timer { Interval = 30000 };
                t.Tick += delegate
                {
                    IntPtr fresh = SetWindowsHookEx(WH_KEYBOARD_LL, proc, GetModuleHandle(null), 0);
                    if (fresh != IntPtr.Zero) { UnhookWindowsHookEx(hook); hook = fresh; }
                };
                t.Start();
            }
            Application.Run();
        }
    }
}
