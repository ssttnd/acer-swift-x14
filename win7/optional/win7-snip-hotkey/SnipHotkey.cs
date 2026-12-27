// Win+Shift+S -> new snip in the Windows 7 Snipping Tool.
// The Windows 10 screen-clip overlay can't start on this system (UWP activation fails with 0x87b20c15),
// so this takes the hotkey itself and opens the classic tool instead.
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

static class SnipHotkey
{
    const int WH_KEYBOARD_LL = 13, WM_KEYDOWN = 0x100, WM_KEYUP = 0x101, WM_SYSKEYDOWN = 0x104, WM_SYSKEYUP = 0x105;
    const int VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12, VK_LWIN = 0x5B, VK_RWIN = 0x5C, VK_S = 0x53;
    const int VK_N = 0x4E, VK_MASK = 0xE8; // 0xE8 is unassigned: pressing it stops the Win key-up from opening Start
    // The Win7 copy that Win7ify's Apps module installs, else the one in System32.
    static readonly string Tool = FindTool();
    static string FindTool()
    {
        string w7 = Environment.ExpandEnvironmentVariables(@"%ProgramFiles%\Win7ify\Apps\SnippingTool\SnippingTool.exe");
        return System.IO.File.Exists(w7) ? w7 : Environment.ExpandEnvironmentVariables(@"%windir%\System32\SnippingTool.exe");
    }

    delegate IntPtr HookProc(int code, IntPtr wParam, IntPtr lParam);
    [StructLayout(LayoutKind.Sequential)] struct KBDLLHOOKSTRUCT { public uint vkCode, scanCode, flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Sequential)] struct INPUT { public uint type; public KEYBDINPUT ki; public long pad; }
    [StructLayout(LayoutKind.Sequential)] struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr extra; }

    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SetWindowsHookEx(int id, HookProc fn, IntPtr mod, uint thread);
    [DllImport("user32.dll")] static extern IntPtr CallNextHookEx(IntPtr h, int code, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern short GetAsyncKeyState(int vk);
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] inputs, int size);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
    [DllImport("kernel32.dll")] static extern IntPtr GetModuleHandle(string name);

    [DllImport("user32.dll")] static extern bool UnhookWindowsHookEx(IntPtr h);
    static IntPtr hook;
    static HookProc proc = Hook; // keep the delegate alive
    static bool swallowUp;
    static int busy;

    static bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    static IntPtr Hook(int code, IntPtr wParam, IntPtr lParam)
    {
        if (code >= 0)
        {
            var k = (KBDLLHOOKSTRUCT)Marshal.PtrToStructure(lParam, typeof(KBDLLHOOKSTRUCT));
            int msg = (int)wParam;
            if (k.vkCode == VK_S)
            {
                bool isDown = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
                if (isDown && (Down(VK_LWIN) || Down(VK_RWIN)) && Down(VK_SHIFT) && !Down(VK_CONTROL) && !Down(VK_MENU))
                {
                    swallowUp = true;
                    Key(VK_MASK, false); Key(VK_MASK, true);
                    if (Interlocked.Exchange(ref busy, 1) == 0) new Thread(Snip) { IsBackground = true }.Start();
                    return (IntPtr)1;
                }
                if (!isDown && swallowUp) { swallowUp = false; return (IntPtr)1; }
            }
        }
        return CallNextHookEx(IntPtr.Zero, code, wParam, lParam);
    }

    static void Key(int vk, bool up)
    {
        var i = new INPUT { type = 1, ki = new KEYBDINPUT { wVk = (ushort)vk, dwFlags = up ? 2u : 0u } };
        SendInput(1, new[] { i }, Marshal.SizeOf(typeof(INPUT)));
    }

    static void Snip()
    {
        try
        {
            // Let go of Win/Shift first, or they mix into the keys sent below.
            for (int t = 0; t < 100 && (Down(VK_LWIN) || Down(VK_RWIN) || Down(VK_SHIFT)); t++) Thread.Sleep(20);
            Process running = null;
            foreach (var p in Process.GetProcessesByName("SnippingTool"))
                if (p.MainWindowHandle != IntPtr.Zero) { running = p; break; }
            if (running == null) { Process.Start(Tool); return; } // a fresh start begins a snip on its own
            IntPtr h = running.MainWindowHandle;
            if (IsIconic(h)) ShowWindow(h, 9);
            SetForegroundWindow(h);
            Thread.Sleep(150);
            Key(VK_CONTROL, false); Key(VK_N, false); Key(VK_N, true); Key(VK_CONTROL, true); // File > New Snip
        }
        catch { }
        finally { Interlocked.Exchange(ref busy, 0); }
    }

    [DllImport("user32.dll", SetLastError = true)] static extern bool RegisterHotKey(IntPtr h, int id, uint mods, uint vk);

    class HotkeyFilter : IMessageFilter
    {
        public bool PreFilterMessage(ref Message m)
        {
            if (m.Msg != 0x312) return false; // WM_HOTKEY
            Key(VK_MASK, false); Key(VK_MASK, true);
            if (Interlocked.Exchange(ref busy, 1) == 0) new Thread(Snip) { IsBackground = true }.Start();
            return true;
        }
    }

    [STAThread]
    static void Main()
    {
        bool first;
        using (new Mutex(true, @"Local\Win7Tools.SnipHotkey", out first))
        {
            if (!first) return;
            // The Windows 7 explorer leaves Win+Shift+S unregistered, so a normal hotkey works and can't be dropped.
            if (RegisterHotKey(IntPtr.Zero, 1, 0x400C /* Win+Shift, no repeat */, VK_S))
            {
                Application.AddMessageFilter(new HotkeyFilter());
                Application.Run();
                return;
            }
            // Taken (Windows 10 explorer): fall back to the keyboard hook.
            hook = SetWindowsHookEx(WH_KEYBOARD_LL, proc, GetModuleHandle(null), 0);
            if (hook == IntPtr.Zero) return;
            // Windows silently drops a low-level hook whose callback is ever slow (system under load),
            // so re-register it every 30 s to keep the hotkey alive.
            var t = new System.Windows.Forms.Timer { Interval = 30000 };
            t.Tick += delegate {
                IntPtr fresh = SetWindowsHookEx(WH_KEYBOARD_LL, proc, GetModuleHandle(null), 0);
                if (fresh != IntPtr.Zero) { UnhookWindowsHookEx(hook); hook = fresh; }
            };
            t.Start();
            Application.Run();
        }
    }
}
