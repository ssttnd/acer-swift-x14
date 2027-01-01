// Starts OpenGlass only when dwm.exe is ready. See README.md.
using System; using System.Diagnostics; using System.IO; using System.Linq; using System.Runtime.InteropServices; using System.ServiceProcess; using System.Text; using System.Threading;
static class GlassStart {
    const string Service = "OpenGlassHost", Dll = "OpenGlass.dll", Popup = "OpenGlass Incompatibility issue";
    static readonly string Dir = AppDomain.CurrentDomain.BaseDirectory, LogFile = Path.Combine(Dir, "last.log"), Self = Path.Combine(Dir, "GlassStart.exe");
    static void Log(string s) { try { File.AppendAllText(LogFile, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss.fff ") + s + "\r\n"); } catch { } }

    static int Main(string[] a) {
        if (a.Length == 1 && a[0] == "/closepopup") return ClosePopup();
        bool again = a.Length == 1 && a[0] == "/again"; // after a crash of dwm
        bool mine; using (var one = new Mutex(true, @"Global\GlassStart", out mine)) {
            if (!mine) return 0; // the running copy looks after the new dwm too
            try {
                if (!again && File.Exists(LogFile)) File.Delete(LogFile);
                Log(again ? "dwm crashed, starting the glass again" : "start of Windows");
                if (again) RunInUserSession("/closepopup");
                for (int i = 1; i <= 3; i++) {
                    int dwm = WaitUntilReady(); if (dwm == 0) { Log("no dwm"); return 1; }
                    if (Has(dwm)) { Log("glass is already on"); return 0; }
                    Restart(); int on = WaitForGlass(dwm, 15); Log("try " + i + ": " + (on == dwm ? "glass is on" : "no glass"));
                    if (on == dwm && Alive(dwm, 16)) { Log("dwm is stable"); return 0; } // OpenGlass itself looks at the first 15 seconds
                    Log("dwm did not stay"); RunInUserSession("/closepopup");
                }
                Stop(); Log("gave up: the glass stays off until the next start"); return 2;
            } catch (Exception e) { Log("error: " + e.Message); return 3; }
        }
    }

    // The newest dwm of the session on the screen. A crashed one can stay in the list without threads.
    static int Dwm() {
        int session = (int)WTSGetActiveConsoleSessionId(); int best = 0; DateTime t = DateTime.MinValue;
        foreach (var p in Process.GetProcessesByName("dwm")) try { if (p.SessionId == session && p.Threads.Count > 0 && p.StartTime > t) { t = p.StartTime; best = p.Id; } } catch { } finally { p.Dispose(); }
        return best;
    }
    static string[] Modules(int id) { try { using (var p = Process.GetProcessById(id)) return p.Modules.Cast<ProcessModule>().Select(m => m.ModuleName.ToLowerInvariant()).ToArray(); } catch { return new string[0]; } }
    static bool Has(int id) { return Modules(id).Contains(Dll.ToLowerInvariant()); }
    static bool Alive(int id, int seconds) { for (int i = 0; i < seconds * 2; i++) { if (Dwm() != id) return false; Thread.Sleep(500); } return true; }

    // Ready: dwm has drawn through Direct3D and nobody (Windhawk, its mods) has loaded anything into it for 1.5 seconds.
    static int WaitUntilReady() {
        int id = 0, count = -1; var quiet = Stopwatch.StartNew(); var all = Stopwatch.StartNew();
        while (all.Elapsed.TotalSeconds < 60) {
            int now = Dwm(); var m = now == 0 ? new string[0] : Modules(now);
            if (now != id || m.Length != count) { id = now; count = m.Length; quiet.Restart(); }
            bool drawing = m.Contains("dwmcore.dll") && m.Contains("udwm.dll") && m.Contains("d3d11.dll"); bool hawk = m.Contains("windhawk.dll") || all.Elapsed.TotalSeconds > 20;
            if (drawing && hawk && quiet.ElapsedMilliseconds > 1500) { Log("dwm " + id + " ready, " + count + " modules, waited " + all.ElapsedMilliseconds + " ms"); return id; }
            Thread.Sleep(150);
        }
        return id;
    }
    static int WaitForGlass(int id, int seconds) { for (int i = 0; i < seconds * 5; i++) { int now = Dwm(); if (now != id) return 0; if (Has(id)) return id; Thread.Sleep(200); } return 0; }

    static void Stop() {
        using (var s = new ServiceController(Service)) {
            if (s.Status == ServiceControllerStatus.Stopped) return;
            try { s.Stop(); s.WaitForStatus(ServiceControllerStatus.Stopped, TimeSpan.FromSeconds(4)); } catch { }
            s.Refresh(); if (s.Status == ServiceControllerStatus.Stopped) return;
            foreach (var p in Process.GetProcessesByName(Service)) using (p) { Log("the service waits for its message, closing it"); p.Kill(); p.WaitForExit(4000); }
            s.WaitForStatus(ServiceControllerStatus.Stopped, TimeSpan.FromSeconds(6));
        }
    }
    static void Restart() { Stop(); using (var s = new ServiceController(Service)) { s.Start(); s.WaitForStatus(ServiceControllerStatus.Running, TimeSpan.FromSeconds(10)); } }

    // The message "DWM crashed less than 15 seconds after injection" stays on the user's screen when its service is gone.
    static int ClosePopup() { for (int i = 0; i < 20; i++) { IntPtr w = FindWindow("#32770", Popup); if (w != IntPtr.Zero) { PostMessage(w, 0x111, (IntPtr)5, IntPtr.Zero); return 0; } Thread.Sleep(250); } return 1; }
    static void RunInUserSession(string arg) {
        IntPtr me, t; var pi = new PI(); var si = new SI(); si.cb = Marshal.SizeOf(typeof(SI)); si.desktop = @"winsta0\default"; uint session = WTSGetActiveConsoleSessionId();
        if (!OpenProcessToken(Process.GetCurrentProcess().Handle, 0xF01FF, out me)) return;
        bool ok = DuplicateTokenEx(me, 0x2000000, IntPtr.Zero, 2, 1, out t) && SetTokenInformation(t, 12, ref session, 4) && CreateProcessAsUser(t, Self, "\"" + Self + "\" " + arg, IntPtr.Zero, IntPtr.Zero, false, 0x8000000, IntPtr.Zero, Dir, ref si, out pi);
        if (!ok) Log("message not closed: error " + Marshal.GetLastWin32Error());
    }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct SI { public int cb; public string r, desktop, title; public int x, y, w, h, cx, cy, fill, flags; public short show, r2; public IntPtr r3, i, o, e; }
    [StructLayout(LayoutKind.Sequential)] struct PI { public IntPtr p, t; public int pid, tid; }
    [DllImport("kernel32")] static extern uint WTSGetActiveConsoleSessionId();
    [DllImport("user32", CharSet = CharSet.Unicode)] static extern IntPtr FindWindow(string c, string t);
    [DllImport("user32")] static extern bool PostMessage(IntPtr w, uint m, IntPtr a, IntPtr b);
    [DllImport("advapi32", SetLastError = true)] static extern bool OpenProcessToken(IntPtr p, uint a, out IntPtr t);
    [DllImport("advapi32", SetLastError = true)] static extern bool DuplicateTokenEx(IntPtr t, uint a, IntPtr s, int l, int k, out IntPtr n);
    [DllImport("advapi32", SetLastError = true)] static extern bool SetTokenInformation(IntPtr t, int c, ref uint v, int n);
    [DllImport("advapi32", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool CreateProcessAsUser(IntPtr t, string app, string cmd, IntPtr a, IntPtr b, bool inh, uint f, IntPtr env, string dir, ref SI si, out PI pi);
}
